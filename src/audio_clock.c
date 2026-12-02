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

/* The time of the signal being analysed (TG-07).
 *
 * With a live input it is the monotonic clock. With a recording it is the
 * position in the recording, so that a file analysed faster than real time,
 * or paused, still gives the Trend, settling and the other time-based parts
 * the times of the recording. The clock never goes back when the source
 * changes, so times taken before and after a change can be compared. */

#include "tg.h"

static GMutex clock_mutex;
static int file_mode;
static gint64 live_offset;	// added to the monotonic time
static gint64 file_base;	// clock when the recording time started
static uint64_t file_frames;	// frames of the recording since then
static int file_rate;

static gint64 clock_now(void)
{
	if(file_mode)
		return file_base + (gint64)(file_frames * 1000000 / (uint64_t)file_rate);
	return g_get_monotonic_time() + live_offset;
}

/* Microseconds, comparable with other values of this clock only */
gint64 audio_clock_us(void)
{
	g_mutex_lock(&clock_mutex);
	gint64 now = clock_now();
	g_mutex_unlock(&clock_mutex);
	return now;
}

/* The clock follows the frames given to audio_clock_advance(), from now on */
void audio_clock_use_file(int sample_rate)
{
	if(sample_rate <= 0)
		return;
	g_mutex_lock(&clock_mutex);
	file_base = clock_now();
	file_frames = 0;
	file_rate = sample_rate;
	file_mode = 1;
	g_mutex_unlock(&clock_mutex);
}

/* With a recording, the clock as it was when frame frames of it had been given:
 * the same value whether it is asked then or later. With a live input, live. */
gint64 audio_clock_us_at_frame(uint64_t frame, gint64 live)
{
	g_mutex_lock(&clock_mutex);
	gint64 t = file_mode ? file_base + (gint64)(frame * 1000000 / (uint64_t)file_rate) : live;
	g_mutex_unlock(&clock_mutex);
	return t;
}

void audio_clock_advance(uint64_t frames)
{
	g_mutex_lock(&clock_mutex);
	if(file_mode)
		file_frames += frames;
	g_mutex_unlock(&clock_mutex);
}

/* Back to the monotonic clock, continuing from the current time */
void audio_clock_use_live(void)
{
	g_mutex_lock(&clock_mutex);
	if(file_mode) {
		gint64 now = clock_now();
		file_mode = 0;
		gint64 offset = now - g_get_monotonic_time();
		if(offset > live_offset)
			live_offset = offset;
	}
	g_mutex_unlock(&clock_mutex);
}
