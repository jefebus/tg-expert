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

/* correlations.c: scatter plots of the Trend readings */

#ifndef TG_EXPERT_CORRELATIONS_H_INCLUDED
#define TG_EXPERT_CORRELATIONS_H_INCLUDED

#include <cairo.h>

#include "render.h"
#include "trend.h"

enum correlation_kind {
	CORRELATION_AMP_RATE, // x amplitude, y rate
	CORRELATION_BE_RATE,  // x beat error, y rate
	CORRELATION_BE_AMP,   // x beat error, y amplitude
	CORRELATION_COUNT
};

struct correlation_options {
	enum correlation_kind kind;
	int position;	// enum watch_position, -1 = all positions
	double t0, t1;	// time range, s since the start of the recording
	int rate_range; // s/d either side of 0, 0 = automatic
	int be_range;	// maximum beat error in ms, 0 = automatic
	double font;	// size of the scale numbers (10 on screen)
};

/* Time range shown for a Trend span (0 = everything) */
/**
 * @brief Resolve the time range displayed for a Trend span.
 * @param t Trend to display.
 * @param span_s Span in seconds, or zero for the entire Trend.
 * @param t0 Receives the start time in seconds.
 * @param t1 Receives the end time in seconds.
 */
void correlation_time_range(const struct trend *t, int span_s, double *t0, double *t1);
/* Draw one scatter plot in a width x height area at the origin of cr */
/**
 * @brief Draw a scatter plot of Trend readings.
 * @param cr Cairo drawing context.
 * @param width Plot width.
 * @param height Plot height.
 * @param t Trend containing the readings.
 * @param o Plot selection and display options.
 * @param th Drawing theme.
 */
void render_correlation(cairo_t *cr, double width, double height, const struct trend *t,
	const struct correlation_options *o, const struct render_theme *th);

#endif
