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

/* paperstrip_render.c: the paperstrip of a snapshot */

#ifndef TG_EXPERT_PAPERSTRIP_RENDER_H_INCLUDED
#define TG_EXPERT_PAPERSTRIP_RENDER_H_INCLUDED

#include <stdint.h>
#include <cairo.h>

#include "computer.h"
#include "render.h"

struct paperstrip_options {
	double tick_seconds;   // time between the marks on the vertical axis
	double window_seconds; // time span shown vertically
	double guide_rate;     // s/d of the rate guide lines, NAN = none (the report draws none;
			       // unused when calibrating, where the guide follows cal)
	uint64_t now;	       // timestamp (samples) of the newest row: the snapshot's own when saved
	double font;	       // text size (on screen from the window width, at least 12)
	int legend;	       // draw the legend under the strip
};

extern const double paperstrip_zoom_levels[]; // ends with 0
/**
 * @brief Find the zoom-level index for a trace zoom.
 * @param trace_zoom Trace zoom value.
 * @return Index into paperstrip_zoom_levels.
 */
int paperstrip_zoom_index(double trace_zoom);
/**
 * @brief Determine the paperstrip zoom for a snapshot.
 * @param snst Snapshot to display.
 * @return Zoom factor.
 */
double paperstrip_zoom_factor(const struct snapshot *snst);
/**
 * @brief Draw the paperstrip for a snapshot.
 * @param c Cairo drawing context.
 * @param width Available width.
 * @param height Available height.
 * @param snst Snapshot containing the beat events.
 * @param o Paperstrip display options.
 * @param th Drawing theme.
 */
void render_paperstrip(cairo_t *c, double width, double height, const struct snapshot *snst,
	const struct paperstrip_options *o, const struct render_theme *th);
/**
 * @brief Draw the paperstrip legend.
 * @param c Cairo drawing context.
 * @param th Drawing theme.
 * @param x Horizontal origin.
 * @param y Vertical origin.
 * @param font Text size.
 * @param calibrate Nonzero for the calibration legend: 1 with the guide of the cal
 *        value, 2 with that of the provisional estimate.
 * @param guide Nonzero to include the rate guide.
 * @return Horizontal coordinate after the legend.
 */
double render_paperstrip_legend(cairo_t *c, const struct render_theme *th, double x, double y,
	double font, int calibrate, int guide);

#endif
