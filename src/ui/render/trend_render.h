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

#define OP_PAUSED 1  // the live run is open, but gets no readings until Record
#define OP_STOPPED 2 // no live run is open: Record starts a new one

struct trend_render_options {
	int compact;	    // tables with closer lines, side by side if they fit (the screen)
	int sections;	    // TREND_RENDER_* flags
	int span_s;	    // time shown, 0 = everything since the start
	int rate_range;	    // s/d either side of 0, 0 = automatic
	int be_range;	    // maximum beat error in ms, 0 = automatic
	double font;	    // text size (on screen from the window width, at least 12)
	int calibrating;    // for the message when there are no readings
	int paused;	    // live: OP_PAUSED or OP_STOPPED, 0 while recording (message when empty)
	double now_tic_amp; // current tic amplitude in degrees, 0 = not available
	double now_toc_amp; // current toc amplitude in degrees, 0 = not available
	/* A range chosen on screen (TG-45), shaded over the three graphs: from
	 * selection_t0 to selection_t1 (s since the start, in either order) */
	int selection;
	double selection_t0, selection_t1;
};

/* The time axis the three graphs share: their left edge gx and width gw, and the
 * times at those edges (s since the start: t0 at gx, t1 at gx + gw) */
struct trend_time_axis {
	double gx, gw, t0, t1;
};

/**
 * @brief Draw Trend statistics and graphs according to the selected sections.
 * @param c Cairo drawing context.
 * @param width Available width.
 * @param height Available height.
 * @param t Trend to display.
 * @param o Display options.
 * @param th Drawing theme.
 */
void render_trend(cairo_t *c, double width, double height, const struct trend *t,
	const struct trend_render_options *o, const struct render_theme *th);
/* The time axis of render_trend() with these options and this width (it does not
 * depend on the height). Returns 0 if there is no axis: no readings. */
/**
 * @brief Calculate the time axis used by the Trend graphs.
 * @param t Trend to display.
 * @param width Available width.
 * @param o Display options.
 * @param axis Receives the axis geometry and time range.
 * @return Nonzero if an axis exists, zero without readings or usable width.
 */
int render_trend_time_axis(const struct trend *t, double width,
	const struct trend_render_options *o, struct trend_time_axis *axis);
/* The time at x on that axis, kept within t0 to t1 */
/**
 * @brief Convert a horizontal coordinate to a time on the Trend axis.
 * @param axis Axis geometry and time range.
 * @param x Horizontal coordinate.
 * @return Time in seconds, clamped to the axis range.
 */
double render_trend_time_at(const struct trend_time_axis *axis, double x);
/**
 * @brief Calculate the height needed for Trend statistics.
 * @param t Trend to display.
 * @param font Text size.
 * @return Height of the statistics section.
 */
double render_trend_stats_height(const struct trend *t, double font);
/**
 * @brief Calculate the minimum height for a compact Trend display.
 * @param t Trend to display.
 * @param width Width of the display.
 * @param font Text size.
 * @return Minimum height.
 */
double render_trend_min_height(const struct trend *t, double width, double font);

#endif
