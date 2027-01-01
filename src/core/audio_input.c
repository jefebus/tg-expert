/*
    tg
    Copyright (C) 2015 Marcello Mamino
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

/* The audio input without PortAudio: the buffer the analysis reads, the frames
 * of a recording, the level and the ring of what is heard. audio.c feeds it
 * from a device. See audio_buffer.h. */

#include "tg.h"
#include "audio_buffer.h"

/* Huge buffer of audio */
float pa_buffers[PA_BUFF_SIZE];
int write_pointer = 0;
uint64_t timestamp = 0;
pthread_mutex_t audio_mutex;
int audio_mutex_initialized = 0;
float input_level = 0;
float input_peak = 0;	  // largest |sample| since get_audio_peak() last read it
unsigned input_clips = 0; // samples at full scale since then
struct callback_info audio_input_info;
int file_input;		// the samples come from a recording (audio_file.c), not a device
int portaudio_disabled; // tg-expert-cli: recordings only, nothing is heard

float monitor_ring[MONITOR_RING_CAPACITY];
volatile gint monitor_head;
volatile gint monitor_tail;
volatile gint monitor_active;
volatile gint monitor_generation;

int audio_input_init(void)
{
	if(!audio_mutex_initialized) {
		if(pthread_mutex_init(&audio_mutex, NULL)) return 1;
		audio_mutex_initialized = 1;
	}
	return 0;
}

/* Empty the buffer and take the frames from a recording (audio_push_frames).
 * The rate of what is heard is set by the caller. */
void audio_input_use_recording(void)
{
	pthread_mutex_lock(&audio_mutex);
	audio_input_info.channels = 1;
	audio_input_info.light = false;
	memset(pa_buffers, 0, sizeof(pa_buffers));
	write_pointer = 0;
	timestamp = 0;
	input_level = 0;
	input_peak = 0;
	input_clips = 0;
	pthread_mutex_unlock(&audio_mutex);
	file_input = 1;
}


/* The frames given by the input, interleaved; NULL samples are silence */
struct input_frames {
	const float *samples;
	unsigned long count;
	int channels;
};

/* The level and the peaks of some frames */
struct frames_level {
	float level, peak;
	unsigned clips;
};

static struct frames_level measure_level(const struct input_frames *in)
{
	struct frames_level l = {0};
	double level_sum = 0;
	for(unsigned long i = 0; in->samples && i < in->count; i++) {
		double frame_sum = 0;
		for(int channel = 0; channel < in->channels; channel++) {
			float x = fabsf(in->samples[i * in->channels + channel]);
			frame_sum += (double)x * x;
			// Each channel as it came: a clipped one counts even if the other is quiet
			if(x > l.peak) l.peak = x;
			if(x >= AUDIO_CLIP_LEVEL) l.clips++;
		}
		level_sum += frame_sum / in->channels;
	}
	if(in->count) l.level = sqrt(level_sum / in->count);
	return l;
}

/* Copies the mean of the channels to the listening ring, and returns its new head, to be
 * published with the frames. The ring is bounded; new frames are dropped on overflow
 * rather than delaying capture. */
static unsigned write_monitor_ring(const struct input_frames *in)
{
	const unsigned head = (unsigned)g_atomic_int_get(&monitor_head);
	const unsigned used = head - (unsigned)g_atomic_int_get(&monitor_tail);
	const unsigned room = used < MONITOR_RING_CAPACITY ? MONITOR_RING_CAPACITY - used : 0;
	const unsigned copy_frames = MIN((unsigned long)room, in->count);
	for(unsigned i = 0; i < copy_frames; i++) {
		double sample = 0;
		for(int channel = 0; channel < in->channels; channel++)
			sample += in->samples[i * in->channels + channel];
		monitor_ring[(head + i) % MONITOR_RING_CAPACITY] = (float)(sample / in->channels);
	}
	return head + copy_frames;
}

/* What is analysed of a frame: the sum of its two channels */
static float analysed_sample(const struct input_frames *in, unsigned long i)
{
	if(!in->samples) return 0;
	if(in->channels == 1) return in->samples[i];
	return in->samples[2 * i] + in->samples[2 * i + 1];
}

/* Copy every other sample to the analysis buffer, from wp; returns the next position.
 * It would be much more efficient to just drop the sample rate if the sound hardware
 * supports it. This would also avoid the aliasing effects that this simple decimation
 * without a low-pass filter causes. */
static unsigned write_half_frames(const struct input_frames *in, unsigned wp)
{
	static bool even = true;
	for(unsigned long i = even ? 0 : 1; i < in->count; i += 2) {
		pa_buffers[wp++] = analysed_sample(in, i);
		if(wp >= PA_BUFF_SIZE) wp -= PA_BUFF_SIZE;
	}
	/* Keep track if we have processed an even number of frames, so
	 * we know if we should drop the 1st or 2nd frame next callback. */
	if(in->count % 2) even = !even;
	return wp;
}

/* Copies the frames from first to end to the analysis buffer, without wrapping */
static void write_frames_at(
	float *to, const struct input_frames *in, unsigned long first, unsigned long end)
{
	if(!in->samples)
		memset(to, 0, (end - first) * sizeof(*to));
	else if(in->channels == 1)
		memcpy(to, in->samples + first, (end - first) * sizeof(*to));
	else
		for(unsigned long i = first; i < end; i++)
			to[i - first] = analysed_sample(in, i);
}

/* Copies the frames to the analysis buffer, from wp; returns the next position */
static unsigned write_all_frames(const struct input_frames *in, unsigned wp)
{
	const unsigned len = MIN(in->count, PA_BUFF_SIZE - wp);
	write_frames_at(pa_buffers + wp, in, 0, len);
	if(len < in->count) write_frames_at(pa_buffers, in, len, in->count);
	return (wp + in->count) % PA_BUFF_SIZE;
}

/* Add frames of 1 or 2 interleaved channels to the analysis buffer, the
 * listening buffer and the input level. Called by the input device callback
 * or the recording feeder; only one of them runs at a time. NULL samples are
 * silence. Without listen, the frames are not heard (a recording played
 * faster than real time). */
void audio_input_push_frames(const float *input_samples, unsigned long frame_count, int channels,
	bool light, bool listen)
{
	const struct input_frames in = {input_samples, frame_count, channels};
	const struct frames_level l = measure_level(&in);
	const gint generation = g_atomic_int_get(&monitor_generation);
	const gboolean heard = listen && input_samples && g_atomic_int_get(&monitor_active);
	const unsigned head = heard ? write_monitor_ring(&in) : 0;
	const unsigned wp = light ? write_half_frames(&in, write_pointer)
				  : write_all_frames(&in, write_pointer);

	pthread_mutex_lock(&audio_mutex);
	if(heard && g_atomic_int_get(&monitor_active) &&
		generation == g_atomic_int_get(&monitor_generation))
		g_atomic_int_set(&monitor_head, (gint)head);
	write_pointer = wp;
	timestamp += frame_count;
	/* The clock of a recording moves with its frames, under the same lock, so that
	 * get_timestamp_clock() always gets a matching pair */
	if(file_input) audio_clock_advance(frame_count);
	input_level = 0.8f * input_level + 0.2f * l.level;
	if(l.peak > input_peak) input_peak = l.peak;
	input_clips += l.clips;
	pthread_mutex_unlock(&audio_mutex);
}

/* Mono frames of the recording in use, at the rate given to start_audio_file_input().
 * Each call should hold at most PA_BUFF_SIZE frames. listen is 0 for frames
 * given faster than real time, which are not heard. */
void audio_push_frames(const float *samples, unsigned long frames, int listen)
{
	if(file_input && frames) audio_input_push_frames(samples, frames, 1, audio_input_info.light, listen);
}

/* tg-expert-cli (TG-38): recordings are only analysed, never heard, so
 * PortAudio is not initialized for them, and the progress messages on
 * stderr are left out */
void audio_set_console_mode(void)
{
	portaudio_disabled = 1;
}

int audio_console_mode(void)
{
	return portaudio_disabled;
}

int audio_file_input_active(void)
{
	return file_input;
}

void get_audio_peak(float *peak, unsigned *clips)
{
	pthread_mutex_lock(&audio_mutex);
	*peak = input_peak;
	*clips = input_clips;
	input_peak = 0;
	input_clips = 0;
	pthread_mutex_unlock(&audio_mutex);
}

float get_audio_level(void)
{
	pthread_mutex_lock(&audio_mutex);
	float level = input_level;
	pthread_mutex_unlock(&audio_mutex);
	return level;
}

/** Change to light mode
 *
 * Call to enable or disable light mode.  Changing the mode will empty the audio
 * buffer.  Nothing will happen if the mode doesn't actually change.
 *
 * @param light True for light mode, false for normal
 */
void set_audio_light(bool light)
{
	if(audio_input_info.light != light) {
		pthread_mutex_lock(&audio_mutex);
		audio_input_info.light = light;
		memset(pa_buffers, 0, sizeof(pa_buffers));
		write_pointer = 0;
		timestamp = 0;
		pthread_mutex_unlock(&audio_mutex);
	}
}
