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

void render_waveform(cairo_t *c, double width, double height, const struct snapshot *s,
	const struct waveform_options *o, const struct render_theme *th);
double render_waveform_legend(
	cairo_t *c, const struct render_theme *th, double x, double y, double font);

/* output_panel.c: ms shown before a beat, from the current algorithm settings */
int waveform_negative_span(const struct snapshot *s);

#endif
