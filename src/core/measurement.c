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

#include <math.h>
#include <glib/gi18n.h> // _() translates a string, N_() marks one for later translation

#include "measurement.h"
#include "watch_position.h"

/* "Run 2", or "Run" when the number is not known. Free with g_free(). */
gchar *measurement_run_title(int run)
{
	/* TRANSLATORS: title of a run (a period of continuous recording, from
	 * Record to Pause), with its number. Short (tab title) */
	return run > 0 ? g_strdup_printf(_("Run %d"), run) : g_strdup(_("Run"));
}

/* Title of a run or snapshot, as its tab shows it: "Run 2" for a run, "2.3"
 * or "2.3 <name>" for the third snapshot of run 2, plus " (<position>)" for a
 * snapshot when a position is set. Snapshots of older files, without numbers, keep their
 * name ("Snapshot" if none). Free with g_free(). */
gchar *measurement_title(const struct snapshot *s, const char *name)
{
	gchar *base;
	if(s->saved_state) {
		// A run is titled by its number, then the name given to it
		base = measurement_run_title(s->run);
		if(name) {
			gchar *t = g_strdup_printf("%s %s", base, name);
			g_free(base);
			base = t;
		}
	} else if(s->run > 0 && s->snap > 0)
		base = name ? g_strdup_printf("%d.%d %s", s->run, s->snap, name)
			    : g_strdup_printf("%d.%d", s->run, s->snap);
	else
		/* TRANSLATORS: default title of a snapshot tab, short (tab title) */
		base = g_strdup(name ? name : _("Snapshot"));
	/* Only a snapshot has one position; a run may have been measured in several
	 * (its Trend tells them apart), so its title has none */
	int pos = s->saved_state ? POS_NONE : s->position;
	if(pos > POS_NONE && pos < POS_COUNT) {
		gchar *text = g_strdup_printf("%s (%s)", base, watch_position_code(pos));
		g_free(base);
		return text;
	}
	return base;
}

/* The higher goes first: -1 if a does, 1 if b does, 0 if they cannot be told apart
 * (equal, or one of them unknown: not above 0) */
static int higher_first_known(int64_t a, int64_t b)
{
	if(a <= 0 || b <= 0 || a == b) return 0;
	return a > b ? -1 : 1;
}

int measurement_order_compare(
	const struct snapshot *a, int index_a, const struct snapshot *b, int index_b)
{
	int ra = a->run > 0 ? a->run : -1, rb = b->run > 0 ? b->run : -1;
	if(ra != rb) return ra > rb ? -1 : 1;
	if(ra > 0) {
		if(a->saved_state != b->saved_state)
			return a->saved_state ? -1 : 1; // the run before its snapshots
		int r = higher_first_known(a->snap, b->snap);
		if(!r) r = higher_first_known(a->wall_time, b->wall_time);
		if(r) return r;
	}
	return index_a - index_b; // otherwise as they were
}

int measurement_next_snap(const struct snapshot *const *s, int n, int run, int last_taken)
{
	int max = 0;
	for(int i = 0; i < n; i++)
		if(s[i] && !s[i]->saved_state && s[i]->run == run && s[i]->snap > max)
			max = s[i]->snap;
	if(last_taken > max) max = last_taken; // also the closed ones
	return max + 1;
}

int measurement_bph(const struct snapshot *s)
{
	return s->bph ? s->bph : s->guessed_bph;
}

int measurement_watch_fits(int watch_bph, const struct snapshot *s)
{
	return !watch_bph || !measurement_bph(s) || watch_bph == measurement_bph(s);
}

int measurement_same_lift_angle(double a, double b)
{
	return fabs(a - b) < 0.05;
}
