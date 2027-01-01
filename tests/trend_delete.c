/* TG-45: cutting a range out of the Trend. Good readings, a bad range and good readings
 * again; a silence (no readings); the first, the last and all the readings; the
 * statistics computed again; the readings after the cut moved back so that the two
 * parts meet; a live Trend that goes on recording after the join; the .tgj round trip
 * and the CSV export. Also the marks of events: in order, moved and deleted with the
 * cut, the statistics since the last one, and kept in the .tgj. And two Trends joined,
 * one after the other (combining two runs).
 *
 * Built like tests/serializer_metadata.c: it includes computer.c and is linked with
 * the rest of the analysis. */
#include <assert.h>

#include "../src/core/computer.c"

#define CHECK(X)                                                        \
	do {                                                            \
		if(!(X)) {                                              \
			fprintf(stderr, "line %d: %s\n", __LINE__, #X); \
			abort();                                        \
		}                                                       \
	} while(0)

#define N 40

/* 40 readings, recording 100 s: t = 0, 2, ..., 58, then a silence and t = 80, 82, ...,
 * 98. A bad range from 20 to 38 s (rate 300 s/d, amplitude 120 degrees); the rest rate
 * 5 s/d and amplitude 250. DU before 40 s, CD after; reading 0 is settling. */
static struct trend *make_trend(void)
{
	static float tm[N], rate[N], amp[N], be[N];
	static int position[N], settling[N];
	for(int i = 0; i < N; i++) {
		tm[i] = i < 30 ? 2 * i : 2 * i + 20;
		int bad = tm[i] >= 20 && tm[i] <= 38;
		rate[i] = bad ? 300 : 5;
		amp[i] = bad ? 120 : 250;
		be[i] = bad ? 3 : 0.4f;
		position[i] = tm[i] < 40 ? POS_DU : POS_CD;
		settling[i] = i == 0;
	}
	struct trend *t = trend_new();
	CHECK(t);
	t->bph = 21600;
	t->la = 52;
	t->cal = 0;
	t->nominal_sr = 48000;
	const struct trend_readings readings = {N, tm, rate, amp, be, position, settling};
	CHECK(trend_set_samples(t, &readings, 100) == 0);
	return t;
}

static int find(const struct trend *t, double tm)
{
	for(int i = 0; i < t->count; i++)
		if(fabs(t->samples[i].t - tm) < 1e-3) return i;
	return -1;
}

/* No two readings closer than an interval, and in order */
static void check_spacing(const struct trend *t)
{
	for(int i = 1; i < t->count; i++)
		CHECK(t->samples[i].t - t->samples[i - 1].t >= TREND_INTERVAL_S - 1e-3);
}

static void test_middle(void)
{
	struct trend *t = make_trend();
	CHECK(t->count == 40 && t->rate.n == 39);
	CHECK(fabs(trend_stats_mean(&t->rate) - 5) > 1); // the bad range pulls it up
	CHECK(trend_range_count(t, 20, 38) == 10 && trend_range_count(t, 38, 20) == 10);

	/* Dragged from right to left: the same range. The readings either side (18 and 40)
	 * meet: 40 becomes 20, one interval after 18, and everything after moves back 20 s */
	CHECK(trend_delete_range(t, 38.5, 19.5) == 10);
	CHECK(t->count == 30);
	CHECK(find(t, 18) == 9 && find(t, 20) == 10 && find(t, 38) == 19);
	CHECK(t->samples[10].rate == 5 && t->samples[10].position == POS_CD); // was at 40
	CHECK(find(t, 60) == 20 && find(t, 78) == 29);			      // the last ten, after their silence
	check_spacing(t);
	CHECK(fabs(trend_elapsed(t) - 80) < 1e-6); // the recording is 20 s shorter
	// The statistics are those of the good readings, without the settling one
	CHECK(t->rate.n == 29 && fabs(trend_stats_mean(&t->rate) - 5) < 1e-6);
	CHECK(t->amp.n == 29 && fabs(trend_stats_mean(&t->amp) - 250) < 1e-6);
	CHECK(fabs(t->rate.max - 5) < 1e-6 && fabs(t->be.max - 0.4) < 1e-6);
	CHECK(t->pos_rate[POS_DU].n == 9 && t->pos_rate[POS_CD].n == 20);
	trend_free(t);
}

/* A silence: no readings; the time goes and the readings after it come earlier */
static void test_silence(void)
{
	struct trend *t = make_trend();
	CHECK(trend_range_count(t, 60, 78) == 0 && trend_range_deletable(t, 60, 78));
	CHECK(trend_delete_range(t, 60, 78) == 0);
	CHECK(t->count == 40 && t->rate.n == 39);			    // no reading goes
	CHECK(find(t, 58) == 29 && find(t, 62) == 30 && find(t, 80) == 39); // 80 became 62
	CHECK(fabs(trend_elapsed(t) - 82) < 1e-6);
	check_spacing(t);
	trend_free(t);
}

/* A click, or a range shorter than an interval without readings: nothing */
static void test_nothing(void)
{
	struct trend *t = make_trend();
	CHECK(!trend_range_deletable(t, 61, 61.5) && trend_delete_range(t, 61, 61.5) == -1);
	CHECK(!trend_range_deletable(t, 3, 3) && trend_delete_range(t, 3, 3) == -1);
	CHECK(!trend_range_deletable(t, NAN, 3) && trend_delete_range(t, NAN, 3) == -1);
	CHECK(!trend_range_deletable(t, 200, 300)); // after the end of the recording
	CHECK(t->count == 40 && trend_elapsed(t) == 100);
	CHECK(find(t, 80) == 30); // nothing moved
	// One reading is enough, even in a short range
	CHECK(trend_range_deletable(t, 4, 4) && trend_delete_range(t, 4, 4) == 1);
	CHECK(find(t, 2) == 1 && find(t, 4) == 2 && t->samples[2].rate == 5); // 6 became 4
	CHECK(trend_delete_range(NULL, 0, 10) == -1 && !trend_range_deletable(NULL, 0, 10));
	trend_free(t);
}

static void test_first_last_all(void)
{
	struct trend *t = make_trend();
	/* The first ones, settling included: the first left starts the recording */
	CHECK(trend_delete_range(t, -5, 10) == 6);
	CHECK(t->samples[0].t == 0 && t->rate.n == 34 && fabs(trend_elapsed(t) - 88) < 1e-6);
	check_spacing(t);
	/* The last ones, to the end: the recording ends where the cut started */
	double from = t->samples[t->count - 10].t; // the first of the last ten
	CHECK(trend_delete_range(t, from, 1000) == 10);
	CHECK(t->samples[t->count - 1].t == 46 && t->rate.n == 24);
	CHECK(fabs(trend_elapsed(t) - from) < 1e-6);
	/* All: no statistics are left */
	CHECK(trend_delete_range(t, 0, 1000) == 24);
	CHECK(t->count == 0);
	CHECK(!t->rate.n && !t->amp.n && !t->be.n && !t->tic_amp.n && !t->toc_amp.n);
	for(int p = 0; p < POS_COUNT; p++)
		CHECK(!t->pos_rate[p].n && !t->pos_amp[p].n && !t->pos_be[p].n);
	trend_free(t);
}

/* A reading of the live analysis at time us of the audio clock */
static void live_reading(struct trend *t, struct snapshot *s, gint64 us)
{
	s->reading_us = us;
	trend_update(t, s, POS_DU);
}

static void test_live(void)
{
	struct processing_buffers pb = {0};
	struct snapshot s = {.pb = &pb, .guessed_bph = 21600, .bph = 21600, .la = 52, .nominal_sr = 48000, .rate = 5, .amp = 250, .be = 0.4};
	struct trend *t = trend_new();
	CHECK(t);
	/* A live Trend measures its length with the audio clock: the recording started
	 * 30 s ago and has a reading every 2 s for the first 18 s */
	gint64 start = audio_clock_us() - 30 * 1000000;
	for(int i = 0; i < 10; i++)
		live_reading(t, &s, start + i * 2000000);
	CHECK(t->count == 10 && t->samples[9].t == 18);

	/* A middle range cut out: the readings that come next follow the moved ones */
	CHECK(trend_delete_range(t, 6, 10) == 3); // 6, 8 and 10; 12 moves to 6
	CHECK(t->count == 7 && find(t, 6) == 3 && find(t, 12) == 6);
	live_reading(t, &s, start + 20 * 1000000);
	CHECK(t->count == 8 && fabs(t->samples[7].t - 14) < 1e-3);
	check_spacing(t);

	/* Cut from 10 s to the end, now: the recording is 10 s long, and the next reading
	 * comes right after the join */
	CHECK(trend_delete_range(t, 10, 1e9) == 3);
	CHECK(t->samples[t->count - 1].t == 8 && fabs(trend_elapsed(t) - 10) < 0.5);
	live_reading(t, &s, audio_clock_us() + 2 * 1000000);
	CHECK(t->count == 6 && fabs(t->samples[5].t - 12) < 0.5 && t->rate.n == 6);

	/* All cut: the recording goes on with the same settings, it does not start over */
	CHECK(trend_delete_range(t, 0, 1e9) == 6 && t->count == 0);
	gint64 next = audio_clock_us() + 4 * 1000000;
	live_reading(t, &s, next);
	CHECK(t->count == 1 && fabs(t->samples[0].t - 2) < 0.5 && t->bph == 21600);
	/* A reading that is not newer is still left out */
	live_reading(t, &s, next);
	CHECK(t->count == 1);
	/* Another setting starts over, as before */
	s.la = 50;
	live_reading(t, &s, next + 2 * 1000000);
	CHECK(t->count == 1 && t->samples[0].t == 0 && t->start_us == next + 2 * 1000000);
	trend_free(t);
}

static struct snapshot *make_snapshot(void)
{
	struct snapshot *s = calloc(1, sizeof(*s));
	CHECK(s);
	s->pb = calloc(1, sizeof(*s->pb));
	s->pb->waveform = calloc(100, sizeof(float));
	s->pb->sample_count = 100;
	s->pb->period = 50;
	s->pb->waveform_max = 1;
	s->pb->sample_rate = 48000;
	s->timestamp = 1;
	s->nominal_sr = 48000;
	s->bph = 21600;
	s->la = 52;
	s->guessed_bph = 21600;
	s->sample_rate = 48000;
	s->trace_zoom = 1;
	s->audio_status = AUDIO_STATUS_UNAVAILABLE;
	s->saved_state = 1;
	s->run = 1;
	return s;
}

/* Write the Trend in a .tgj and read it back */
static struct trend *round_trip(const struct trend *t)
{
	struct snapshot *s = make_snapshot();
	char *name = "run";
	struct trend *trends[1] = {(struct trend *)t};
	FILE *f = tmpfile();
	CHECK(f && write_file(f, &s, &name, trends, 1, NULL) == 0);
	rewind(f);
	struct snapshot **ls;
	char **names;
	struct trend **lt;
	uint64_t count;
	CHECK(read_file(f, &ls, &names, &lt, &count, NULL) == 0 && count == 1 && lt[0]);
	struct trend *back = lt[0];
	snapshot_destroy(ls[0]);
	free(names[0]);
	free(ls);
	free(names);
	free(lt);
	fclose(f);
	snapshot_destroy(s);
	return back;
}

static void test_file(void)
{
	struct trend *t = make_trend();
	CHECK(trend_delete_range(t, 20, 38) == 10);
	struct trend *back = round_trip(t);
	CHECK(back->count == 30 && back->rate.n == 29);
	for(int i = 0; i < t->count; i++)
		CHECK(back->samples[i].t == t->samples[i].t);
	CHECK(fabs(trend_stats_mean(&back->rate) - 5) < 1e-6);
	CHECK(fabs(trend_elapsed(back) - 80) < 1e-3);
	/* Cut again after opening: the same as cutting before */
	CHECK(trend_delete_range(back, 40, 58) == 0); // the silence, now from 40 to 58
	CHECK(find(back, 38) == 19 && find(back, 42) == 20);
	trend_free(back);
	trend_free(t);
}

/* The CSV export has no row of the cut range, and the times after it moved back */
static void test_csv(void)
{
	struct trend *t = make_trend();
	CHECK(trend_delete_range(t, 20, 38) == 10);
	FILE *f = tmpfile();
	CHECK(f && write_trend_csv(f, t, ',', '.') == 0);
	long size = ftell(f);
	rewind(f);
	char *text = calloc(size + 1, 1);
	CHECK(text && fread(text, 1, size, f) == (size_t)size);
	int rows = 0;
	for(char *p = text; (p = strstr(p, "\r\n")); p += 2)
		rows++;
	CHECK(rows == 31); // the header and the 30 readings left
	CHECK(strstr(text, "\r\n18.000,") && strstr(text, "\r\n20.000,"));
	CHECK(!strstr(text, ",300.000,") && !strstr(text, "\r\n98.000,"));
	free(text);
	fclose(f);
	trend_free(t);
}

/* Marks of events (winding, adjustment, notes) */
static void test_marks(void)
{
	struct trend *t = make_trend();
	CHECK(trend_add_mark(t, 50, TREND_MARK_WIND, NULL) == 0);
	CHECK(trend_add_mark(t, 30, TREND_MARK_ADJUST, "regulator +2") == 0);
	CHECK(trend_add_mark(t, 90, TREND_MARK_NOTE, "case opened") == 0);
	// In order of time, whatever the order they were given
	CHECK(t->mark_count == 3 && t->marks[0].t == 30 && t->marks[1].t == 50);
	CHECK(trend_last_mark(t)->kind == TREND_MARK_NOTE);
	CHECK(!strcmp(trend_mark_label(&t->marks[0]), "regulator +2"));
	CHECK(!strcmp(trend_mark_label(&t->marks[1]), trend_mark_kind_name(TREND_MARK_WIND)));
	CHECK(trend_range_mark_count(t, 100, 0) == 3 && trend_range_mark_count(t, 40, 60) == 1);
	// What is refused
	CHECK(trend_add_mark(t, -1, TREND_MARK_NOTE, NULL) != 0);
	CHECK(trend_add_mark(t, NAN, TREND_MARK_NOTE, NULL) != 0);
	CHECK(trend_add_mark(t, 1, TREND_MARK_KINDS, NULL) != 0);
	CHECK(trend_add_mark(t, 1, TREND_MARK_NOTE, "\xff") != 0);
	CHECK(t->mark_count == 3);
	// A long text is cut without splitting a character (two bytes each)
	char text[200] = "";
	for(int i = 0; i < 50; i++)
		strcat(text, "\xC3\xB1");
	struct trend *u = trend_new();
	CHECK(u && trend_add_mark(u, 0, TREND_MARK_NOTE, text) == 0);
	CHECK(strlen(u->marks[0].text) == 62 && g_utf8_validate(u->marks[0].text, -1, NULL));
	trend_free(u);

	// Since the last mark: the settled readings from 90 s on, 5 s/d and 250 degrees
	struct trend_stats rate, amp, be;
	trend_stats_since(t, 90, &rate, &amp, &be);
	CHECK(rate.n == 5 && amp.n == 5 && be.n == 5 && fabs(trend_stats_mean(&rate) - 5) < 1e-6);
	trend_stats_since(t, 0, &rate, &amp, &be);
	CHECK(rate.n == t->rate.n); // reading 0 is settling, as in the statistics

	// A copy has its own marks
	struct trend *c = trend_clone(t);
	CHECK(c && c->mark_count == 3 && c->marks != t->marks && c->marks[2].t == 90);
	trend_free(c);

	// Kept in the .tgj
	struct trend *back = round_trip(t);
	CHECK(back->mark_count == 3);
	for(int i = 0; i < 3; i++)
		CHECK(back->marks[i].t == t->marks[i].t && back->marks[i].kind == t->marks[i].kind &&
			!strcmp(back->marks[i].text, t->marks[i].text));
	trend_free(back);

	// The cut deletes the marks in it, and moves those after it back with the readings
	CHECK(trend_delete_range(t, 20, 38) == 10);
	CHECK(t->mark_count == 2 && t->marks[0].kind == TREND_MARK_WIND);
	CHECK(find(t, 38) >= 0 && fabs(t->marks[0].t - 30) < 1e-3); // 50 - 20
	CHECK(fabs(t->marks[1].t - 70) < 1e-3);

	// Starting over forgets them
	trend_reset(t);
	CHECK(t->mark_count == 0 && !trend_last_mark(t));
	trend_free(t);
}

/* 60 readings of 2 s: dial up at 10 s/d until 40 s, crown down at 20 s/d until 60 s; then,
 * adjusted at 60 s, dial up at 2 s/d until 100 s and crown down at 7 s/d. The first reading
 * of each stretch is settling, far from the others. */
static struct trend *make_adjusted(void)
{
	enum {
		COUNT = 60
	};
	float tm[COUNT], rate[COUNT], amp[COUNT], be[COUNT];
	int position[COUNT], settling[COUNT];
	for(int i = 0; i < COUNT; i++) {
		double x = 2 * i;
		int adjusted = x >= 60, down = x >= 100 || (x >= 40 && x < 60);
		tm[i] = x;
		settling[i] = x == 0 || x == 40 || x == 60 || x == 100;
		rate[i] = settling[i] ? 500 : adjusted ? (down ? 7 : 2)
						       : (down ? 20 : 10);
		amp[i] = down ? 250 : 290;
		be[i] = adjusted ? 0.1 : 0.6;
		position[i] = down ? POS_CD : POS_DU;
	}
	struct trend *t = trend_new();
	CHECK(t);
	t->bph = 28800;
	t->la = 52;
	t->nominal_sr = 44100;
	const struct trend_readings readings = {COUNT, tm, rate, amp, be, position, settling};
	CHECK(trend_set_samples(t, &readings, 120) == 0);
	return t;
}

/* The averages as shown: no -0, and a difference that agrees with them */
static void test_shown_mean(void)
{
	struct trend_stats a = {0}, b = {0};
	CHECK(trend_stats_shown_mean(&a, 1) == 0);
	trend_stats_add(&a, -0.04);
	CHECK(trend_stats_shown_mean(&a, 1) == 0 && !signbit(trend_stats_shown_mean(&a, 1)));
	CHECK(fabs(trend_stats_shown_mean(&a, 2) + 0.04) < 1e-9);
	// 1.16 and 2.04: shown as 1.2 and 2.0, 0.8 apart and not 0.9
	struct trend_stats c = {0};
	trend_stats_add(&b, 1.16);
	trend_stats_add(&c, 2.04);
	CHECK(fabs(trend_stats_shown_mean(&c, 1) - trend_stats_shown_mean(&b, 1) - 0.8) < 1e-9);
}

/* The readings between marks, and before and after the last one */
static void test_zones(void)
{
	struct trend_zone *z, before, after;
	CHECK(trend_zones(NULL, &z) == 0 && !z);
	struct trend *t = trend_new();
	CHECK(t && trend_zones(t, &z) == 0 && !z && !trend_mark_effect(t, &before, &after));
	trend_free(t);

	// Without marks, one for each position in turn; nothing to compare
	t = make_adjusted();
	CHECK(trend_zones(t, &z) == 4 && z[0].position == POS_DU && z[1].position == POS_CD);
	free(z);
	CHECK(!trend_mark_effect(t, &before, &after));

	// A mark in the middle of a position splits it; one where it changes adds none
	CHECK(trend_add_mark(t, 60, TREND_MARK_ADJUST, "regulator -1") == 0);
	CHECK(trend_zones(t, &z) == 4);
	free(z);
	CHECK(trend_add_mark(t, 21, TREND_MARK_NOTE, NULL) == 0);
	CHECK(trend_zones(t, &z) == 5);
	CHECK(z[0].t0 == 0 && z[0].t1 == 20 && z[1].t0 == 22 && z[1].t1 == 38);
	CHECK(z[0].rate.n == 10 && fabs(trend_stats_mean(&z[0].rate) - 10) < 1e-6); // not the settling one
	CHECK(z[4].t0 == 100 && z[4].rate.n == 9 && fabs(trend_stats_mean(&z[4].rate) - 7) < 1e-6);
	CHECK(z[4].amp.n == 9 && trend_stats_mean(&z[4].amp) == 250);
	free(z);

	// The effect of the last mark, in the position of the latest reading: crown down
	CHECK(trend_mark_effect(t, &before, &after));
	CHECK(before.position == POS_CD && after.position == POS_CD);
	CHECK(fabs(trend_stats_mean(&before.rate) - 20) < 1e-6);
	CHECK(fabs(trend_stats_mean(&after.rate) - 7) < 1e-6);
	CHECK(fabs(trend_stats_mean(&before.be) - 0.6) < 1e-6);
	CHECK(fabs(trend_stats_mean(&after.be) - 0.1) < 1e-6);

	// Before goes back to the previous mark only, which leaves no readings crown down
	CHECK(trend_add_mark(t, 59, TREND_MARK_NOTE, NULL) == 0);
	CHECK(!trend_mark_effect(t, &before, &after) && !before.rate.n && after.rate.n == 9);
	// A mark just placed has no readings after it
	CHECK(trend_add_mark(t, 119, TREND_MARK_WIND, NULL) == 0);
	CHECK(!trend_mark_effect(t, &before, &after) && !after.rate.n);
	CHECK(trend_zones(t, &z) == 5);
	free(z);
	trend_free(t);
}

/* Combining runs: the readings and marks of b right after a */
static void test_append(void)
{
	struct trend *a = make_trend(), *b = make_trend();
	b->la = 48; // measured with another lift angle: scaled to that of a
	CHECK(trend_add_mark(b, 10, TREND_MARK_WIND, NULL) == 0);
	double join = -1;
	CHECK(trend_append(a, b, &join) == TREND_APPEND_OK);
	// After the end of a (100 s), one interval after its last reading (98 s)
	CHECK(join == 100);
	CHECK(a->count == 2 * N && a->samples[N].t == 100 && a->samples[N - 1].t == 98);
	CHECK(fabs(trend_elapsed(a) - 200) < 1e-6);
	CHECK(a->samples[N].settling && a->samples[N].position == POS_DU);
	CHECK(fabs(a->samples[N + 1].amp - 250 * 52.0 / 48) < 1e-3 && a->la == 52);
	CHECK(b->la == 48 && b->samples[1].amp == 250); // b is not changed
	CHECK(a->mark_count == 1 && a->marks[0].t == 110);
	// The statistics of both: the positions add up
	CHECK(a->rate.n == 2 * (N - 1) && a->pos_rate[POS_CD].n == 2 * b->pos_rate[POS_CD].n);
	// Kept in the .tgj
	struct trend *back = round_trip(a);
	CHECK(back->count == 2 * N && back->mark_count == 1);
	trend_free(back);

	// Without a lift angle change, nor anything before
	struct trend *e = trend_new();
	CHECK(trend_append(e, b, &join) == TREND_APPEND_OK && join == 0);
	CHECK(e->count == N && e->bph == 21600 && e->la == 48 && e->samples[1].amp == 250);
	CHECK(fabs(trend_elapsed(e) - 100) < 1e-6);
	trend_free(e);

	// What cannot be joined: other beat rates, too many readings
	b->bph = 28800;
	int count = a->count;
	CHECK(trend_append(a, b, NULL) == TREND_APPEND_BPH && a->count == count);
	b->bph = 21600;
	b->count = TREND_MAX_SAMPLES;
	CHECK(trend_append(a, b, NULL) == TREND_APPEND_FULL && a->count == count);
	b->count = N;
	trend_free(a);
	trend_free(b);
}

int main(void)
{
	test_middle();
	test_silence();
	test_nothing();
	test_first_last_all();
	test_live();
	test_file();
	test_csv();
	test_marks();
	test_zones();
	test_shown_mean();
	test_append();
	return 0;
}
