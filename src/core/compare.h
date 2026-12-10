/*
    tg-expert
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

/* compare.c: two runs side by side, before and after (a service, a
 * regulation): by position, from the positional evaluation of each Trend, and
 * over the whole run. Each value says whether it got better or worse: a rate
 * closer to 0, a higher amplitude, a smaller beat error or a smaller difference
 * between positions is better. Used by Tools > Compare runs and the report. */

#ifndef TG_EXPERT_COMPARE_H_INCLUDED
#define TG_EXPERT_COMPARE_H_INCLUDED

#include <stddef.h>

#include "positional.h"
#include "trend.h"

enum compare_quantity {
	COMPARE_RATE,	// s/d: better closer to 0
	COMPARE_AMP,	// degrees: better higher
	COMPARE_BE,	// ms: better smaller
	COMPARE_SPREAD, // s/d, a difference between positions: better smaller
	COMPARE_QUANTITIES
};

/* One value before and after; a side may be missing (not measured) */
struct compare_value {
	int before_ok, after_ok;
	double before, after;
};

struct compare_row {
	int position;		  // enum watch_position; POS_NONE = readings without a position
	double before_s, after_s; // time measured in it, 0 = not measured
	struct compare_value rate, amp, be;
};

struct run_comparison {
	struct compare_row positions[POS_COUNT]; // measured in either run, in display order
	int position_count;
	int named_positions;			 // rows with a named position: without any, the table is left out
	struct compare_row whole;		 // the whole run (position POS_NONE)
	struct compare_value mean_of_positions;	 // POSITIONAL_MEAN_RATE of each, when available
	struct compare_value largest_difference; // POSITIONAL_LARGEST of each, when available
};

/**
 * @brief Compare two Trends: by position and over the whole run.
 * @param before Trend of the run before, or NULL.
 * @param after Trend of the run after, or NULL.
 * @param c Receives the comparison.
 * @return Nonzero if either has something to compare.
 */
int compare_runs(const struct trend *before, const struct trend *after, struct run_comparison *c);
/**
 * @brief Whether a value got better, worse, or about the same.
 * @param quantity One of enum compare_quantity.
 * @param v Value before and after.
 * @return 1 better, -1 worse, 0 about the same or not comparable.
 */
int compare_direction(int quantity, const struct compare_value *v);
/**
 * @brief A value before and after and its change, each as the cell of a table.
 * @param quantity The quantity (enum compare_quantity).
 * @param v The value.
 * @param before, after Its value before and after: "+3.2", or a dash if not measured.
 * @param change The change, with its sign ("−1.5", "±0.0"), or a dash.
 * @param n The size of each of the three.
 */
void compare_cells(int quantity, const struct compare_value *v, char *before, char *after,
	char *change, size_t n);

/**
 * @brief How much closer to 0 a rate came: |before| − |after|, from +10 to −3 s/d
 *        "+7.0". Positive when it came closer, negative when it went away.
 * @param v The value, in s/d (a rate or a difference between positions).
 * @param s Receives the text, or a dash if a side is missing.
 * @param n The size of s.
 */
void compare_toward_zero(const struct compare_value *v, char *s, size_t n);

#endif
