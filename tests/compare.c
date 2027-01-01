/* Comparing two runs (compare.c): by position and over the whole run, what got better
 * or worse, and the text of each value */
#include <assert.h>

#include "../src/tg.h"

#define PER 90 // readings per position: 3 minutes, enough to count

struct part {
	int position;
	float rate, amp, be;
};

/* A Trend with PER readings in each part, one after the other */
static struct trend *make(const struct part *parts, int n)
{
	int count = n * PER;
	float *tm = g_new(float, count), *rate = g_new(float, count), *amp = g_new(float, count),
	      *be = g_new(float, count);
	int *position = g_new(int, count), *settling = g_new0(int, count);
	for(int i = 0; i < count; i++) {
		const struct part *p = &parts[i / PER];
		tm[i] = TREND_INTERVAL_S * i;
		rate[i] = p->rate;
		amp[i] = p->amp;
		be[i] = p->be;
		position[i] = p->position;
	}
	struct trend *t = trend_new();
	assert(t);
	t->bph = 28800;
	t->la = 52;
	t->nominal_sr = 48000;
	const struct trend_readings readings = {count, tm, rate, amp, be, position, settling};
	assert(!trend_set_samples(t, &readings, TREND_INTERVAL_S * count));
	g_free(tm);
	g_free(rate);
	g_free(amp);
	g_free(be);
	g_free(position);
	g_free(settling);
	return t;
}

int main(void)
{
	const struct part before_parts[] = {{POS_DU, 12, 250, 0.9f}, {POS_CU, -4, 230, 1.1f}};
	const struct part after_parts[] = {
		{POS_DU, 3, 290, 0.2f}, {POS_CU, 1, 270, 0.3f}, {POS_CD, 2, 268, 0.3f}};
	struct trend *before = make(before_parts, 2), *after = make(after_parts, 3);
	struct run_comparison c;
	assert(compare_runs(before, after, &c));

	// By position, in their order; CD only after
	assert(c.position_count == 3 && c.named_positions == 3);
	assert(c.positions[0].position == POS_DU && c.positions[1].position == POS_CU &&
		c.positions[2].position == POS_CD);
	const struct compare_row *du = &c.positions[0], *cd = &c.positions[2];
	assert(du->rate.before_ok && du->rate.after_ok && fabs(du->rate.before - 12) < 1e-4 &&
		fabs(du->rate.after - 3) < 1e-4);
	assert(du->before_s > 0 && du->after_s > 0);
	assert(!cd->rate.before_ok && cd->rate.after_ok && cd->before_s == 0);
	assert(compare_direction(COMPARE_RATE, &du->rate) == 1); // closer to 0
	assert(compare_direction(COMPARE_AMP, &du->amp) == 1);	 // higher
	assert(compare_direction(COMPARE_BE, &du->be) == 1);	 // smaller
	assert(compare_direction(COMPARE_RATE, &cd->rate) == 0); // one side only

	// The whole run, and the indicators of the positions
	assert(c.whole.rate.before_ok && fabs(c.whole.rate.before - 4) < 1e-3);
	assert(fabs(c.whole.rate.after - 2) < 1e-3 && fabs(c.whole.amp.before - 240) < 1e-3);
	assert(c.largest_difference.before_ok && c.largest_difference.after_ok);
	assert(fabs(c.largest_difference.before - 16) < 1e-3 &&
		fabs(c.largest_difference.after - 2) < 1e-3);
	assert(compare_direction(COMPARE_SPREAD, &c.largest_difference) == 1);
	assert(c.mean_of_positions.before_ok && c.mean_of_positions.after_ok);

	// Worse, and about the same
	struct compare_value v = {1, 1, 2, -5};
	assert(compare_direction(COMPARE_RATE, &v) == -1);
	v = (struct compare_value){1, 1, 2, -2.3};
	assert(compare_direction(COMPARE_RATE, &v) == 0);
	v = (struct compare_value){1, 1, 280, 270};
	assert(compare_direction(COMPARE_AMP, &v) == -1);
	v = (struct compare_value){1, 1, 0.2, 0.24};
	assert(compare_direction(COMPARE_BE, &v) == 0);
	assert(compare_direction(COMPARE_QUANTITIES, &v) == 0);

	// The cells: the change with a true minus, ± when it rounds to nothing, a dash for a
	// missing side and then for the change
	char a[24], b[24], d[24];
	compare_cells(COMPARE_RATE, &du->rate, a, b, d, sizeof(a));
	assert(!strcmp(a, "+12.0") && !strcmp(b, "+3.0") && !strcmp(d, "\xE2\x88\x92"
								       "9.0"));
	compare_cells(COMPARE_AMP, &du->amp, a, b, d, sizeof(a));
	assert(!strcmp(a, "250") && !strcmp(b, "290") && !strcmp(d, "+40"));
	v = (struct compare_value){1, 1, 0.31, 0.312};
	compare_cells(COMPARE_BE, &v, a, b, d, sizeof(a));
	assert(!strcmp(a, "0.31") && !strcmp(b, "0.31") && !strcmp(d, "\xC2\xB1"
								      "0.00"));
	compare_cells(COMPARE_RATE, &cd->rate, a, b, d, sizeof(a));
	assert(!strcmp(a, "\xE2\x80\x94") && !strcmp(b, "+2.0") && !strcmp(d, "\xE2\x80\x94"));

	// How much closer to 0: from +10 to -3 s/d the change is -13, but 7 closer
	char t[24];
	v = (struct compare_value){1, 1, 10, -3};
	compare_cells(COMPARE_RATE, &v, a, b, d, sizeof(a));
	compare_toward_zero(&v, t, sizeof(t));
	assert(!strcmp(d, "\xE2\x88\x92"
			  "13.0") &&
		!strcmp(t, "+7.0"));
	assert(compare_direction(COMPARE_RATE, &v) == 1);
	v = (struct compare_value){1, 1, -2, 5}; // away from 0
	compare_toward_zero(&v, t, sizeof(t));
	assert(!strcmp(t, "\xE2\x88\x92"
			  "3.0") &&
		compare_direction(COMPARE_RATE, &v) == -1);
	v = (struct compare_value){1, 1, 2, -2}; // as far on the other side
	compare_toward_zero(&v, t, sizeof(t));
	assert(!strcmp(t, "\xC2\xB1"
			  "0.0") &&
		compare_direction(COMPARE_RATE, &v) == 0);
	compare_toward_zero(&cd->rate, t, sizeof(t));
	assert(!strcmp(t, "\xE2\x80\x94"));

	// Without positions: no table by position, only the whole run
	const struct part plain[] = {{POS_NONE, 5, 280, 0.4f}};
	struct trend *p = make(plain, 1);
	assert(compare_runs(p, after, &c) && c.named_positions == 3);
	assert(compare_runs(p, p, &c) && c.named_positions == 0 && c.position_count == 1);
	assert(!c.largest_difference.before_ok && !c.mean_of_positions.before_ok);
	// Nothing to compare
	struct trend *empty = trend_new();
	assert(!compare_runs(empty, NULL, &c));
	trend_free(empty);
	trend_free(p);
	trend_free(before);
	trend_free(after);
	return 0;
}
