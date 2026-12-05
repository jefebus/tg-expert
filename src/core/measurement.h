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
gchar *measurement_run_title(int run);

/* The title of a run or snapshot as its tab shows it ("Run 2",
 * "2.3 name (DU)"; a run has no position in it); name is the one given by the
 * user, or NULL. g_free(). */
gchar *measurement_title(const struct snapshot *s, const char *name);

/* Order of the tabs, the newest run first: negative if a goes before b. A run goes
 * before its snapshots, which follow by their number, or the time they were taken;
 * the rest stays as it was (index_a and index_b are their positions now). */
int measurement_order_compare(
	const struct snapshot *a, int index_a, const struct snapshot *b, int index_b);

/* The number of the next snapshot of a run: one after the highest in s (the
 * entries of the session) and after last_taken, the highest given in the run being
 * recorded, which also counts the closed ones (0 if run is another). */
int measurement_next_snap(const struct snapshot *const *s, int n, int run, int last_taken);

/* The beat rate a measurement was taken at: the one set, or the one found */
int measurement_bph(const struct snapshot *s);

/* A saved watch fits a measurement if its bph is that of the measurement (or
 * "guess"): only the lift angle can be corrected, a wrong bph cannot */
int measurement_watch_fits(int watch_bph, const struct snapshot *s);

/* Two lift angles (degrees) that are the same one */
int measurement_same_lift_angle(double a, double b);

#endif
