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

gint64 audio_clock_us(void);
void audio_clock_use_file(int sample_rate);
void audio_clock_advance(uint64_t frames);
void audio_clock_use_live(void);
gint64 audio_clock_us_at_frame(uint64_t frame, gint64 live);

#endif
