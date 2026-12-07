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

/* waveform_render.c: the averaged waveforms of a snapshot */

#ifndef TG_EXPERT_WAVEFORM_RENDER_H_INCLUDED
#define TG_EXPERT_WAVEFORM_RENDER_H_INCLUDED

#include <cairo.h>

#include "computer.h"
#include "render.h"

enum waveform_kind {
	WAVEFORM_TIC,	// first beat, with the amplitude scale and lift pulse
	WAVEFORM_TOC,	// second beat
	WAVEFORM_PERIOD // the full period, tic and toc windows tinted
};

struct waveform_options {
	enum waveform_kind kind;
	int negative_span; // ms before the beat, from waveform_negative_span()
	double font;	   // text size (on screen from the window width, at least 12)
	int debug_view;
	int show_folded;
	int show_amp_smooth;
	int show_amp_threshold;
	int show_amp_interval;
};

/**
 * @brief Draw a snapshot's averaged waveform.
 * @param c Cairo drawing context.
 * @param width Available width.
 * @param height Available height.
 * @param s Snapshot containing the waveform.
 * @param o Waveform selection and display options.
 * @param th Drawing theme.
 */
void render_waveform(cairo_t *c, double width, double height, const struct snapshot *s,
	const struct waveform_options *o, const struct render_theme *th);
/**
 * @brief Draw the waveform legend.
 * @param c Cairo drawing context.
 * @param th Drawing theme.
 * @param x Horizontal origin.
 * @param y Vertical origin.
 * @param width Width available.
 * @param font Text size, made smaller if the legend does not fit.
 */
void render_waveform_legend(
	cairo_t *c, const struct render_theme *th, double x, double y, double width, double font);

/* output_panel.c: ms shown before a beat, from the current algorithm settings */
/**
 * @brief Determine the waveform's pre-beat display span.
 * @param s Snapshot to display.
 * @return Span in milliseconds.
 */
int waveform_negative_span(const struct snapshot *s);

#endif
