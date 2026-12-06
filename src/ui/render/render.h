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

/* render.c: drawing themes shared by the screen and the PDF report (TG-31) */

#ifndef TG_EXPERT_RENDER_H_INCLUDED
#define TG_EXPERT_RENDER_H_INCLUDED

#include <stddef.h>
#include <cairo.h>

#include "computer.h"
#include "watch_position.h"

enum render_theme_id {
	RENDER_SCREEN,	  // colours on black, as on screen
	RENDER_DOC_COLOR, // on white, for documents
	RENDER_DOC_MONO,  // black and greys; positions differ by symbol
	RENDER_THEME_COUNT
};

struct render_rgb {
	double r, g, b;
};

struct render_theme {
	enum render_theme_id id;
	int monochrome;
	struct render_rgb background;
	struct render_rgb text;	   // titles
	struct render_rgb label;   // scale numbers
	struct render_rgb message; // "no data" messages
	struct render_rgb grid;
	double grid_alpha, grid_minor_alpha;
	double line_scale;		       // multiplies line widths
	double symbol_scale;		       // multiplies the size of the position symbols
	struct render_rgb position[POS_COUNT]; // symbol colours of the positions
	/* Series and scales of the Trend graphs, waveforms and paper strip */
	struct render_rgb axis; // grids, scales and secondary text, with an alpha
	double axis_major_alpha, axis_minor_alpha;
	struct render_rgb rate, amp, be;
	struct render_rgb tic, toc, wave;
};

/**
 * @brief Get a shared drawing theme.
 * @param id Theme identifier.
 * @return Pointer to the shared theme.
 */
const struct render_theme *render_theme_get(enum render_theme_id id);
/**
 * @brief Set a Cairo source colour with opacity.
 * @param cr Cairo drawing context.
 * @param c RGB colour.
 * @param alpha Opacity.
 */
void render_set_rgb(cairo_t *cr, struct render_rgb c, double alpha);
/**
 * @brief Draw the symbol for a watch position.
 * @param cr Cairo drawing context.
 * @param th Drawing theme.
 * @param position Position identifier.
 * @param x Horizontal centre.
 * @param y Vertical centre.
 * @param radius Symbol radius.
 */
void render_position_symbol(cairo_t *cr, const struct render_theme *th, int position, double x,
	double y, double radius);
/**
 * @brief Draw a centred, wrapped message in a graph.
 * @param cr Cairo drawing context.
 * @param th Drawing theme.
 * @param width Available width.
 * @param height Available height.
 * @param message Text to display.
 */
void render_message(cairo_t *cr, const struct render_theme *th, double width, double height,
	const char *message);
/**
 * @brief Draw text at an aligned horizontal position.
 * @param cr Cairo drawing context.
 * @param x Horizontal anchor.
 * @param y Baseline.
 * @param align Horizontal alignment factor.
 * @param text Text to draw.
 */
void render_text(cairo_t *cr, double x, double y, double align, const char *text);
/**
 * @brief Draw a legend of watch position symbols.
 * @param cr Cairo drawing context.
 * @param th Drawing theme.
 * @param x Horizontal origin.
 * @param y Vertical origin.
 * @param font Text size.
 * @param mask Bit mask of positions to include, or zero for all.
 * @return Horizontal coordinate after the legend.
 */
double render_position_legend(
	cairo_t *cr, const struct render_theme *th, double x, double y, double font, unsigned mask);

/**
 * @brief Format the amplitude of a snapshot for display.
 *
 * Returns "244°" when only the mean is available, or "244° (241°/247°)" when
 * the tic and toc were measured separately. The degree sign is UTF-8.
 * @param s Buffer of at least 20 bytes.
 * @param n Buffer size.
 * @param snst Snapshot to read.
 */
void snapshot_amp_string(char *s, size_t n, const struct snapshot *snst);

#endif
