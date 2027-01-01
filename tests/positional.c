/* TG-43: the positional evaluation of a Trend against the COSC criteria (positional.c) */
#include <assert.h>

#include "../src/tg.h"

#define NEAR(a, b) (fabs((a) - (b)) < 1e-9)

/* Statistics of n readings with this mean and standard deviation */
static void set_stats(struct trend_stats *s, int n, double mean, double sd)
{
	s->n = n;
	s->sum = n * mean;
	s->sumsq = n * (sd * sd + mean * mean);
	s->min = mean - sd;
	s->max = mean + sd;
}

/* minutes in a position with this mean rate, amplitude and beat error */
static void position(
	struct trend *t, int p, double minutes, double rate, double sd, double amp, double be)
{
	int n = (int)(minutes * 60 / TREND_INTERVAL_S);
	set_stats(&t->pos_rate[p], n, rate, sd);
	if(amp > 0) set_stats(&t->pos_amp[p], n, amp, 1);
	set_stats(&t->pos_be[p], n, be, 0.01);
	// The overall statistics: a weighted sum is enough for these tests
	t->rate.n += n;
	t->rate.sum += n * rate;
	t->rate.sumsq += n * (sd * sd + rate * rate);
}

int main(void)
{
	struct positional_eval e;
	struct trend *t = trend_new();
	assert(t);

	// No Trend, no readings
	assert(!positional_evaluate(NULL, &e));
	assert(!positional_evaluate(t, &e));

	// No position set: the average daily rate of all the readings, nothing else
	position(t, POS_NONE, 10, 7.3, 1, 280, 0.2);
	assert(positional_evaluate(t, &e));
	assert(!e.multi && e.source == -1 && e.used == 0);
	assert(NEAR(e.seconds, 600));
	assert(e.criteria[POSITIONAL_MEAN_RATE].available);
	assert(NEAR(e.criteria[POSITIONAL_MEAN_RATE].value, 7.3));
	assert(!e.criteria[POSITIONAL_MEAN_RATE].pass); // above +6
	assert(!e.criteria[POSITIONAL_H_V].available && !e.criteria[POSITIONAL_LARGEST].available);

	// One position: its average daily rate; a position measured too briefly is not counted
	trend_reset(t);
	position(t, POS_DU, 5, 3.0, 1, 300, 0.1);
	position(t, POS_CU, 1, -9.0, 1, 270, 0.1); // 1 min, under 2
	assert(positional_evaluate(t, &e));
	assert(!e.multi && e.source == POS_DU && e.used == 1);
	assert(e.pos[POS_CU].short_time && !e.pos[POS_CU].used);
	assert(NEAR(e.criteria[POSITIONAL_MEAN_RATE].value, 3.0) &&
		e.criteria[POSITIONAL_MEAN_RATE].pass);
	assert(!e.criteria[POSITIONAL_LARGEST].available);

	/* Five positions: DU +3, DD +5, CU -2, CD -1, CL +1 (not set readings not counted)
	 * mean (3+5-2-1+1)/5 = 1.2; largest 5-(-2) = 7; H-V (3+5)/2 - (-2-1+1)/3 = 4.6667 */
	trend_reset(t);
	position(t, POS_DU, 5, 3, 1, 300, 0.10);
	position(t, POS_DD, 5, 5, 1, 304, 0.12);
	position(t, POS_CU, 5, -2, 1, 270, 0.20);
	position(t, POS_CD, 5, -1, 6, 272, 0.30); // unsteady
	position(t, POS_CL, 5, 1, 1, 268, 0.25);
	position(t, POS_NONE, 5, 40, 1, 250, 0.9);
	assert(positional_evaluate(t, &e));
	assert(e.multi && e.used == 5 && e.horizontal == 2 && e.vertical == 3);
	assert(!e.pos[POS_NONE].used);
	assert(e.pos[POS_CD].unsteady && !e.pos[POS_CU].unsteady);
	assert(NEAR(e.criteria[POSITIONAL_MEAN_RATE].value, 1.2) &&
		e.criteria[POSITIONAL_MEAN_RATE].pass);
	assert(NEAR(e.criteria[POSITIONAL_LARGEST].value, 7) &&
		e.criteria[POSITIONAL_LARGEST].pass);
	assert(NEAR(e.criteria[POSITIONAL_H_V].value, 4 + 2.0 / 3) &&
		e.criteria[POSITIONAL_H_V].pass);
	assert(e.amp_drop_available && NEAR(e.amp_drop, 302 - 270));
	// Tic and toc only where the Trend has them
	assert(e.pos[POS_DU].tic_amp == 0 && e.pos[POS_DU].toc_amp == 0);
	set_stats(&t->pos_tic_amp[POS_DU], 150, 305, 1);
	set_stats(&t->pos_toc_amp[POS_DU], 150, 295, 1);
	assert(positional_evaluate(t, &e));
	assert(NEAR(e.pos[POS_DU].tic_amp, 305) && NEAR(e.pos[POS_DU].toc_amp, 295));
	assert(e.be_max_available && NEAR(e.be_max, 0.30));

	// Outside the limits: CL at +12 gives a largest difference of 14 and H-V of 0.33
	set_stats(&t->pos_rate[POS_CL], 150, 12, 1);
	assert(positional_evaluate(t, &e));
	assert(!e.criteria[POSITIONAL_LARGEST].pass);
	assert(NEAR(e.criteria[POSITIONAL_MEAN_RATE].value, 3.4) &&
		e.criteria[POSITIONAL_MEAN_RATE].pass);

	// Limits are compared as shown, with one decimal: +6.04 is +6.0, within
	trend_reset(t);
	position(t, POS_DU, 5, 6.04, 1, 0, 0.1);
	assert(positional_evaluate(t, &e) && e.criteria[POSITIONAL_MEAN_RATE].pass);
	assert(e.pos[POS_DU].amp == 0);

	// Horizontal positions only: no H-V, and no amplitude drop
	trend_reset(t);
	position(t, POS_DU, 5, 2, 1, 300, 0.1);
	position(t, POS_DD, 5, -1, 1, 300, 0.1);
	assert(positional_evaluate(t, &e));
	assert(e.multi && !e.criteria[POSITIONAL_H_V].available && !e.amp_drop_available);
	assert(NEAR(e.criteria[POSITIONAL_LARGEST].value, 3));
	trend_free(t);

	/* A Trend measured with the wrong lift angle (trend_rescale_lift_angle): the
	 * amplitudes scaled exactly, the rates and beat errors unchanged, an amplitude
	 * out of the accepted range unavailable */
	algorithm_parameters[ALG_AMP_MIN] = 135;
	float tm[4] = {0, 2, 4, 6}, rate[4] = {3, 3, -2, -2}, amp[4] = {300, 300, 140, 280};
	float be[4] = {0.1f, 0.1f, 0.2f, 0.2f}, tic[4] = {302, 298, 141, 282},
	      toc[4] = {298, 302, 139, 278};
	int pos[4] = {POS_DU, POS_DU, POS_CU, POS_CU}, settling[4] = {0, 0, 0, 0};
	t = trend_new();
	t->bph = 28800;
	t->la = 52;
	t->cal = 0;
	t->nominal_sr = 44100;
	const struct trend_readings readings = {4, tm, rate, amp, be, pos, settling};
	assert(!trend_set_samples(t, &readings, 8));
	assert(!trend_set_tic_toc(t, tic, toc, 4));
	assert(trend_rescale_lift_angle(t, 0)); // not a lift angle
	assert(!trend_rescale_lift_angle(t, 49));
	assert(t->la == 49);
#define NEARF(a, b) (fabs((a) - (b)) < 1e-3) // the readings are floats
	assert(NEARF(t->samples[0].amp, 300.0 * 49 / 52) &&
		NEARF(t->samples[0].tic_amp, 302.0 * 49 / 52));
	assert(t->samples[2].amp == 0 && t->samples[2].tic_amp == 0); // 140 * 49/52 < 135
	assert(NEARF(trend_stats_mean(&t->pos_amp[POS_DU]), 300.0 * 49 / 52));
	assert(t->pos_amp[POS_CU].n == 1 &&
		NEARF(trend_stats_mean(&t->pos_amp[POS_CU]), 280.0 * 49 / 52));
	assert(t->pos_tic_amp[POS_DU].n == 2 && t->tic_amp.n == 3);
	assert(t->rate.n == 4 && NEARF(trend_stats_mean(&t->pos_rate[POS_CU]), -2));
	assert(NEARF(trend_stats_mean(&t->be), 0.15));
	trend_free(t);
	return 0;
}
