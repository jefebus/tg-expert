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

/* audio_clock.c: the time of the signal, live or in a recording (TG-07) */

#ifndef TG_EXPERT_AUDIO_CLOCK_H_INCLUDED
#define TG_EXPERT_AUDIO_CLOCK_H_INCLUDED

#include <stdint.h>
#include <glib.h>

/**
 * @brief Get the current signal time for live or recorded audio.
 * @return Microseconds comparable with other audio-clock values.
 */
gint64 audio_clock_us(void);
/**
 * @brief Switch the clock to recording time without moving it backwards.
 * @param sample_rate Recording sample rate in Hz; nonpositive values are ignored.
 */
void audio_clock_use_file(int sample_rate);
/**
 * @brief Advance recording time by the supplied frames.
 * @param frames Number of frames; ignored in live mode.
 */
void audio_clock_advance(uint64_t frames);
/**
 * @brief Resume the live monotonic clock without moving time backwards.
 */
void audio_clock_use_live(void);
/**
 * @brief Resolve a recording frame to signal time, or use the supplied live time.
 * @param frame Frame count since recording time started.
 * @param live Live-clock value to return in live mode.
 * @return Signal time in microseconds.
 */
gint64 audio_clock_us_at_frame(uint64_t frame, gint64 live);

#endif
