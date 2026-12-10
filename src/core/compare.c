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

/* Two runs side by side (see compare.h) */

#include "tg.h"

/* Changes smaller than these are "about the same": within what two measurements of
 * the same watch differ */
static const double same[COMPARE_QUANTITIES] = {
	[COMPARE_RATE] = 0.5, [COMPARE_AMP] = 5, [COMPARE_BE] = 0.05, [COMPARE_SPREAD] = 0.5};

static void set_side(struct compare_value *v, int after, int ok, double value)
{
	if(after) {
		v->after_ok = ok;
		v->after = ok ? value : 0;
	} else {
		v->before_ok = ok;
		v->before = ok ? value : 0;
	}
}

static void position_side(struct compare_row *row, int after, const struct positional_position *x)
{
	if(after)
		row->after_s = x->seconds;
	else
		row->before_s = x->seconds;
	set_side(&row->rate, after, 1, x->rate);
	set_side(&row->amp, after, x->amp > 0, x->amp);
	set_side(&row->be, after, 1, x->be);
}

/* The whole run: its settled readings, as the statistics of the Trend page */
static void whole_side(struct compare_row *row, int after, const struct trend *t)
{
	double s = t ? t->rate.n * (double)TREND_INTERVAL_S : 0;
	if(after)
		row->after_s = s;
	else
		row->before_s = s;
	set_side(&row->rate, after, t && t->rate.n, t ? trend_stats_mean(&t->rate) : 0);
	set_side(&row->amp, after, t && t->amp.n, t ? trend_stats_mean(&t->amp) : 0);
	set_side(&row->be, after, t && t->be.n, t ? trend_stats_mean(&t->be) : 0);
}

/* A row for each position measured in either run: the named positions in their
 * order, then the readings without one */
static void position_rows(struct run_comparison *c, const struct positional_eval *e, const int *ok)
{
	for(int p = POS_NONE + 1; p <= POS_COUNT; p++) {
		int pos = p == POS_COUNT ? POS_NONE : p;
		int in[2] = {ok[0] && e[0].pos[pos].readings, ok[1] && e[1].pos[pos].readings};
		if(!in[0] && !in[1]) continue;
		struct compare_row *row = &c->positions[c->position_count++];
		row->position = pos;
		for(int k = 0; k < 2; k++)
			if(in[k]) position_side(row, k, &e[k].pos[pos]);
		if(pos != POS_NONE) c->named_positions++;
	}
}

/* The mean of the positions and their largest difference, of one run. They
 * say something only with two or more positions. */
static void criteria_side(struct run_comparison *c, int k, const struct positional_eval *e)
{
	const struct positional_criterion_value *m = &e->criteria[POSITIONAL_MEAN_RATE];
	const struct positional_criterion_value *l = &e->criteria[POSITIONAL_LARGEST];
	set_side(&c->mean_of_positions, k, e->multi && m->available, m->value);
	set_side(&c->largest_difference, k, e->multi && l->available, l->value);
}

int compare_runs(const struct trend *before, const struct trend *after, struct run_comparison *c)
{
	memset(c, 0, sizeof(*c));
	struct positional_eval e[2];
	int ok[2] = {before && positional_evaluate(before, &e[0]),
		after && positional_evaluate(after, &e[1])};
	position_rows(c, e, ok);
	c->whole.position = POS_NONE;
	whole_side(&c->whole, 0, before);
	whole_side(&c->whole, 1, after);
	for(int k = 0; k < 2; k++)
		if(ok[k]) criteria_side(c, k, &e[k]);
	return ok[0] || ok[1] || c->whole.rate.before_ok || c->whole.rate.after_ok;
}

int compare_direction(int quantity, const struct compare_value *v)
{
	if(quantity < 0 || quantity >= COMPARE_QUANTITIES || !v->before_ok || !v->after_ok)
		return 0;
	double change;
	switch(quantity) {
	case COMPARE_RATE: change = fabs(v->before) - fabs(v->after); break; // closer to 0
	case COMPARE_AMP: change = v->after - v->before; break;
	default: change = v->before - v->after; break; // smaller
	}
	if(change > same[quantity]) return 1;
	if(change < -same[quantity]) return -1;
	return 0;
}

static void value_text(int quantity, int ok, double x, char *s, size_t n)
{
	if(!ok)
		snprintf(s, n, "\xE2\x80\x94");
	else if(quantity == COMPARE_RATE)
		snprintf(s, n, "%+.1f", x);
	else if(quantity == COMPARE_AMP)
		snprintf(s, n, "%.0f", x);
	else if(quantity == COMPARE_BE)
		snprintf(s, n, "%.2f", x);
	else
		snprintf(s, n, "%.1f", x);
}

/* A signed number with a true minus sign, and ± when it rounds to nothing */
static void signed_text(double x, const char *format, char *s, size_t n)
{
	char mag[24];
	snprintf(mag, sizeof(mag), format, fabs(x));
	const char *sign = x < 0 ? "\xE2\x88\x92" : "+";
	if(strspn(mag, "0.,") == strlen(mag)) sign = "\xC2\xB1";
	snprintf(s, n, "%s%s", sign, mag);
}

void compare_toward_zero(const struct compare_value *v, char *s, size_t n)
{
	if(!v->before_ok || !v->after_ok)
		snprintf(s, n, "\xE2\x80\x94");
	else
		signed_text(fabs(v->before) - fabs(v->after), "%.1f", s, n);
}

void compare_cells(int quantity, const struct compare_value *v, char *before, char *after,
	char *change, size_t n)
{
	value_text(quantity, v->before_ok, v->before, before, n);
	value_text(quantity, v->after_ok, v->after, after, n);
	if(!v->before_ok || !v->after_ok) {
		snprintf(change, n, "\xE2\x80\x94");
		return;
	}
	const char *format = quantity == COMPARE_AMP ? "%.0f" : quantity == COMPARE_BE ? "%.2f"
										       : "%.1f";
	signed_text(v->after - v->before, format, change, n);
}
