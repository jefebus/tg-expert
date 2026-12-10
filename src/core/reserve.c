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

/* The power reserve test (see reserve.h). The test follows the Trend of its run:
 * the watch has stopped when no reading has come for RESERVE_STOP_CONFIRM_S, and
 * the stop is the time of the last reading. Until the user finishes, a stop is
 * not final: if readings come again (the signal was lost, the watch had not
 * stopped), the test goes on by itself. */

#include "tg.h"

void reserve_init(struct reserve *r, int position, double nominal_h)
{
	memset(r, 0, sizeof(*r));
	r->state = RESERVE_CONFIG;
	r->position = position > POS_NONE && position < POS_COUNT ? position : POS_NONE;
	r->nominal_h = nominal_h > 0 && nominal_h <= RESERVE_MAX_NOMINAL_H ? nominal_h : 0;
}

gchar *reserve_run_name(void)
{
	/* TRANSLATORS: name of the run of a power reserve test, short (tab title) */
	return g_strdup(_("Reserve"));
}

void reserve_begin(struct reserve *r, int run, const struct trend *t)
{
	r->state = RESERVE_RUNNING;
	r->run = run;
	r->trend_start_us = t && t->count ? t->start_us : 0;
	r->seen_count = t ? t->count : 0;
	r->waiting_count = 0;
	r->end_s = 0;
}

int reserve_active(const struct reserve *r)
{
	return r->state == RESERVE_RUNNING || r->state == RESERVE_STOPPED ||
		r->state == RESERVE_FULL || r->state == RESERVE_ENDED;
}

static double last_reading_s(const struct trend *t)
{
	return t && t->count ? t->samples[t->count - 1].t : 0;
}

static double now_s(const struct trend *t, gint64 now_us)
{
	double s = (now_us - t->start_us) / 1e6;
	return s > 0 ? s : 0;
}

double reserve_elapsed_s(const struct reserve *r, const struct trend *t, gint64 now_us)
{
	if(r->state == RESERVE_STOPPED || r->state == RESERVE_FULL || r->state == RESERVE_ENDED)
		return r->end_s;
	if(r->state != RESERVE_RUNNING || !t || !t->count) return 0;
	return now_s(t, now_us);
}

double reserve_silence_s(const struct reserve *r, const struct trend *t, gint64 now_us)
{
	if(r->state != RESERVE_RUNNING || !t || !t->count) return 0;
	double s = now_s(t, now_us) - last_reading_s(t);
	return s > 0 ? s : 0;
}

/* The run ended, or its Trend started over: the test no longer controls it */
static int run_lost(struct reserve *r, const struct trend *t, int recording, int run_number)
{
	if(!recording || run_number != r->run || !t) return 1;
	if(!r->trend_start_us) {
		if(t->count) r->trend_start_us = t->start_us; // the first reading
		return 0;
	}
	return !t->count || t->start_us != r->trend_start_us;
}

int reserve_update(struct reserve *r, const struct trend *t, gint64 now_us, int recording,
	int run_number)
{
	if(r->state != RESERVE_RUNNING && r->state != RESERVE_STOPPED) return 0;
	if(run_lost(r, t, recording, run_number)) {
		r->state = RESERVE_CANCELLED;
		return 1;
	}
	int new_readings = t->count > r->seen_count;
	r->seen_count = t->count;
	// A stop that was not one: the readings came again, the test goes on
	if(r->state == RESERVE_STOPPED) {
		if(!new_readings) return 0;
		r->state = RESERVE_RUNNING;
		r->end_s = 0;
		return 1;
	}
	if(t->full) {
		r->state = RESERVE_FULL;
		r->end_s = last_reading_s(t);
		return 1;
	}
	if(t->count >= RESERVE_MIN_READINGS && t->count > r->waiting_count &&
		reserve_silence_s(r, t, now_us) >= RESERVE_STOP_CONFIRM_S) {
		r->state = RESERVE_STOPPED;
		r->end_s = last_reading_s(t);
		return 1;
	}
	return 0;
}

void reserve_keep_waiting(struct reserve *r, const struct trend *t)
{
	if(r->state != RESERVE_STOPPED) return;
	r->state = RESERVE_RUNNING;
	r->end_s = 0;
	r->waiting_count = t ? t->count : 0;
}

void reserve_end(struct reserve *r, const struct trend *t, gint64 now_us)
{
	UNUSED(now_us);
	if(r->state != RESERVE_RUNNING && r->state != RESERVE_STOPPED) return;
	r->state = RESERVE_ENDED;
	r->end_s = last_reading_s(t);
}

void reserve_window_stats(const struct trend *t, double from_s, double to_s,
	struct reserve_window *window)
{
	memset(window, 0, sizeof(*window));
	window->from_s = from_s;
	window->to_s = to_s;
	if(!t) return;
	for(int i = 0; i < t->count; i++) {
		const struct trend_sample *x = &t->samples[i];
		if(x->t < from_s) continue;
		if(x->t > to_s) break;
		if(x->settling) continue;
		trend_stats_add(&window->rate, x->rate);
		trend_stats_add(&window->be, x->be);
		if(x->amp > 0) trend_stats_add(&window->amp, x->amp);
	}
}

/* When the amplitude, averaged over RESERVE_WINDOW_S, first falls below `limit`;
 * -1 if it never does. The average needs a third of the readings of the window. */
static double amplitude_below(const struct trend *t, double end_s, double limit)
{
	int need = RESERVE_WINDOW_S / TREND_INTERVAL_S / 3;
	double sum = 0;
	int n = 0, first = 0;
	for(int i = 0; i < t->count && t->samples[i].t <= end_s; i++) {
		const struct trend_sample *x = &t->samples[i];
		if(x->settling || x->amp <= 0) continue;
		sum += x->amp;
		n++;
		for(; first < i && t->samples[first].t < x->t - RESERVE_WINDOW_S; first++) {
			const struct trend_sample *y = &t->samples[first];
			if(y->settling || y->amp <= 0) continue;
			sum -= y->amp;
			n--;
		}
		if(n >= need && sum / n < limit) return x->t;
	}
	return -1;
}

/* The slope of the amplitude, degrees per hour, by least squares over the first day
 * (or the test, if shorter); NAN with less than an hour of readings */
static double amplitude_slope(const struct trend *t, double end_s)
{
	double limit = end_s < RESERVE_DAY_S ? end_s : RESERVE_DAY_S;
	double sx = 0, sy = 0, sxx = 0, sxy = 0, first = -1, last = -1;
	int n = 0;
	for(int i = 0; i < t->count && t->samples[i].t <= limit; i++) {
		const struct trend_sample *x = &t->samples[i];
		if(x->settling || x->amp <= 0) continue;
		double h = x->t / 3600.0;
		sx += h;
		sy += x->amp;
		sxx += h * h;
		sxy += h * x->amp;
		n++;
		if(first < 0) first = x->t;
		last = x->t;
	}
	if(n < 2 || last - first < 3600) return NAN;
	double d = n * sxx - sx * sx;
	return d > 0 ? (n * sxy - sx * sy) / d : NAN;
}

void reserve_results(const struct trend *t, double end_s, double nominal_h,
	struct reserve_results *res)
{
	memset(res, 0, sizeof(*res));
	res->running_s = end_s;
	res->nominal_h = nominal_h;
	res->below_amp_1_s = res->below_amp_2_s = -1;
	res->amp_slope_per_h = NAN;
	if(!t || !t->count) return;
	// The start: the first settled readings
	double s0 = end_s;
	for(int i = 0; i < t->count; i++)
		if(!t->samples[i].settling) {
			s0 = t->samples[i].t;
			break;
		}
	reserve_window_stats(t, s0, s0 + RESERVE_WINDOW_S, &res->start);
	// 24 h: centred on it, if the watch ran that long
	res->has_day = end_s >= RESERVE_DAY_S + RESERVE_WINDOW_S / 2;
	if(res->has_day)
		reserve_window_stats(t, RESERVE_DAY_S - RESERVE_WINDOW_S / 2,
			RESERVE_DAY_S + RESERVE_WINDOW_S / 2, &res->day);
	// The end: the last readings before it stopped
	double e0 = end_s - RESERVE_WINDOW_S;
	reserve_window_stats(t, e0 > s0 ? e0 : s0, end_s, &res->end);

	struct reserve_window all;
	reserve_window_stats(t, 0, end_s, &all);
	res->rate = all.rate;
	res->accumulated_s = all.rate.n ? trend_stats_mean(&all.rate) * end_s / 86400.0 : 0;
	res->amp_slope_per_h = amplitude_slope(t, end_s);
	res->below_amp_1_s = amplitude_below(t, end_s, RESERVE_LOW_AMP_1);
	res->below_amp_2_s = amplitude_below(t, end_s, RESERVE_LOW_AMP_2);
}

/* "rate +4.2 s/d, amplitude 292°, beat error 0.12 ms", without what is not known */
static void append_window(GString *s, const char *label, const struct reserve_window *w)
{
	g_string_append_printf(s, "%s:", label);
	const char *sep = " ";
	if(w->rate.n) {
		/* TRANSLATORS: results of the power reserve test; %+.1f is a rate in s/d */
		g_string_append_printf(s, _("%srate %+.1f s/d"), sep, trend_stats_mean(&w->rate));
		sep = ", ";
	}
	if(w->amp.n) {
		/* TRANSLATORS: results of the power reserve test; %.0f is an amplitude in degrees */
		g_string_append_printf(s, _("%samplitude %.0f\xC2\xB0"), sep, trend_stats_mean(&w->amp));
		sep = ", ";
	}
	if(w->be.n)
		/* TRANSLATORS: results of the power reserve test; %.2f is a beat error in ms */
		g_string_append_printf(s, _("%sbeat error %.2f ms"), sep, trend_stats_mean(&w->be));
	if(!w->rate.n && !w->amp.n && !w->be.n)
		/* TRANSLATORS: results of the power reserve test: no readings in that stretch */
		g_string_append_printf(s, " %s", _("no readings"));
	g_string_append_c(s, '\n');
}

/* "Power reserve test, Dial up. The watch stopped." */
static void append_title(GString *s, int state, int position)
{
	const char *where = watch_position_code(position) ? watch_position_label(position) : NULL;
	if(where)
		/* TRANSLATORS: first line of the results of the power reserve test; %s is the
		 * position, "Dial up" */
		g_string_append_printf(s, _("Power reserve test, %s."), where);
	else
		g_string_append(s, _("Power reserve test."));
	g_string_append_c(s, ' ');
	g_string_append(s, state == RESERVE_STOPPED ? _("The watch stopped.") : state == RESERVE_FULL ? _("The Trend is full: the watch was still running.")
												      : _("Ended before the watch stopped."));
	g_string_append_c(s, '\n');
}

/* The running time, against the nominal reserve if it was given */
static void append_running(GString *s, const struct reserve_results *res)
{
	char d[32];
	format_duration(d, sizeof(d), res->running_s);
	/* TRANSLATORS: results of the power reserve test; %s is a time, 41:12:30 */
	g_string_append_printf(s, _("Running time: %s"), d);
	if(res->nominal_h > 0) {
		double diff = res->running_s - res->nominal_h * 3600;
		char dd[32];
		format_duration(dd, sizeof(dd), fabs(diff));
		/* TRANSLATORS: results of the power reserve test: the running time against the
		 * nominal reserve; %g is hours, then a signed time and a signed percentage */
		g_string_append_printf(s, _(" (nominal %g h: %s%s, %+.0f %%)"), res->nominal_h,
			diff < 0 ? "\xE2\x88\x92" : "+", dd, 100 * diff / (res->nominal_h * 3600));
	}
	g_string_append_c(s, '\n');
}

/* The change from the start to 24 h, as the isochronism of chronometer tests */
static void append_isochronism(GString *s, const struct reserve_results *res)
{
	if(!res->has_day || !res->start.rate.n || !res->day.rate.n) return;
	/* TRANSLATORS: results of the power reserve test: the change from the start to
	 * 24 h, as the isochronism of chronometer tests */
	g_string_append_printf(s, _("Isochronism 0\xE2\x80\x93"
				    "24 h: rate %+.1f s/d"),
		trend_stats_mean(&res->day.rate) - trend_stats_mean(&res->start.rate));
	if(res->start.amp.n && res->day.amp.n)
		/* TRANSLATORS: continues the isochronism line; %+.0f is degrees */
		g_string_append_printf(s, _(", amplitude %+.0f\xC2\xB0"),
			trend_stats_mean(&res->day.amp) - trend_stats_mean(&res->start.amp));
	g_string_append_c(s, '\n');
}

/* The mean rate, the change of the amplitude and when it fell below the limits */
static void append_trends(GString *s, const struct reserve_results *res)
{
	if(res->rate.n)
		/* TRANSLATORS: results of the power reserve test: the mean rate, and what it
		 * makes over the running time, in seconds */
		g_string_append_printf(s, _("Mean rate %+.1f s/d: about %+.1f s over the test\n"),
			trend_stats_mean(&res->rate), res->accumulated_s);
	if(isfinite(res->amp_slope_per_h))
		/* TRANSLATORS: results of the power reserve test; %.1f is degrees per hour */
		g_string_append_printf(s, _("Amplitude change: %+.1f\xC2\xB0 per hour (first 24 h)\n"),
			res->amp_slope_per_h);
	const double below[2] = {res->below_amp_1_s, res->below_amp_2_s};
	const int limits[2] = {RESERVE_LOW_AMP_1, RESERVE_LOW_AMP_2};
	for(int i = 0; i < 2; i++) {
		if(below[i] < 0) continue;
		char d[32];
		format_duration(d, sizeof(d), below[i]);
		/* TRANSLATORS: results of the power reserve test; %d is degrees, %s a time */
		g_string_append_printf(s, _("Amplitude below %d\xC2\xB0 after %s\n"), limits[i], d);
	}
}

gchar *reserve_results_text(const struct reserve_results *res, int state, int position)
{
	GString *s = g_string_new(NULL);
	append_title(s, state, position);
	append_running(s, res);
	/* TRANSLATORS: results of the power reserve test: the first readings */
	append_window(s, _("Start"), &res->start);
	if(res->has_day)
		/* TRANSLATORS: results of the power reserve test: around 24 hours */
		append_window(s, _("After 24 h"), &res->day);
	/* TRANSLATORS: results of the power reserve test: the last readings before it stopped */
	append_window(s, _("End"), &res->end);
	append_isochronism(s, res);
	append_trends(s, res);
	// Without the last line end
	if(s->len && s->str[s->len - 1] == '\n') g_string_truncate(s, s->len - 1);
	return g_string_free(s, FALSE);
}
