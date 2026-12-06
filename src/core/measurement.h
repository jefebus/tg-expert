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

/* measurement.c: what the window decides about the runs and snapshots of a
 * session (titles, order, numbers, the watch they fit), without widgets */

#ifndef TG_EXPERT_MEASUREMENT_H_INCLUDED
#define TG_EXPERT_MEASUREMENT_H_INCLUDED

#include <glib.h>

#include "computer.h"

/* "Run 2", or "Run" when the number is not known. g_free(). */
/**
 * @brief Make the display title of a run.
 * @param run Run number, or zero if unknown.
 * @return Newly allocated title; free with g_free().
 */
gchar *measurement_run_title(int run);

/* The title of a run or snapshot as its tab shows it ("Run 2",
 * "2.3 name (DU)"; a run has no position in it); name is the one given by the
 * user, or NULL. g_free(). */
/**
 * @brief Make the tab title for a run or snapshot.
 * @param s Measurement to describe.
 * @param name User-supplied name, or NULL.
 * @return Newly allocated title; free with g_free().
 */
gchar *measurement_title(const struct snapshot *s, const char *name);

/* Order of the tabs, the newest run first: negative if a goes before b. A run goes
 * before its snapshots, which follow by their number, or the time they were taken;
 * the rest stays as it was (index_a and index_b are their positions now). */
/**
 * @brief Compare measurements in tab order.
 * @param a First measurement.
 * @param index_a Current tab index of a.
 * @param b Second measurement.
 * @param index_b Current tab index of b.
 * @return Negative if a precedes b, positive if it follows, or zero.
 */
int measurement_order_compare(
	const struct snapshot *a, int index_a, const struct snapshot *b, int index_b);

/* The number of the next snapshot of a run: one after the highest in s (the
 * entries of the session) and after last_taken, the highest given in the run being
 * recorded, which also counts the closed ones (0 if run is another). */
/**
 * @brief Find the next snapshot number within a run.
 * @param s Session measurements.
 * @param n Number of entries in s.
 * @param run Run to number the snapshot in.
 * @param last_taken Highest number already given in the current run, or zero.
 * @return Next snapshot number.
 */
int measurement_next_snap(const struct snapshot *const *s, int n, int run, int last_taken);

/* The beat rate a measurement was taken at: the one set, or the one found */
/**
 * @brief Resolve the beat rate used for a measurement.
 * @param s Measurement to inspect.
 * @return Set beat rate, or the detected rate when guessing.
 */
int measurement_bph(const struct snapshot *s);

/* A saved watch fits a measurement if its bph is that of the measurement (or
 * "guess"): only the lift angle can be corrected, a wrong bph cannot */
/**
 * @brief Test whether a saved watch's beat rate fits a measurement.
 * @param watch_bph Watch beat rate, or the value for guessing.
 * @param s Measurement to match.
 * @return Nonzero if the watch fits.
 */
int measurement_watch_fits(int watch_bph, const struct snapshot *s);

/* Two lift angles (degrees) that are the same one */
/**
 * @brief Compare lift angles at the precision used by the application.
 * @param a First angle in degrees.
 * @param b Second angle in degrees.
 * @return Nonzero if the angles are equivalent.
 */
int measurement_same_lift_angle(double a, double b);

#endif
