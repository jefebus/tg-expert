/* The Trend readings of the computer do not depend on the pace of the analysis.
 *
 * The same synthetic recording is given to the analysis in pieces of different
 * sizes, asking for a cycle after each piece: one cycle per Trend interval, as at
 * maximum speed and in tg-expert-cli; one every 100 ms, as the program does live;
 * an irregular pace; and long pieces, as a computer that falls behind. Every pace
 * must give the same readings, value for value. */
#include <assert.h>
#include <math.h>

#include "../src/tg.h"

#define CHECK(X)                                                        \
	do {                                                            \
		if(!(X)) {                                              \
			fprintf(stderr, "line %d: %s\n", __LINE__, #X); \
			fflush(stderr);                                 \
			exit(1);                                        \
		}                                                       \
	} while(0)

#define RATE 44100
#define BPH 21600
#define LA 52.0
#define SECONDS 41 // not a multiple of the interval: the end is not a reading
#define MAX_READINGS 32

struct reading {
	double rate, amp, be, tic_amp, toc_amp;
	int is_old, rate_only;
	gint64 t; // reading_us, from the first one
};

/* A watch: every beat, three short decaying bursts, and a little noise */
static float *watch_signal(long n)
{
	float *x = calloc(n, sizeof(*x));
	CHECK(x);
	unsigned seed = 12345;
	for(long i = 0; i < n; i++) {
		seed = seed * 1103515245u + 12345u;
		x[i] = 0.002f * (((seed >> 16) & 0x7fff) / 16384.0f - 1);
	}
	/* 0.3 ms of beat error and a slightly slow beat, so that the readings are not trivial */
	const double beat = 3600.0 * RATE / BPH * (1 + 5e-5);
	static const double offsets_ms[3] = {0, 4, 9}, levels[3] = {0.25, 0.6, 1.0};
	for(long b = 0; b * beat < n; b++) {
		double shift = (b % 2 ? 0.3 : 0) * RATE / 1000;
		for(int p = 0; p < 3; p++) {
			long start = (long)lrint(b * beat + shift + offsets_ms[p] * RATE / 1000);
			for(long k = 0; k < RATE / 500 && start + k < n; k++)
				x[start + k] += levels[p] * 0.5 * exp(-k / (RATE / 4000.0)) *
					sin(2 * M_PI * 4000.0 * k / RATE);
		}
	}
	return x;
}

/* Analyse x in pieces of the sizes in pace[] (in frames, used in turn), one cycle
 * after each piece, and keep the readings */
static int analyse(const float *x, long n, const long *pace, int paces, struct reading *out)
{
	CHECK(!start_audio_file_input(RATE));
	audio_clock_use_file(RATE);
	struct computer *c = start_computer(RATE, BPH, LA, 0, 0);
	CHECK(c);
	int count = 0;
	gint64 first = 0;
	long given = 0;
	for(int k = 0; given < n; k++) {
		long piece = pace[k % paces];
		if(piece > n - given) piece = n - given;
		/* Pieces of at most 10 ms, as the feeder of a recording gives them */
		for(long i = 0; i < piece; i += RATE / 100) {
			long m = piece - i < RATE / 100 ? piece - i : RATE / 100;
			audio_push_frames(x + given + i, (unsigned long)m, 0);
		}
		given += piece;
		lock_computer(c);
		c->bph = BPH;
		c->la = LA;
		c->recompute = 1;
		uint64_t cycle = ++c->cycles_requested;
		unlock_computer(c);
		CHECK(computer_wait_cycle(c, cycle, 60000));
		struct snapshot *s;
		for(;;) {
			lock_computer(c);
			s = computer_take_reading(c);
			unlock_computer(c);
			if(!s) break;
			s->bph = BPH;
			s->la = LA;
			s->cal = 0;
			compute_results(s);
			CHECK(count < MAX_READINGS);
			CHECK(s->reading_us);
			if(!count) first = s->reading_us;
			out[count++] = (struct reading){
				.rate = s->rate,
				.amp = s->amp,
				.be = s->be,
				.tic_amp = s->tic_amp,
				.toc_amp = s->toc_amp,
				.is_old = s->is_old,
				.rate_only = s->rate_only,
				.t = s->reading_us - first,
			};
			snapshot_destroy(s);
		}
	}
	lock_computer(c);
	c->recompute = -1;
	unlock_computer(c);
	computer_destroy(c);
	return count;
}

static void same(const struct reading *a, int na, const struct reading *b, int nb, const char *what)
{
	if(na != nb) {
		fprintf(stderr, "%s: %d readings instead of %d\n", what, nb, na);
		exit(1);
	}
	for(int i = 0; i < na; i++) {
		/* A reading without a signal (is_old) is a gap in the Trend: it keeps the
		 * waveform of the cycle before, which depends on the pace, and is not used */
		int used = !a[i].is_old;
		if(a[i].is_old != b[i].is_old || a[i].rate_only != b[i].rate_only ||
			a[i].t != b[i].t ||
			(used &&
				(a[i].rate != b[i].rate || a[i].amp != b[i].amp ||
					a[i].be != b[i].be || a[i].tic_amp != b[i].tic_amp ||
					a[i].toc_amp != b[i].toc_amp))) {
			fprintf(stderr,
				"%s: reading %d differs: old %d/%d rate_only %d/%d "
				"rate %.6f/%.6f amp %.6f/%.6f be %.6f/%.6f tic %.3f/%.3f toc %.3f/%.3f "
				"t %lld/%lld\n",
				what, i, a[i].is_old, b[i].is_old, a[i].rate_only, b[i].rate_only,
				a[i].rate, b[i].rate, a[i].amp, b[i].amp, a[i].be, b[i].be,
				a[i].tic_amp, b[i].tic_amp, a[i].toc_amp, b[i].toc_amp,
				(long long)a[i].t, (long long)b[i].t);
			exit(1);
		}
	}
	printf("%s: %d readings, the same\n", what, na);
	fflush(stdout);
}

int main(void)
{
	struct main_window window = {0};
	window.config_file = g_key_file_new();
	algorithm_settings_load(&window);
	g_key_file_free(window.config_file);
	audio_set_console_mode();

	long n = (long)SECONDS * RATE;
	float *x = watch_signal(n);
	static struct reading reference[MAX_READINGS], other[MAX_READINGS];

	// One cycle per Trend interval: as at maximum speed
	const long interval[] = {TREND_INTERVAL_S * RATE};
	int count = analyse(x, n, interval, 1, reference);
	for(int i = 0; i < count; i++)
		printf("reading %2d at %5.1f s: old %d rate %+.2f amp %.0f be %.2f\n", i,
			2 + reference[i].t / 1e6, reference[i].is_old, reference[i].rate,
			reference[i].amp, reference[i].be);
	fflush(stdout);
	/* A reading at every multiple of the interval, 2 s apart, the first at 2 s */
	CHECK(count == SECONDS / TREND_INTERVAL_S);
	for(int i = 0; i < count; i++)
		CHECK(reference[i].t == (gint64)i * TREND_INTERVAL_S * 1000000);
	/* The watch is measured: its beat is 5e-5 slow, -4.3 s/d */
	int measured = 0;
	for(int i = 0; i < count; i++)
		if(!reference[i].is_old && fabs(reference[i].rate + 4.32) < 1) measured++;
	CHECK(measured >= count / 2);

	// Every 100 ms: as live
	const long live[] = {RATE / 10};
	same(reference, count, other, analyse(x, n, live, 1, other), "100 ms");

	// An irregular pace, with pieces shorter and longer than the interval
	const long irregular[] = {RATE * 37 / 100, RATE * 3 / 1000, RATE * 23 / 10, RATE / 7};
	same(reference, count, other, analyse(x, n, irregular, 4, other), "irregular");

	/* Falling behind: after a first cycle at the start, as the program does, 7 s at a
	 * time, so that several readings are due in one cycle. (The readings start at the
	 * first cycle of an analysis: one first asked for at 7 s would start at 8 s.) */
	const long behind[] = {
		RATE / 2, RATE * 7, RATE * 7, RATE * 7, RATE * 7, RATE * 7, RATE * 7};
	same(reference, count, other, analyse(x, n, behind, 7, other), "7 s");

	free(x);
	return 0;
}
