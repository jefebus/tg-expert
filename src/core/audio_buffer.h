/*
    tg
    Copyright (C) 2015 Marcello Mamino
    Copyright (C) 2026 jefebus (tg-expert contributions)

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

/* The audio input, shared by audio_input.c (which owns and fills it),
 * audio_analysis.c (which reads it) and audio.c (the PortAudio side, which
 * feeds it from a device and reads the listening ring). Internal: not part of
 * tg.h. The analysis timestamp counts the frames written; audio_mutex
 * protects the buffer, the timestamp, the level and the head of the ring. */

#ifndef TG_EXPERT_AUDIO_BUFFER_H_INCLUDED
#define TG_EXPERT_AUDIO_BUFFER_H_INCLUDED

#include <stdbool.h>
#include <stdint.h>
#include <pthread.h>
#include <glib.h>

#include "tg_config.h"

/* Huge buffer of audio */
extern float pa_buffers[PA_BUFF_SIZE];
extern int write_pointer;
extern uint64_t timestamp;
extern pthread_mutex_t audio_mutex;
extern int audio_mutex_initialized;
extern float input_level;
extern float input_peak;
extern unsigned input_clips;

/* Data for the callback of the input device to use */
struct callback_info {
	int channels; //!< Number of channels
	bool light;   //!< Light algorithm in use, copy half data
};
extern struct callback_info audio_input_info;

extern int file_input;	       // the samples come from a recording (audio_file.c), not a device
extern int portaudio_disabled; // tg-expert-cli: recordings only, nothing is heard

/* What is heard: the mean of the input channels, in a ring that the output
 * callback of audio.c empties. head and tail count frames. */
#define MONITOR_RING_CAPACITY ((guint)(MAX_SAMPLE_RATE * 2))
extern float monitor_ring[MONITOR_RING_CAPACITY];
extern volatile gint monitor_head;
extern volatile gint monitor_tail;
extern volatile gint monitor_active;
extern volatile gint monitor_generation;

/* Create audio_mutex, once. Returns 0 if it exists. */
/**
 * @brief Initialize the mutex protecting the shared audio buffer.
 * @return Zero on success, nonzero if mutex initialization fails.
 */
int audio_input_init(void);
/* Empty the buffer and take the frames from a recording (audio_push_frames) */
/**
 * @brief Clear the buffer and switch input to recording frames.
 */
void audio_input_use_recording(void);
/* Add frames of 1 or 2 interleaved channels to the analysis buffer, the
 * listening ring (if listen) and the input level. NULL samples are silence. */
/**
 * @brief Add audio to the analysis buffer and optionally the listening ring.
 * @param input_samples Interleaved samples, or NULL for silence.
 * @param frame_count Number of frames.
 * @param channels Number of input channels, one or two.
 * @param light Whether to use the light analysis input.
 * @param listen Whether to feed the listening ring.
 */
void audio_input_push_frames(
	const float *input_samples, unsigned long frame_count, int channels, bool light, bool listen);

#endif
