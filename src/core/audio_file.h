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

/**
 * @brief Inspect a supported recording without starting playback.
 * @param path UTF-8 recording path.
 * @param info Receives recording information; clear with audio_file_info_clear().
 * @param error_message Optional output for an allocated error message; free with g_free().
 * @return Zero on success, nonzero on failure.
 */
int audio_file_probe(const char *path, struct audio_file_info *info, char **error_message);
/**
 * @brief Release the path owned by recording information.
 * @param info Information to clear.
 */
void audio_file_info_clear(struct audio_file_info *info);
/**
 * @brief Open a recording for analysis, replacing any previous recording.
 * @param path UTF-8 recording path.
 * @param channel Channel index, or AUDIO_FILE_MIX to mix all channels.
 * @param error_message Optional output for an allocated error message; free with g_free().
 * @return Zero on success, nonzero on failure.
 */
int audio_file_open(const char *path, int channel, char **error_message);
/**
 * @brief Stop the feeder and close the recording.
 */
void audio_file_close(void);
/**
 * @brief Check whether a recording is open.
 * @return Nonzero if open.
 */
int audio_file_is_open(void);
/**
 * @brief Get information about the open recording.
 * @return Borrowed information valid until close, or NULL if none is open.
 */
const struct audio_file_info *audio_file_get_info(void);
/**
 * @brief Resume a paused recording.
 */
void audio_file_play(void);
/**
 * @brief Pause a playing recording.
 */
void audio_file_pause(void);
/**
 * @brief Get the recording playback state.
 * @return Current state, including AUDIO_FILE_CLOSED when none is open.
 */
enum audio_file_state audio_file_get_state(void);
/**
 * @brief Get the amount of recording delivered to analysis.
 * @return Position in seconds.
 */
double audio_file_position(void);
/**
 * @brief Choose maximum-speed or real-time playback for recordings.
 * @param max_speed Nonzero for maximum speed, where the recording is not heard.
 */
void audio_file_set_max_speed(int max_speed);
/**
 * @brief Get the recording speed preference.
 * @return Nonzero for maximum speed.
 */
int audio_file_get_max_speed(void);
/**
 * @brief Check whether a recording is currently playing at maximum speed.
 * @return Nonzero if maximum-speed playback is running.
 */
int audio_file_max_speed_running(void);
/**
 * @brief Register the analysis-cycle callback used by the feeder thread.
 * @param trigger Callback receiving data and a show flag; NULL removes it.
 * @param data User data passed to the callback.
 */
void audio_file_set_cycle_trigger(uint64_t (*trigger)(void *, int), void *data);
/**
 * @brief Notify the feeder that an analysis cycle has been displayed.
 * @param cycle Completed cycle number.
 */
void audio_file_cycle_done(uint64_t cycle);

#endif
