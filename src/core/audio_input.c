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


/* Add frames of 1 or 2 interleaved channels to the analysis buffer, the
 * listening buffer and the input level. Called by the input device callback
 * or the recording feeder; only one of them runs at a time. NULL samples are
 * silence. Without listen, the frames are not heard (a recording played
 * faster than real time). */
void audio_input_push_frames(const float *input_samples, unsigned long frame_count, int channels,
	bool light, bool listen)
{
	unsigned long i;
	unsigned wp = write_pointer;
	double level_sum = 0;
	float peak = 0;
	unsigned clips = 0;
	for(i = 0; input_samples && i < frame_count; i++) {
		double frame_sum = 0;
		for(int channel = 0; channel < channels; channel++) {
			float x = fabsf(input_samples[i * channels + channel]);
			frame_sum += (double)x * x;
			// Each channel as it came: a clipped one counts even if the other is quiet
			if(x > peak) peak = x;
			if(x >= AUDIO_CLIP_LEVEL) clips++;
		}
		level_sum += frame_sum / channels;
	}
	float current_level = frame_count ? sqrt(level_sum / frame_count) : 0;
	gint monitor_write_generation = g_atomic_int_get(&monitor_generation);
	gboolean monitor_write = listen && input_samples && g_atomic_int_get(&monitor_active);
	unsigned monitor_new_head = 0;
	if(monitor_write) {
		unsigned head = (unsigned)g_atomic_int_get(&monitor_head);
		unsigned tail = (unsigned)g_atomic_int_get(&monitor_tail);
		unsigned used = head - tail;
		unsigned room = used < MONITOR_RING_CAPACITY ? MONITOR_RING_CAPACITY - used : 0;
		/* The ring is bounded; drop new frames on overflow rather than delaying capture. */
		unsigned copy_frames = MIN((unsigned long)room, frame_count);
		monitor_new_head = head + copy_frames;
		for(unsigned i = 0; i < copy_frames; i++) {
			double sample = 0;
			for(int channel = 0; channel < channels; channel++)
				sample += input_samples[i * channels + channel];
			monitor_ring[(head + i) % MONITOR_RING_CAPACITY] =
				(float)(sample / channels);
		}
	}

	if(light) {
		static bool even = true;
		/* Copy every other sample.  It would be much more efficient to
		 * just drop the sample rate if the sound hardware supports it.
		 * This would also avoid the aliasing effects that this simple
		 * decimation without a low-pass filter causes.  */
		if(!input_samples) {
			for(i = even ? 0 : 1; i < frame_count; i += 2) {
				pa_buffers[wp++] = 0;
				if(wp >= PA_BUFF_SIZE) wp -= PA_BUFF_SIZE;
			}
		} else if(channels == 1) {
			for(i = even ? 0 : 1; i < frame_count; i += 2) {
				pa_buffers[wp++] = input_samples[i];
				if(wp >= PA_BUFF_SIZE) wp -= PA_BUFF_SIZE;
			}
		} else {
			for(i = even ? 0 : 2; i < frame_count * 2; i += 4) {
				pa_buffers[wp++] = input_samples[i] + input_samples[i + 1];
				if(wp >= PA_BUFF_SIZE) wp -= PA_BUFF_SIZE;
			}
		}
		/* Keep track if we have processed an even number of frames, so
		 * we know if we should drop the 1st or 2nd frame next callback. */
		if(frame_count % 2) even = !even;
	} else {
		const unsigned len = MIN(frame_count, PA_BUFF_SIZE - wp);
		if(!input_samples) {
			memset(pa_buffers + wp, 0, len * sizeof(*pa_buffers));
			if(len < frame_count)
				memset(pa_buffers, 0, (frame_count - len) * sizeof(*pa_buffers));
		} else if(channels == 1) {
			memcpy(pa_buffers + wp, input_samples, len * sizeof(*pa_buffers));
			if(len < frame_count)
				memcpy(pa_buffers, input_samples + len,
					(frame_count - len) * sizeof(*pa_buffers));
		} else {
			for(i = 0; i < len; i++)
				pa_buffers[wp + i] =
					input_samples[2u * i] + input_samples[2u * i + 1u];
			if(len < frame_count)
				for(i = len; i < frame_count; i++)
					pa_buffers[i - len] =
						input_samples[2u * i] + input_samples[2u * i + 1u];
		}
		wp = (wp + frame_count) % PA_BUFF_SIZE;
	}
	pthread_mutex_lock(&audio_mutex);
	if(monitor_write && g_atomic_int_get(&monitor_active) &&
		monitor_write_generation == g_atomic_int_get(&monitor_generation))
		g_atomic_int_set(&monitor_head, (gint)monitor_new_head);
	write_pointer = wp;
	timestamp += frame_count;
	/* The clock of a recording moves with its frames, under the same lock, so that
	 * get_timestamp_clock() always gets a matching pair */
	if(file_input) audio_clock_advance(frame_count);
	input_level = 0.8f * input_level + 0.2f * current_level;
	if(peak > input_peak) input_peak = peak;
	input_clips += clips;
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
