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

/* positional.c: positional evaluation of a Trend against the COSC criteria (ISO 3159)
 * that a timegrapher can estimate, for orientation only (TG-43) */

#ifndef TG_EXPERT_POSITIONAL_H_INCLUDED
#define TG_EXPERT_POSITIONAL_H_INCLUDED

#include <stddef.h>

#include "trend.h"
#include "watch_position.h"

#define POSITIONAL_MIN_S 120   // time measured in a position for it to count (settling excluded)
#define POSITIONAL_SD_WARN 5.0 // rate σ (s/d) beyond which a position is flagged as unsteady
enum positional_criterion {
	POSITIONAL_MEAN_RATE, // average daily rate: −4/+6 s/d
	POSITIONAL_H_V,	      // difference between horizontal and vertical: −6/+8 s/d
	POSITIONAL_LARGEST,   // largest difference between positions: 10 s/d
	POSITIONAL_CRITERIA
};
struct positional_position {
	int readings;				// 0 if not measured
	double seconds, rate, rate_sd, amp, be; // amp 0 = not available
	double tic_amp, toc_amp;		// 0 = not available
	int short_time;				// measured less than POSITIONAL_MIN_S
	int unsteady;				// rate σ beyond POSITIONAL_SD_WARN
	int used;				// a named position counted in the criteria
};
struct positional_criterion_value {
	int available;		 // 0: not measurable with these positions
	double value, low, high; // limits; low = -INFINITY if there is none
	int pass;
};
struct positional_eval {
	struct positional_position pos[POS_COUNT]; // by enum watch_position, POS_NONE = not set
	int multi;				   // two or more named positions are used
	int used, horizontal, vertical;		   // named positions used, of them horizontal and vertical
	int source;				   // single mode: the position evaluated, -1 = all the readings
	double seconds;				   // single mode: time measured in the source
	struct positional_criterion_value criteria[POSITIONAL_CRITERIA];
	int amp_drop_available;
	double amp_drop; // mean amplitude of horizontal minus vertical positions
	int be_max_available;
	double be_max; // largest beat error of the positions used
};
int positional_horizontal(int position);
/* Texts shared by the window and the PDF report */
const char *positional_criterion_name(int criterion);
void positional_limit_text(const struct positional_criterion_value *c, char *s, size_t n);
const char *positional_result_text(const struct positional_eval *e, int criterion);
const char *positional_position_name(int position);
void positional_position_note(const struct positional_eval *e, int position, char *s, size_t n);
void positional_amp_text(const struct positional_position *x, char *s, size_t n);
const char *positional_disclaimer(void);
/* 0 if there is nothing to evaluate (no Trend, no settled reading) */
int positional_evaluate(const struct trend *t, struct positional_eval *e);

#endif
