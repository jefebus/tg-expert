/*
    tg-expert
    Copyright (C) 2026 jefebus

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 2 as
    published by the Free Software Foundation.
*/

/* Positional evaluation (TG-43): the per-position statistics of a Trend checked
 * against the criteria of ISO 3159 (COSC) that a timegrapher session can estimate.
 * ISO 3159 tests a movement for 15 days in five positions at three temperatures;
 * its mean and greatest variation of rates, thermal variation and rate resumption
 * cannot be measured here, and the rates are timegrapher rates, not daily rates.
 * The result is for orientation only.
 *
 * With one position (or no position set) only the average daily rate applies, of
 * that position (or of all the readings). With two or more positions, the average
 * daily rate is the mean of the position means (each position counts the same, as
 * in the standard), and the largest difference between positions and, with a
 * horizontal and a vertical position, the difference between them are added. */

#include "tg.h"

/* The limits of ISO 3159 for movements over 20 mm, in s/d */
static const struct {
	double low, high;
} limits[POSITIONAL_CRITERIA] = {
	[POSITIONAL_MEAN_RATE] = {-4, 6},
	[POSITIONAL_H_V] = {-6, 8},
	[POSITIONAL_LARGEST] = {-INFINITY, 10},
};

int positional_horizontal(int position)
{
	return position == POS_DU || position == POS_DD;
}

const char *positional_criterion_name(int criterion)
{
	switch(criterion) {
	/* TRANSLATORS: positional evaluation: COSC criterion (ISO 3159), the mean of the positions */
	case POSITIONAL_MEAN_RATE: return _("Average daily rate");
	/* TRANSLATORS: positional evaluation: COSC criterion (ISO 3159) */
	case POSITIONAL_H_V: return _("Difference horizontal \xE2\x88\x92 vertical");
	/* TRANSLATORS: positional evaluation: COSC criterion (ISO 3159), "largest variation in rates" */
	case POSITIONAL_LARGEST: return _("Largest difference between positions");
	}
	return "";
}

void positional_limit_text(const struct positional_criterion_value *c, char *s, size_t n)
{
	if(isinf(c->low))
		snprintf(s, n, "\xE2\x89\xA4 %g s/d", c->high);
	else
		snprintf(s, n, "%+g / %+g s/d", c->low, c->high);
}

const char *positional_result_text(const struct positional_eval *e, int criterion)
{
	const struct positional_criterion_value *c = &e->criteria[criterion];
	if(c->available)
		/* TRANSLATORS: positional evaluation: the value is within the COSC limit */
		return c->pass
			? _("within")
			:
			/* TRANSLATORS: positional evaluation: the value is outside the COSC limit */
			_("outside");
	return !e->multi ? _("needs two or more positions")
			 : _("needs a horizontal and a vertical position");
}

const char *positional_position_name(int position)
{
	/* TRANSLATORS: positional evaluation: readings taken with no watch position set */
	return position == POS_NONE ? _("Not set") : watch_position_label(position);
}

void positional_position_note(const struct positional_eval *e, int position, char *s, size_t n)
{
	const struct positional_position *x = &e->pos[position];
	*s = 0;
	if(x->short_time)
		/* TRANSLATORS: positional evaluation: the position was measured too briefly to count */
		g_strlcpy(s, _("too short"), n);
	else if(position == POS_NONE && e->multi)
		/* TRANSLATORS: positional evaluation: readings without a position are not counted */
		g_strlcpy(s, _("not counted"), n);
	if(x->unsteady) {
		if(*s) g_strlcat(s, ", ", n);
		/* TRANSLATORS: positional evaluation: the rate varies much in this position */
		g_strlcat(s, _("unsteady rate"), n);
	}
}

void positional_amp_text(const struct positional_position *x, char *s, size_t n)
{
	// As in the results bar: the mean, then tic/toc when measured separately
	if(x->amp > 0 && x->tic_amp > 0 && x->toc_amp > 0)
		snprintf(s, n, "%.0f (%.0f/%.0f)", x->amp, x->tic_amp, x->toc_amp);
	else if(x->amp > 0)
		snprintf(s, n, "%.0f", x->amp);
	else
		snprintf(s, n, "\xE2\x80\x94");
}

const char *positional_disclaimer(void)
{
	return _(
		"For orientation only, not a certification. ISO 3159 tests a bare movement for "
		"15 days, in five positions and at three temperatures, with daily rates; here the "
		"rates are those of the timegrapher, and the mean and greatest variation of rates, "
		"the thermal variation and the rate resumption cannot be evaluated.");
}


static void set_criterion(struct positional_eval *e, int i, double value)
{
	struct positional_criterion_value *c = &e->criteria[i];
	c->available = 1;
	c->value = value;
	// Compared as shown, with one decimal
	double shown = round(value * 10) / 10;
	c->pass = shown >= c->low && shown <= c->high;
}

/* The measurements of position p of the Trend, and whether it counts */
static void evaluate_position(struct positional_eval *e, const struct trend *t, int p)
{
	struct positional_position *x = &e->pos[p];
	const struct trend_stats *r = &t->pos_rate[p];
	x->readings = r->n;
	if(!r->n) return;
	x->seconds = (double)r->n * TREND_INTERVAL_S;
	x->rate = trend_stats_mean(r);
	x->rate_sd = trend_stats_sd(r);
	x->amp = t->pos_amp[p].n ? trend_stats_mean(&t->pos_amp[p]) : 0;
	x->tic_amp = t->pos_tic_amp[p].n ? trend_stats_mean(&t->pos_tic_amp[p]) : 0;
	x->toc_amp = t->pos_toc_amp[p].n ? trend_stats_mean(&t->pos_toc_amp[p]) : 0;
	x->be = trend_stats_mean(&t->pos_be[p]);
	x->short_time = x->seconds < POSITIONAL_MIN_S;
	x->unsteady = x->rate_sd > POSITIONAL_SD_WARN;
	x->used = p != POS_NONE && !x->short_time;
}

/* One position, or the readings of the whole Trend: only the mean rate */
static void evaluate_single(struct positional_eval *e, const struct trend *t)
{
	if(e->used != 1) {
		e->seconds = (double)t->rate.n * TREND_INTERVAL_S;
		set_criterion(e, POSITIONAL_MEAN_RATE, trend_stats_mean(&t->rate));
		return;
	}
	for(int p = POS_NONE + 1; p < POS_COUNT; p++)
		if(e->pos[p].used) e->source = p;
	e->seconds = e->pos[e->source].seconds;
	set_criterion(e, POSITIONAL_MEAN_RATE, e->pos[e->source].rate);
}

/* Sums of the horizontal or of the vertical positions */
struct position_group {
	int count, amps;
	double rate, amp;
};

/* The differences between the positions measured */
static void evaluate_multi(struct positional_eval *e)
{
	struct position_group horizontal = {0}, vertical = {0};
	double sum = 0, lo = INFINITY, hi = -INFINITY;
	for(int p = POS_NONE + 1; p < POS_COUNT; p++) {
		const struct positional_position *x = &e->pos[p];
		if(!x->used) continue;
		sum += x->rate;
		if(x->rate < lo) lo = x->rate;
		if(x->rate > hi) hi = x->rate;
		if(!e->be_max_available || x->be > e->be_max) e->be_max = x->be;
		e->be_max_available = 1;
		struct position_group *g = positional_horizontal(p) ? &horizontal : &vertical;
		g->count++;
		g->rate += x->rate;
		if(x->amp > 0) {
			g->amp += x->amp;
			g->amps++;
		}
	}
	set_criterion(e, POSITIONAL_MEAN_RATE, sum / e->used);
	set_criterion(e, POSITIONAL_LARGEST, hi - lo);
	if(horizontal.count && vertical.count)
		set_criterion(e, POSITIONAL_H_V,
			horizontal.rate / horizontal.count - vertical.rate / vertical.count);
	if(horizontal.amps && vertical.amps) {
		e->amp_drop_available = 1;
		e->amp_drop = horizontal.amp / horizontal.amps - vertical.amp / vertical.amps;
	}
}

int positional_evaluate(const struct trend *t, struct positional_eval *e)
{
	memset(e, 0, sizeof(*e));
	e->source = -1;
	for(int i = 0; i < POSITIONAL_CRITERIA; i++) {
		e->criteria[i].low = limits[i].low;
		e->criteria[i].high = limits[i].high;
	}
	if(!t || !t->rate.n) return 0;

	for(int p = POS_NONE; p < POS_COUNT; p++) {
		evaluate_position(e, t, p);
		if(!e->pos[p].used) continue;
		e->used++;
		if(positional_horizontal(p))
			e->horizontal++;
		else
			e->vertical++;
	}
	e->multi = e->used >= 2;
	if(e->multi)
		evaluate_multi(e);
	else
		evaluate_single(e, t);
	return 1;
}
