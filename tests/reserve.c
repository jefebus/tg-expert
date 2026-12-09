/* The power reserve test (reserve.c): the stop found and confirmed, a loss of
 * the signal that is not one, the end of the run, and the results of a watch
 * that runs down in 40 hours */
#include <assert.h>

#include "../src/tg.h"

#define S (G_USEC_PER_SEC)
#define HOURS_40 (40 * 3600)

static struct processing_buffers dummy_pb; // trend_update() only checks that there is one

/* A reading at time us (audio clock) */
static void reading(struct trend *t, double rate, double amp, gint64 us)
{
	struct snapshot *s = calloc(1, sizeof(*s));
	assert(s);
	s->pb = &dummy_pb;
	s->guessed_bph = 21600;
	s->la = 52;
	s->nominal_sr = 44100;
	s->rate = rate;
	s->be = 0.2;
	s->amp = amp;
	s->reading_us = us;
	trend_update(t, s, POS_DU);
	free(s);
}

/* The watch at s seconds: its amplitude falls from 300 to 150 degrees in 40 h, and its
 * rate with it, from +3 s/d */
static double amp_at(double s)
{
	return 300 - 150 * s / HOURS_40;
}

static double rate_at(double s)
{
	return 3 + (amp_at(s) - 300) * 0.05;
}

/* The clock goes on without readings, in steps of 10 s, as refresh() updates the test */
static void silence(struct reserve *r, struct trend *t, gint64 *now, double seconds)
{
	for(double s = 0; s < seconds; s += 10) {
		*now += 10 * S;
		reserve_update(r, t, *now, 1, 1);
	}
}

int main(void)
{
	struct trend *t = trend_new();
	assert(t);
	struct reserve r;
	reserve_init(&r, POS_DU, 40);
	assert(r.state == RESERVE_CONFIG && !reserve_active(&r) && r.nominal_h == 40);
	reserve_init(&r, POS_COUNT, -1);
	assert(r.position == POS_NONE && r.nominal_h == 0);
	reserve_init(&r, POS_DU, 40);
	reserve_begin(&r, 1, t);
	assert(r.state == RESERVE_RUNNING && reserve_active(&r));

	// Before the first reading nothing is stopped, however long
	gint64 now = 1000 * S;
	silence(&r, t, &now, 2 * RESERVE_STOP_CONFIRM_S);
	assert(r.state == RESERVE_RUNNING && reserve_elapsed_s(&r, t, now) == 0);

	// Nor with a few readings: the watch has not been running yet
	gint64 start = now;
	for(int i = 0; i < RESERVE_MIN_READINGS - 1; i++) {
		now += TREND_INTERVAL_S * S;
		reading(t, rate_at(0), amp_at(0), now);
		assert(!reserve_update(&r, t, now, 1, 1));
	}
	silence(&r, t, &now, 2 * RESERVE_STOP_CONFIRM_S);
	assert(r.state == RESERVE_RUNNING);

	// 40 hours of readings, with a loss of the signal shorter than the confirmation
	trend_reset(t);
	reserve_begin(&r, 1, t);
	now = start;
	while(1) {
		now += TREND_INTERVAL_S * S;
		double s = (now - start) / 1e6;
		if(s > HOURS_40) break;
		if(s > 10 * 3600 && s < 10 * 3600 + RESERVE_STOP_CONFIRM_S - 30) {
			assert(!reserve_update(&r, t, now, 1, 1)); // no readings meanwhile
			continue;
		}
		reading(t, rate_at(s), amp_at(s), now);
		assert(!reserve_update(&r, t, now, 1, 1));
	}
	assert(r.state == RESERVE_RUNNING);
	double last = t->samples[t->count - 1].t;
	assert(fabs(reserve_elapsed_s(&r, t, now) - (now - t->start_us) / 1e6) < 1e-6);

	// It stops: confirmed after RESERVE_STOP_CONFIRM_S without readings, at the last one
	silence(&r, t, &now, RESERVE_STOP_CONFIRM_S - 20);
	assert(r.state == RESERVE_RUNNING && reserve_silence_s(&r, t, now) > 200);
	silence(&r, t, &now, 30);
	assert(r.state == RESERVE_STOPPED && r.end_s == last && reserve_active(&r));
	assert(reserve_elapsed_s(&r, t, now) == last && reserve_silence_s(&r, t, now) == 0);

	// The results
	struct reserve_results res;
	reserve_results(t, r.end_s, r.nominal_h, &res);
	assert(fabs(res.running_s - HOURS_40) < 5);
	assert(fabs(trend_stats_mean(&res.start.amp) - 299) < 1.5);
	assert(res.has_day && fabs(trend_stats_mean(&res.day.amp) - amp_at(24 * 3600)) < 0.5);
	assert(fabs(trend_stats_mean(&res.end.amp) - 151) < 1.5);
	assert(fabs(trend_stats_mean(&res.day.rate) - rate_at(24 * 3600)) < 0.05);
	assert(fabs(res.amp_slope_per_h + 150.0 / 40) < 0.05);
	// Below 200 at 26:40, below 180 at 32:00, the average of 10 minutes a little later
	assert(res.below_amp_1_s > 26.66 * 3600 && res.below_amp_1_s < 26.66 * 3600 + 600);
	assert(res.below_amp_2_s > 32 * 3600 && res.below_amp_2_s < 32 * 3600 + 600);
	assert(fabs(res.accumulated_s - trend_stats_mean(&res.rate) * res.running_s / 86400) < 1e-6);
	assert(res.rate.n == t->rate.n);
	gchar *text = reserve_results_text(&res, r.state, POS_DU);
	assert(strstr(text, "The watch stopped.") && strstr(text, "Running time: 39:59:58"));
	assert(strstr(text, "nominal 40 h") && strstr(text, "After 24 h: rate"));
	assert(strstr(text, "Isochronism") && strstr(text, "Amplitude below 180"));
	assert(text[strlen(text) - 1] != '\n');
	g_free(text);
	// A shorter test has no 24 h, nor amplitude lows
	reserve_results(t, 3600, 0, &res);
	assert(!res.has_day && res.below_amp_1_s < 0 && res.nominal_h == 0);
	text = reserve_results_text(&res, RESERVE_ENDED, POS_NONE);
	assert(strstr(text, "Ended before") && !strstr(text, "nominal") && !strstr(text, "After 24 h"));
	assert(!strstr(text, "Isochronism"));
	g_free(text);

	// Readings again: it had not stopped, the test goes on by itself
	now += TREND_INTERVAL_S * S;
	reading(t, -10, 140, now);
	assert(reserve_update(&r, t, now, 1, 1) && r.state == RESERVE_RUNNING && r.end_s == 0);
	silence(&r, t, &now, RESERVE_STOP_CONFIRM_S + 10);
	assert(r.state == RESERVE_STOPPED);
	// Keep waiting: no stop until readings come
	reserve_keep_waiting(&r, t);
	assert(r.state == RESERVE_RUNNING);
	silence(&r, t, &now, 3 * RESERVE_STOP_CONFIRM_S);
	assert(r.state == RESERVE_RUNNING);
	now += TREND_INTERVAL_S * S;
	reading(t, -10, 140, now);
	silence(&r, t, &now, RESERVE_STOP_CONFIRM_S + 10);
	assert(r.state == RESERVE_STOPPED);

	// Ended by the user: at the last reading
	reserve_keep_waiting(&r, t);
	reserve_end(&r, t, now);
	assert(r.state == RESERVE_ENDED && r.end_s == t->samples[t->count - 1].t);
	assert(!reserve_update(&r, t, now, 1, 1));

	// A full Trend: the watch still runs
	reserve_begin(&r, 1, t);
	t->full = 1;
	assert(reserve_update(&r, t, now, 1, 1) && r.state == RESERVE_FULL);
	t->full = 0;

	// The run ended, another run, or its Trend started over: no longer controlled
	reserve_begin(&r, 1, t);
	assert(reserve_update(&r, t, now, 0, 1) && r.state == RESERVE_CANCELLED);
	assert(!reserve_active(&r));
	reserve_begin(&r, 1, t);
	assert(reserve_update(&r, t, now, 1, 2) && r.state == RESERVE_CANCELLED);
	reserve_begin(&r, 1, t);
	trend_reset(t);
	assert(reserve_update(&r, t, now, 1, 1) && r.state == RESERVE_CANCELLED);
	reserve_begin(&r, 1, t);
	now += TREND_INTERVAL_S * S;
	reading(t, 3, 300, now);
	assert(!reserve_update(&r, t, now, 1, 1) && r.trend_start_us == t->start_us);
	trend_free(t);
	return 0;
}
