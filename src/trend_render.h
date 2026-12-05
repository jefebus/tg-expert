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

/* trend_render.c: the Trend page (statistics and the rate, amplitude and
 * beat error graphs), drawn from the data alone */

#ifndef TG_EXPERT_TREND_RENDER_H_INCLUDED
#define TG_EXPERT_TREND_RENDER_H_INCLUDED

#include <cairo.h>

#include "render.h"
#include "trend.h"

#define TREND_RENDER_STATS 1  // tables: since the start, per position
#define TREND_RENDER_GRAPHS 2 // the three graphs on a shared time axis

struct trend_render_options {
	int sections;	    // TREND_RENDER_* flags
	int span_s;	    // time shown, 0 = everything since the start
	int rate_range;	    // s/d either side of 0, 0 = automatic
	int be_range;	    // maximum beat error in ms, 0 = automatic
	double font;	    // text size (on screen from the window width, at least 12)
	int calibrating;    // for the message when there are no readings
	int paused;	    // the live recording is paused (message when empty)
	double now_tic_amp; // current tic amplitude in degrees, 0 = not available
	double now_toc_amp; // current toc amplitude in degrees, 0 = not available
};

void render_trend(cairo_t *c, double width, double height, const struct trend *t,
	const struct trend_render_options *o, const struct render_theme *th);
double render_trend_stats_height(const struct trend *t, double font);
double render_trend_min_height(const struct trend *t, double font);

#endif
