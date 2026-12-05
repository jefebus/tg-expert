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

/* audio_file.c: a WAV or FLAC recording as the audio input (TG-07) */

#ifndef TG_EXPERT_AUDIO_FILE_H_INCLUDED
#define TG_EXPERT_AUDIO_FILE_H_INCLUDED

#include <stdint.h>
#include <glib.h>

#define AUDIO_FILE_MIX -1 // channel choice: all channels mixed to mono

enum audio_file_state {
	AUDIO_FILE_CLOSED,
	AUDIO_FILE_PLAYING,
	AUDIO_FILE_PAUSED,
	AUDIO_FILE_FINISHED // paused at the end
};

struct audio_file_info {
	gchar *path; // UTF-8
	gint64 size; // bytes
	int sample_rate;
	int channels; // in the file
	int channel;  // the one analysed, or AUDIO_FILE_MIX
	uint64_t frames;
	double duration; // s
};

int audio_file_probe(const char *path, struct audio_file_info *info, char **error_message);
void audio_file_info_clear(struct audio_file_info *info);
int audio_file_open(const char *path, int channel, char **error_message);
void audio_file_close(void);
int audio_file_is_open(void);
const struct audio_file_info *audio_file_get_info(void);
void audio_file_play(void);
void audio_file_pause(void);
enum audio_file_state audio_file_get_state(void);
double audio_file_position(void);
void audio_file_set_max_speed(int max_speed);
int audio_file_get_max_speed(void);
int audio_file_max_speed_running(void);
void audio_file_set_cycle_trigger(uint64_t (*trigger)(void *, int), void *data);
void audio_file_cycle_done(uint64_t cycle);

#endif
