/* TG-11: the guided positional measurement (guided.c): presets, the choice of
 * the run, and the steps driven by the readings of a Trend */
#include <assert.h>

#include "../src/tg.h"

#define S (G_USEC_PER_SEC)

static struct processing_buffers dummy_pb; // trend_update() only checks that there is one

/* A Trend reading at time us (audio clock), in position pos */
static void reading(struct trend *t, int pos, gint64 us)
{
	struct snapshot *s = calloc(1, sizeof(*s));
	assert(s);
	s->pb = &dummy_pb;
	s->guessed_bph = 21600;
	s->la = 52;
	s->nominal_sr = 44100;
	s->rate = pos == POS_DU ? 3 : -2;
	s->be = 0.1;
	s->amp = 280;
	s->reading_us = us;
	trend_update(t, s, pos);
	free(s);
}

/* Readings every TREND_INTERVAL_S from *now, with guided_update() after each
 * one, as refresh() does, until the step changes or n readings; returns how
 * many were given */
static int measure(struct guided *g, struct trend *t, gint64 *now, int n, int run)
{
	int step = g->step;
	enum guided_state state = g->state;
	int i;
	for(i = 0; i < n; i++) {
		*now += TREND_INTERVAL_S * S;
		reading(t, guided_position(g), *now);
		guided_update(g, t, *now, 1, run);
		if(g->step != step || (g->state != state && g->state != GUIDED_MEASURING))
			return i + 1;
		state = g->state;
	}
	return i;
}

int main(void)
{
	const int *p;

	// The presets
	assert(guided_preset_positions(GUIDED_PRESET_2, &p) == 2 && p[0] == POS_DU &&
		p[1] == POS_CD);
	assert(guided_preset_positions(GUIDED_PRESET_3, &p) == 3 && p[2] == POS_CL);
	assert(guided_preset_positions(GUIDED_PRESET_5, &p) == 5 && p[0] == POS_DU &&
		p[1] == POS_DD && p[2] == POS_CU && p[3] == POS_CD && p[4] == POS_CL);
	assert(guided_preset_positions(GUIDED_PRESET_6, &p) == 6 && p[5] == POS_CR);
	assert(guided_preset_positions(GUIDED_PRESETS, &p) == 0 && !p);
	for(int i = 0; i < GUIDED_PRESETS; i++)
		assert(*guided_preset_name(i));

	// The run in progress takes the measurement only if it is empty
	assert(guided_run_is_empty(0, 0, NULL));
	assert(guided_run_is_empty(0, 0, ""));
	assert(guided_run_is_empty(0, 0, " \n\t "));
	assert(!guided_run_is_empty(1, 0, NULL));
	assert(!guided_run_is_empty(0, 1, NULL));
	assert(!guided_run_is_empty(0, 0, "Cleaned"));

	// The times are kept within their ranges
	struct guided g;
	guided_init(&g, GUIDED_PRESETS + 3, 1, -5);
	assert(g.preset == GUIDED_PRESET_5 && g.minutes == GUIDED_MIN_MINUTES && g.settling_s == 0);
	guided_init(&g, GUIDED_PRESET_2, 999, TREND_MAX_SETTLING_S + 1);
	assert(g.minutes == GUIDED_MAX_MINUTES && g.settling_s == TREND_MAX_SETTLING_S);
	assert(g.state == GUIDED_CONFIG && !guided_active(&g) && !guided_hold(&g));
	gchar *note = guided_note(&g);
	assert(strstr(note, guided_preset_name(GUIDED_PRESET_2)));
	g_free(note);

	/* Two positions of 2 minutes with 30 s of settling */
	struct trend *t = trend_new();
	assert(t);
	gint64 now = 1000 * S;
	guided_init(&g, GUIDED_PRESET_2, 2, 30);
	guided_begin(&g, 3, t);
	assert(g.state == GUIDED_PLACE && guided_active(&g) && guided_hold(&g));
	assert(guided_position(&g) == POS_DU && guided_steps(&g) == 2);
	// On hold nothing happens until the user starts the position
	now += 60 * S;
	assert(!guided_update(&g, t, now, 1, 3) && g.state == GUIDED_PLACE);

	// Settling: its readings are recorded but not counted
	t->settling_until_us = now + 30 * S;
	guided_start_position(&g, t, now);
	assert(g.state == GUIDED_SETTLING && !guided_hold(&g));
	int given = measure(&g, t, &now, 14, 3); // 28 s, all within the settling
	assert(given == 14 && g.state == GUIDED_SETTLING);
	assert(t->count == 14 && guided_measured_s(&g, t) == 0);
	measure(&g, t, &now, 1, 3); // at 30 s: the settling is over
	assert(g.state == GUIDED_MEASURING);

	// Measuring: the reading that completes 2 minutes ends the position at once
	int readings = (int)(guided_target_s(&g) / TREND_INTERVAL_S);
	assert(readings == 60);
	measure(&g, t, &now, 1000, 3);
	assert(t->pos_rate[POS_DU].n == readings);
	assert(g.state == GUIDED_PLACE && g.step == 1 && guided_position(&g) == POS_CD);
	assert(guided_hold(&g));

	// The run on hold gets no readings (refresh() does not give them): nothing changes
	now += 60 * S;
	assert(!guided_update(&g, t, now, 1, 3) && g.state == GUIDED_PLACE);

	// CD started; without a signal no readings come: it waits, and the time does not advance
	t->settling_until_us = now + 30 * S;
	guided_start_position(&g, t, now);
	assert(g.state == GUIDED_SETTLING);
	assert(!guided_waiting_signal(&g, now + GUIDED_NO_SIGNAL_S * S));
	assert(guided_waiting_signal(&g, now + (GUIDED_NO_SIGNAL_S + 1) * S));
	now += 40 * S; // the settling time passes without a signal
	assert(guided_update(&g, t, now, 1, 3) && g.state == GUIDED_MEASURING);
	assert(guided_measured_s(&g, t) == 0);
	now += 20 * S;
	assert(!guided_update(&g, t, now, 1, 3) && guided_measured_s(&g, t) == 0);
	assert(guided_waiting_signal(&g, now));

	// The last position: the measurement is done, on hold, and the evaluation counts both
	measure(&g, t, &now, 1000, 3);
	assert(g.state == GUIDED_DONE && guided_active(&g) && guided_hold(&g));
	assert(t->pos_rate[POS_CD].n == readings);
	struct positional_eval e;
	assert(positional_evaluate(t, &e));
	assert(e.multi && e.used == 2);
	assert(e.pos[POS_DU].seconds >= POSITIONAL_MIN_S &&
		e.pos[POS_CD].seconds >= POSITIONAL_MIN_S);
	assert(!guided_update(&g, t, now + 100 * S, 1, 3) && g.state == GUIDED_DONE);

	// Stopped by the user: what was measured stays
	int count = t->count;
	guided_init(&g, GUIDED_PRESET_5, 2, 0);
	guided_begin(&g, 3, t);
	guided_stop(&g, GUIDED_CANCEL_USER);
	assert(g.state == GUIDED_CANCELLED && g.cancel == GUIDED_CANCEL_USER && !guided_active(&g));
	assert(t->count == count);
	assert(!guided_update(&g, t, now, 1, 3));

	// The Trend starting over (a setting changed, Reset) stops the measurement
	trend_reset(t);
	guided_init(&g, GUIDED_PRESET_5, 2, 0);
	guided_begin(&g, 3, t);
	guided_start_position(&g, t, now);
	measure(&g, t, &now, 5, 3);
	assert(g.state == GUIDED_MEASURING);
	trend_reset(t);
	assert(guided_update(&g, t, now, 1, 3));
	assert(g.state == GUIDED_CANCELLED && g.cancel == GUIDED_CANCEL_RESET);
	// ... also when new readings came in after it started over
	trend_reset(t);
	guided_init(&g, GUIDED_PRESET_5, 2, 0);
	guided_begin(&g, 3, t);
	guided_start_position(&g, t, now);
	measure(&g, t, &now, 5, 3);
	trend_reset(t);
	for(int i = 0; i < 8; i++) {
		now += TREND_INTERVAL_S * S;
		reading(t, POS_DU, now);
	}
	assert(guided_update(&g, t, now, 1, 3) && g.cancel == GUIDED_CANCEL_RESET);

	// A pause keeps what was measured and stops the time; going on settles again
	trend_reset(t);
	guided_init(&g, GUIDED_PRESET_2, 2, 30);
	guided_begin(&g, 3, t);
	assert(!guided_pause(&g)); // on hold there is nothing to pause
	t->settling_until_us = now;
	guided_start_position(&g, t, now);
	assert(guided_update(&g, t, now, 1, 3) && g.state == GUIDED_MEASURING);
	measure(&g, t, &now, 10, 3);
	assert(guided_measured_s(&g, t) == 10 * TREND_INTERVAL_S);
	assert(guided_pause(&g) && g.state == GUIDED_PAUSED);
	assert(guided_active(&g) && guided_hold(&g) && !guided_pause(&g));
	now += 300 * S;
	assert(!guided_update(&g, t, now, 1, 3) && g.state == GUIDED_PAUSED);
	assert(!guided_waiting_signal(&g, now));
	assert(guided_measured_s(&g, t) == 10 * TREND_INTERVAL_S);
	t->settling_until_us = now + 30 * S;
	assert(guided_resume(&g, t, now) && g.state == GUIDED_SETTLING && !guided_resume(&g, t, now));
	measure(&g, t, &now, 14, 3);
	assert(g.state == GUIDED_SETTLING && guided_measured_s(&g, t) == 10 * TREND_INTERVAL_S);
	measure(&g, t, &now, 1, 3);
	assert(g.state == GUIDED_MEASURING);
	measure(&g, t, &now, 1000, 3);
	assert(g.state == GUIDED_PLACE && g.step == 1 && t->pos_rate[POS_DU].n == readings);
	// Paused, the run ending still stops it
	t->settling_until_us = now;
	guided_start_position(&g, t, now);
	guided_pause(&g);
	assert(guided_update(&g, t, now, 0, 3) && g.cancel == GUIDED_CANCEL_RUN);
	// Without settling, going on measures at once
	guided_init(&g, GUIDED_PRESET_2, 2, 0);
	guided_begin(&g, 3, t);
	guided_start_position(&g, t, now);
	assert(guided_pause(&g) && guided_resume(&g, t, now) && g.state == GUIDED_MEASURING);

	// The run ending (Stop, another session) stops it too
	guided_init(&g, GUIDED_PRESET_5, 2, 0);
	guided_begin(&g, 3, t);
	assert(guided_update(&g, t, now, 0, 3) && g.cancel == GUIDED_CANCEL_RUN);
	guided_init(&g, GUIDED_PRESET_5, 2, 0);
	guided_begin(&g, 3, t);
	assert(guided_update(&g, t, now, 1, 4) && g.cancel == GUIDED_CANCEL_RUN);

	trend_free(t);
	return 0;
}
