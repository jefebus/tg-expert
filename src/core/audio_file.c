/*
    tg
    Copyright (C) 2026 jefebus

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 2 as
    published by the Free Software Foundation.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License along
    with this program; if not, write to the Free Software Foundation, Inc.,
    51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
*/

/* A WAV or FLAC recording as the audio input (TG-07).
 *
 * The recording is decoded by dr_wav and dr_flac (src/dr_wav.h, src/dr_flac.h,
 * public domain or MIT-0) in a feeder thread, which gives the analysis the
 * frames of one channel, or of all channels mixed, through audio_push_frames()
 * like a device input: at the pace of real time, when they can be heard with
 * live listening, or at maximum speed, one analysis cycle at a time. The
 * signal clock (audio_clock.c) follows the position in the recording. Only
 * one recording is open at a time. */

#include "tg.h"
#include <glib/gstdio.h>

#define DR_WAV_IMPLEMENTATION
#include "dr_wav.h"
#define DR_FLAC_IMPLEMENTATION
#include "dr_flac.h"

#define FEED_CHUNKS_PER_SECOND 100 // frames are given in blocks of 10 ms
/* At maximum speed, one analysis cycle per Trend interval of the recording: each
 * cycle is then a Trend reading (computer.c), and none is analysed for nothing. No
 * shorter than an analysis window, so no beat is lost on the paperstrip. */
#define MAX_SPEED_CHUNKS (TREND_INTERVAL_S * FEED_CHUNKS_PER_SECOND)
#define SHOW_INTERVAL_S 1		   // at maximum speed the screen follows every cycle
#define CYCLE_WAIT_US (2 * G_USEC_PER_SEC) // then the cycle is asked for again

struct decoder {
	drflac *flac; // a FLAC file, or NULL for a WAV file
	drwav wav;
	int rate;
	int channels;
	uint64_t frames; // 0 if unknown
};

static struct {
	GMutex mutex;
	GCond cond;
	GThread *thread;
	struct decoder decoder; // used by the feeder thread only while it runs
	struct audio_file_info info;
	int open;
	enum audio_file_state state;
	int quit;
	uint64_t position;	 // frames given to the analysis
	uint64_t shown_position; // position when the results were last shown, at maximum speed
	int max_speed;		 // as fast as the analysis goes, instead of real time
	uint64_t cycles_done;	 // last analysis cycle shown (audio_file_cycle_done)
	GMutex trigger_mutex;	 // held while the trigger runs, so that it can be removed
	uint64_t (*trigger)(void *, int);
	void *trigger_data;
} af;

static int decoder_open(struct decoder *d, const char *path)
{
	memset(d, 0, sizeof(*d));
#ifdef _WIN32
	// GLib file names are UTF-8 on Windows; _wfopen opens any of them
	wchar_t *native = (wchar_t *)g_utf8_to_utf16(path, -1, NULL, NULL, NULL);
	if(!native) return 1;
	d->flac = drflac_open_file_w(native, NULL);
	int ok = d->flac || drwav_init_file_w(&d->wav, native, NULL);
#else
	gchar *native = g_filename_from_utf8(path, -1, NULL, NULL, NULL);
	if(!native) return 1;
	d->flac = drflac_open_file(native, NULL);
	int ok = d->flac || drwav_init_file(&d->wav, native, NULL);
#endif
	g_free(native);
	if(!ok) return 1;
	if(d->flac) {
		d->rate = (int)d->flac->sampleRate;
		d->channels = d->flac->channels;
		d->frames = d->flac->totalPCMFrameCount;
	} else {
		d->rate = (int)d->wav.sampleRate;
		d->channels = d->wav.channels;
		d->frames = d->wav.totalPCMFrameCount;
	}
	return 0;
}

static void decoder_close(struct decoder *d)
{
	if(d->flac)
		drflac_close(d->flac);
	else
		drwav_uninit(&d->wav);
	memset(d, 0, sizeof(*d));
}

/* Interleaved frames; fewer than asked only at the end of the recording */
static uint64_t decoder_read(struct decoder *d, uint64_t frames, float *out)
{
	return d->flac ? drflac_read_pcm_frames_f32(d->flac, frames, out)
		       : drwav_read_pcm_frames_f32(&d->wav, frames, out);
}

/* "22050, 32000, 44100, 48000" */
static gchar *supported_rates_text(void)
{
	static const int rates[] = SAMPLE_RATES;
	GString *s = g_string_new(NULL);
	for(int i = 0; rates[i]; i++) {
		if(!sample_rate_valid(rates[i])) continue;
		if(s->len) g_string_append(s, ", ");
		g_string_append_printf(s, "%d", rates[i]);
	}
	return g_string_free(s, FALSE);
}

/* Open the recording at path and check that it can be analysed */
static int open_checked(
	const char *path, struct decoder *d, struct audio_file_info *info, char **error_message)
{
	memset(info, 0, sizeof(*info));
	if(error_message) *error_message = NULL;
	if(!path || decoder_open(d, path)) {
		if(error_message)
			*error_message = g_strdup(
				_("The file could not be read as a WAV or FLAC recording."));
		return 1;
	}
	if(!sample_rate_valid(d->rate)) {
		if(error_message) {
			gchar *rates = supported_rates_text();
			*error_message = g_strdup_printf(
				_("The sample rate of this recording (%d Hz) is not supported. "
				  "Supported rates: %s Hz."),
				d->rate, rates);
			g_free(rates);
		}
		decoder_close(d);
		return 1;
	}
	if(d->channels < 1) {
		if(error_message)
			*error_message = g_strdup(_("The recording has no audio channels."));
		decoder_close(d);
		return 1;
	}

	info->path = g_strdup(path);
	GStatBuf st;
	info->size = g_stat(path, &st) ? -1 : (gint64)st.st_size;
	info->sample_rate = d->rate;
	info->channels = d->channels;
	info->channel = AUDIO_FILE_MIX;
	info->frames = d->frames;
	info->duration = (double)d->frames / d->rate;
	return 0;
}

/* What open would give: rate, channels and duration, for choosing a channel */
int audio_file_probe(const char *path, struct audio_file_info *info, char **error_message)
{
	struct decoder d;
	if(open_checked(path, &d, info, error_message)) return 1;
	decoder_close(&d);
	return 0;
}

void audio_file_info_clear(struct audio_file_info *info)
{
	if(!info) return;
	g_free(info->path);
	memset(info, 0, sizeof(*info));
}

/* One channel, or the mean of all of them */
static void to_mono(const float *in, float *out, uint64_t frames, int channels, int channel)
{
	for(uint64_t i = 0; i < frames; i++) {
		if(channel != AUDIO_FILE_MIX) {
			out[i] = in[i * channels + channel];
		} else {
			float sum = 0;
			for(int c = 0; c < channels; c++)
				sum += in[i * channels + c];
			out[i] = sum / channels;
		}
	}
}

/* Read a chunk and give it to the analysis; called without af.mutex */
static uint64_t feed_chunk(
	uint64_t chunk, float *raw, float *mono, int channels, int channel, int listen)
{
	uint64_t n = decoder_read(&af.decoder, chunk, raw);
	if(n) {
		to_mono(raw, mono, n, channels, channel);
		audio_push_frames(mono, (unsigned long)n, listen); // also advances the clock
	}
	return n;
}

/* Whether the recording goes on at maximum speed. With af.mutex held. */
static int running_at_max_speed(void)
{
	return !af.quit && af.state == AUDIO_FILE_PLAYING && af.max_speed;
}

/* Ask for an analysis cycle, whose results are shown if show is set.
 * Returns its number, or 0 if there is no analysis now (it is restarting).
 * Called with af.mutex held; returns with it held. */
static uint64_t request_cycle(int show)
{
	g_mutex_unlock(&af.mutex);
	// The trigger returns once the analysis has finished the cycle
	g_mutex_lock(&af.trigger_mutex);
	uint64_t cycle = af.trigger ? af.trigger(af.trigger_data, show) : 0;
	g_mutex_unlock(&af.trigger_mutex);
	g_mutex_lock(&af.mutex);
	return cycle;
}

/* At maximum speed: ask for an analysis cycle of the frames given and wait
 * until it is done, so that every cycle sees the next MAX_SPEED_CHUNKS of
 * the recording. The results are shown only when SHOW_INTERVAL_S of the
 * recording has gone by since they were last shown, or at the end (show),
 * and only then does this also wait for the screen: the analysis does not
 * wait for every redraw, and the Trend still gets all its readings. Called
 * with af.mutex held; returns with it held. */
static void wait_for_cycle(int end)
{
	int show = end ||
		af.position - af.shown_position >=
			(uint64_t)(SHOW_INTERVAL_S * af.info.sample_rate);
	while(running_at_max_speed()) {
		uint64_t cycle = request_cycle(show);
		if(cycle && !show) return;
		if(cycle) af.shown_position = af.position;
		// Without an analysis, try again shortly
		gint64 until =
			g_get_monotonic_time() + (cycle ? CYCLE_WAIT_US : G_USEC_PER_SEC / 20);
		while(running_at_max_speed() && (!cycle || af.cycles_done < cycle))
			if(!g_cond_wait_until(&af.cond, &af.mutex, until)) break;
		if(cycle && af.cycles_done >= cycle) return;
	}
}

/* Gives the frames at the pace of real time, a block ahead, while playing,
 * or at maximum speed in steps of one analysis cycle */
static gpointer feeder_thread(gpointer data)
{
	UNUSED(data);
	const int rate = af.info.sample_rate;
	const int channels = af.info.channels;
	const int channel = af.info.channel;
	const uint64_t chunk = (uint64_t)(rate / FEED_CHUNKS_PER_SECOND);
	float *raw = g_new(float, chunk *channels);
	float *mono = g_new(float, chunk);
	gint64 origin = 0; // monotonic time of origin_frames, 0 to start pacing again
	uint64_t origin_frames = 0;

	g_mutex_lock(&af.mutex);
	while(!af.quit) {
		if(af.state != AUDIO_FILE_PLAYING) {
			origin = 0;
			g_cond_wait(&af.cond, &af.mutex);
			continue;
		}
		if(af.max_speed) {
			origin = 0;
			g_mutex_unlock(&af.mutex);
			uint64_t total = 0, n = chunk;
			for(int i = 0; i < MAX_SPEED_CHUNKS && n == chunk; i++) {
				n = feed_chunk(chunk, raw, mono, channels, channel, 0);
				total += n;
			}
			g_mutex_lock(&af.mutex);
			af.position += total;
			// The last frames are analysed before the end is reported
			if(total) wait_for_cycle(n < chunk);
			if(n < chunk) {
				af.state = AUDIO_FILE_FINISHED;
				debug("Audio file: end of the recording after %llu frames\n",
					(unsigned long long)af.position);
			}
			continue;
		}
		gint64 now = g_get_monotonic_time();
		if(!origin) {
			origin = now;
			origin_frames = af.position;
		}
		uint64_t due =
			origin_frames + (uint64_t)((now - origin) * rate / G_USEC_PER_SEC) + chunk;
		if(af.position >= due) {
			g_cond_wait_until(&af.cond, &af.mutex,
				now + G_USEC_PER_SEC / FEED_CHUNKS_PER_SECOND / 2);
			continue;
		}
		g_mutex_unlock(&af.mutex);

		uint64_t n = feed_chunk(chunk, raw, mono, channels, channel, 1);

		g_mutex_lock(&af.mutex);
		af.position += n;
		if(n < chunk) {
			af.state = AUDIO_FILE_FINISHED;
			debug("Audio file: end of the recording after %llu frames\n",
				(unsigned long long)af.position);
		}
	}
	g_mutex_unlock(&af.mutex);

	g_free(raw);
	g_free(mono);
	return NULL;
}

/* Use the recording at path (UTF-8) as the audio input, paused at its
 * start. channel is the one analysed, or AUDIO_FILE_MIX. The input device
 * is closed; terminate_portaudio() and start_portaudio() open it again after
 * audio_file_close(). */
int audio_file_open(const char *path, int channel, char **error_message)
{
	audio_file_close();

	// No feeder runs now: the decoder is opened in place (a drwav is not copied)
	struct decoder *d = &af.decoder;
	struct audio_file_info info;
	if(open_checked(path, d, &info, error_message)) return 1;
	if(channel != AUDIO_FILE_MIX && (channel < 0 || channel >= info.channels)) {
		if(error_message)
			*error_message = g_strdup(_("The chosen channel is not in the recording."));
		decoder_close(d);
		audio_file_info_clear(&info);
		return 1;
	}
	info.channel = info.channels == 1 ? 0 : channel;
	if(start_audio_file_input(info.sample_rate)) {
		if(error_message)
			*error_message =
				g_strdup(_("The recording could not be used as the audio input."));
		decoder_close(d);
		audio_file_info_clear(&info);
		return 1;
	}

	g_mutex_lock(&af.mutex);
	af.info = info;
	af.position = 0;
	af.shown_position = 0;
	af.quit = 0;
	af.state = AUDIO_FILE_PAUSED;
	af.open = 1;
	g_mutex_unlock(&af.mutex);
	audio_clock_use_file(info.sample_rate);

	GError *err = NULL;
	af.thread = g_thread_try_new("audio-file", feeder_thread, NULL, &err);
	if(!af.thread) {
		if(error_message)
			*error_message =
				g_strdup_printf(_("The recording could not be started: %s"),
					err ? err->message : "?");
		if(err) g_error_free(err);
		audio_file_close();
		return 1;
	}
	if(!audio_console_mode())
		fprintf(stderr, "Audio file: %s, %d Hz, %d channel%s, %.1f s\n", info.path,
			info.sample_rate, info.channels, info.channels > 1 ? "s" : "",
			info.duration);
	return 0;
}

/* Stop using the recording. The analysis gets no more frames until a device
 * input is opened again. */
void audio_file_close(void)
{
	if(!af.open) return;
	if(af.thread) {
		g_mutex_lock(&af.mutex);
		af.quit = 1;
		g_cond_broadcast(&af.cond);
		g_mutex_unlock(&af.mutex);
		g_thread_join(af.thread);
		af.thread = NULL;
	}
	decoder_close(&af.decoder);
	g_mutex_lock(&af.mutex);
	audio_file_info_clear(&af.info);
	af.open = 0;
	af.quit = 0;
	af.position = 0;
	af.state = AUDIO_FILE_CLOSED;
	g_mutex_unlock(&af.mutex);
	audio_clock_use_live();
}

int audio_file_is_open(void)
{
	return af.open;
}

/* Valid until the recording is closed; NULL if none is open */
const struct audio_file_info *audio_file_get_info(void)
{
	return af.open ? &af.info : NULL;
}

void audio_file_play(void)
{
	g_mutex_lock(&af.mutex);
	if(af.open && af.state == AUDIO_FILE_PAUSED) {
		af.state = AUDIO_FILE_PLAYING;
		g_cond_broadcast(&af.cond);
	}
	g_mutex_unlock(&af.mutex);
}

void audio_file_pause(void)
{
	g_mutex_lock(&af.mutex);
	if(af.open && af.state == AUDIO_FILE_PLAYING) {
		af.state = AUDIO_FILE_PAUSED;
		g_cond_broadcast(&af.cond);
	}
	g_mutex_unlock(&af.mutex);
}

enum audio_file_state audio_file_get_state(void)
{
	g_mutex_lock(&af.mutex);
	enum audio_file_state state = af.open ? af.state : AUDIO_FILE_CLOSED;
	g_mutex_unlock(&af.mutex);
	return state;
}

/* Seconds of the recording given to the analysis */
double audio_file_position(void)
{
	g_mutex_lock(&af.mutex);
	double position =
		af.open && af.info.sample_rate ? (double)af.position / af.info.sample_rate : 0;
	g_mutex_unlock(&af.mutex);
	return position;
}

/* Maximum speed (1) or real time (0), for this and later recordings. At
 * maximum speed the recording is not heard. */
void audio_file_set_max_speed(int max_speed)
{
	g_mutex_lock(&af.mutex);
	af.max_speed = max_speed != 0;
	g_cond_broadcast(&af.cond);
	g_mutex_unlock(&af.mutex);
}

int audio_file_get_max_speed(void)
{
	g_mutex_lock(&af.mutex);
	int max_speed = af.max_speed;
	g_mutex_unlock(&af.mutex);
	return max_speed;
}

/* A recording is playing at maximum speed: it asks for the analysis cycles */
int audio_file_max_speed_running(void)
{
	g_mutex_lock(&af.mutex);
	int running = af.open && af.max_speed && af.state == AUDIO_FILE_PLAYING;
	g_mutex_unlock(&af.mutex);
	return running;
}

/* trigger(data, show), called from the feeder thread, asks the analysis for
 * a cycle and returns its number (0 if it cannot run now) once the cycle has
 * been computed. With show, its results are to be shown, which is then
 * reported with audio_file_cycle_done(). A new trigger is for a new
 * analysis, whose cycles are counted from 0; NULL removes it, and when this
 * returns the old trigger is no longer running. */
void audio_file_set_cycle_trigger(uint64_t (*trigger)(void *, int), void *data)
{
	g_mutex_lock(&af.trigger_mutex);
	af.trigger = trigger;
	af.trigger_data = data;
	g_mutex_unlock(&af.trigger_mutex);
	if(trigger) {
		g_mutex_lock(&af.mutex);
		af.cycles_done = 0;
		g_cond_broadcast(&af.cond);
		g_mutex_unlock(&af.mutex);
	}
}

/* The results of the analysis up to cycle have been shown */
void audio_file_cycle_done(uint64_t cycle)
{
	g_mutex_lock(&af.mutex);
	if(cycle > af.cycles_done) {
		af.cycles_done = cycle;
		g_cond_broadcast(&af.cond);
	}
	g_mutex_unlock(&af.mutex);
}
