/* TG-31: preview of the shared renderers in the three themes.
 *
 * Writes render-preview.pdf (or the file given as argument) with one page per
 * theme: screen, document colour and document monochrome. Each page holds
 * the three correlation graphs of a synthetic recording, drawn as vectors
 * directly on the PDF surface, at the sizes a report would use (points).
 * Check by eye that the document themes are legible on white, that the
 * monochrome page keeps the positions apart by symbol, and that the readings
 * beyond the fixed rate range are counted ("Off scale") and not drawn on
 * the border.
 *
 * Then it writes report-preview.pdf: the PDF report (TG-16) of the same
 * synthetic data, with Markdown notes, as File > Export report does: the
 * table of the runs, run 1 (closed, two snapshots, final state left out),
 * run 2 (in progress, its state shown) and a snapshot of an older file. Give
 * "mono" as second argument for the monochrome report:
 *   ./render_preview render-preview.pdf mono
 *
 * Build (MSYS2 or Linux), from the source tree:
 *   gcc -o render_preview tests/render_preview.c src/ui/render/render.c src/ui/render/correlations.c \
 *       src/core/trend.c src/ui/render/trend_render.c src/ui/render/waveform_render.c src/ui/render/paperstrip_render.c \
 *       src/ui/render/report.c src/core/session.c src/core/serializer.c \
 *       -DPROGRAM_NAME='"tg-expert"' -DVERSION='"preview"' \
 *       $(pkg-config --cflags --libs gtk4 cairo-pdf pangocairo) -lm
 * The few functions of the rest of the program that these need are stubbed
 * below. */
#include <assert.h>
#include <cairo-pdf.h>
#include <glib/gstdio.h>
#include "../src/tg.h"

#define CHECK(X)                                                        \
	do {                                                            \
		if(!(X)) {                                              \
			fprintf(stderr, "line %d: %s\n", __LINE__, #X); \
			abort();                                        \
		}                                                       \
	} while(0)

/* Stubs: only used by the GTK page, not by the renderers */
/* The report frees its copies with snapshot_destroy(); here they are
 * shallow copies of the static synthetic snapshot (preview_snapshot()):
 * only the struct and its notes are their own */
void snapshot_destroy(struct snapshot *s)
{
	free(s->notes);
	free(s);
}
GtkWidget *op_create_trend_span_combo(struct output_panel *op)
{
	UNUSED(op);
	return NULL;
}
GtkWidget *op_create_trend_be_combo(struct output_panel *op)
{
	UNUSED(op);
	return NULL;
}
int algorithm_settings_custom(int light)
{
	UNUSED(light);
	return 0;
} // used by trend.c
double algorithm_parameters[ALG_COUNT]; // trend.c (trend_rescale_lift_angle)

static struct trend *synthetic_trend(void)
{
	static struct trend_sample samples[600];
	struct trend *t = calloc(1, sizeof(*t));
	CHECK(t);
	int n = 0;
	unsigned seed = 12345;
	// Repeatable scatter around a trend for each position, like real readings
#define NOISE() ((seed = seed * 1103515245u + 12345u), ((seed >> 8) & 0xffff) / 65535.0 - .5)
	for(int pos = POS_NONE; pos < POS_COUNT; pos++) {
		// 160 s per position, over the 2 min the positional evaluation needs
		for(int i = 0; i < 80 && n < 600; i++, n++) {
			double phase = i / 80.0;
			struct trend_sample *s = &samples[n];
			s->t = n * TREND_INTERVAL_S;
			s->amp = 230 + 60 * phase + 5 * pos + 8 * NOISE();
			s->rate = -6 + 3 * pos + 4 * sin(phase * 6.28) + (pos == POS_CR ? 12 : 0) +
				3 * NOISE();
			s->be = 0.2 + 0.1 * pos + 0.3 * phase + 0.08 * NOISE();
			s->position = pos;
			s->settling = 0;
		}
	}
	// trend_set_samples() fills the statistics as when a file is loaded
	static float tm[600], rate[600], amp[600], be[600];
	static int position[600], settling[600];
	for(int i = 0; i < n; i++) {
		tm[i] = samples[i].t;
		rate[i] = samples[i].rate;
		amp[i] = samples[i].amp;
		be[i] = samples[i].be;
		position[i] = samples[i].position;
		settling[i] = i % 80 < 3; // a few settling readings after each change
	}
	t->samples = NULL; // trend_set_samples() allocates its own copy
	t->count = 0;
	t->bph = 28800;
	t->la = 52;
	t->cal = 0;
	t->nominal_sr = 44100;
	const struct trend_readings readings = {n, tm, rate, amp, be, position, settling};
	CHECK(trend_set_samples(t, &readings, n * TREND_INTERVAL_S) == 0);
	return t;
}

/* A snapshot with a synthetic averaged waveform: 21600 bph at 44.1 kHz, a
 * tic and a toc made of a lift pulse and a louder drop */
static struct snapshot *synthetic_snapshot(void)
{
	static float wave[14700];
	static struct processing_buffers pb;
	static struct snapshot s;
	const double sr = 44100, period = 7200.0 / 21600 * sr;
	const int tic = 2000, toc = 9350;
	for(int i = 0; i < (int)period; i++) {
		double v = 0.02;
		for(int b = 0; b < 2; b++) {
			double t = (i - (b ? toc : tic)) / sr * 1000; // ms from the beat
			v += 0.35 * exp(-(t + 9) * (t + 9) / 0.8);    // lift pulse, 9 ms before
			v += (b ? 0.8 : 1.0) * exp(-t * t / 1.5);     // drop
			v += 0.25 * exp(-(t - 4) * (t - 4) / 3);
		}
		wave[i] = v;
	}
	pb.waveform = wave;
	pb.sample_count = (int)period;
	pb.period = period;
	pb.waveform_max = 1.1;
	pb.sample_rate = (int)sr;
	pb.tic = tic;
	pb.toc = toc;
	pb.tic_pulse = 9 * sr / 1000;
	pb.toc_pulse = 9 * sr / 1000;
	s.pb = &pb;
	s.sample_rate = sr;
	s.nominal_sr = (int)sr;
	s.bph = s.guessed_bph = 21600;
	s.la = 52;
	s.amp = 280;

	// A minute of beats for the paperstrip: +8 s/d, so that the trace leans
	// right; tic and toc alternate, with a small beat error. The amplitude
	// drops slowly and, for a few readings, below the scale (not drawn).
	static uint64_t events[360];
	static unsigned char tictoc[360];
	static float amps[180];
	static uint64_t amps_time[180];
	const double beat = sr * 3600 / 21600 * (1 - 8.0 / 86400);
	for(int i = 0; i < 360; i++) {
		events[i] = (uint64_t)(sr + i * beat + (i % 2 ? 0.4e-3 * sr : 0));
		tictoc[i] = !(i % 2);
	}
	for(int i = 0; i < 180; i++) {
		amps_time[i] = events[2 * i];
		double deg = 290 - i * 0.4 - (i > 150 && i < 156 ? 220 : 0);
		amps[i] = deg / s.la;
	}
	s.events = events;
	s.events_tictoc = tictoc;
	s.events_count = 360;
	s.events_wp = 359;
	s.amps = amps;
	s.amps_time = amps_time;
	s.amps_count = 180;
	s.amps_wp = 179;
	s.rate = 8;
	s.trace_zoom = 1;
	s.trace_centering = 0;
	s.timestamp = events[359] + 100;
	return &s;
}

/* A copy of the synthetic snapshot for the report, as a run's state
 * (saved_state 1) or a snapshot of a run (its number snap) */
static struct snapshot *preview_snapshot(
	int position, int64_t wall_time, int saved_state, int run, int snap)
{
	struct snapshot *c = malloc(sizeof(*c));
	CHECK(c);
	*c = *synthetic_snapshot();
	c->notes = NULL;
	c->position = position;
	c->wall_time = wall_time;
	c->saved_state = saved_state;
	c->run = run;
	c->snap = snap;
	c->run_start = 0;
	return c;
}

/* ---- Cases that the preview pages do not reach ----
 *
 * Drawn on an image instead of the PDF and checked by their pixels: whether
 * something was drawn (a pixel that differs from the one at the top left
 * corner, the background), where, and whether two drawings differ. */

#define EDGE_W 360
#define EDGE_H 240

static cairo_t *edge_begin(cairo_surface_t **surface, int width, int height)
{
	*surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
	CHECK(cairo_surface_status(*surface) == CAIRO_STATUS_SUCCESS);
	cairo_t *cr = cairo_create(*surface);
	CHECK(cairo_status(cr) == CAIRO_STATUS_SUCCESS);
	return cr;
}

/* The pixels that differ from the one at the top left corner; box, if given, gets the
 * bounding box of them (left, top, right, bottom) */
static int edge_drawn(cairo_surface_t *surface, int box[4])
{
	cairo_surface_flush(surface);
	const int width = cairo_image_surface_get_width(surface);
	const int height = cairo_image_surface_get_height(surface);
	const int stride = cairo_image_surface_get_stride(surface) / 4;
	const uint32_t *p = (const uint32_t *)cairo_image_surface_get_data(surface);
	int n = 0;
	int left = width, top = height, right = -1, bottom = -1;
	for(int y = 0; y < height; y++) {
		for(int x = 0; x < width; x++) {
			if(p[y * stride + x] == p[0]) continue;
			n++;
			if(x < left) left = x;
			if(x > right) right = x;
			if(y < top) top = y;
			if(y > bottom) bottom = y;
		}
	}
	if(box) {
		box[0] = left;
		box[1] = top;
		box[2] = right;
		box[3] = bottom;
	}
	return n;
}

static int edge_same(cairo_surface_t *a, cairo_surface_t *b)
{
	cairo_surface_flush(a);
	cairo_surface_flush(b);
	const int width = cairo_image_surface_get_width(a);
	const int height = cairo_image_surface_get_height(a);
	if(width != cairo_image_surface_get_width(b) || height != cairo_image_surface_get_height(b))
		return 0;
	const unsigned char *pa = cairo_image_surface_get_data(a);
	const unsigned char *pb = cairo_image_surface_get_data(b);
	const int stride = cairo_image_surface_get_stride(a);
	for(int y = 0; y < height; y++) {
		if(memcmp(pa + y * stride, pb + y * stride, width * 4)) return 0;
	}
	return 1;
}

/* Something was drawn in each of the n images, and no two are the same; they are freed */
static void edge_check_all(cairo_surface_t **s, int n)
{
	for(int i = 0; i < n; i++) {
		if(edge_drawn(s[i], NULL) <= 0) {
			fprintf(stderr, "drawing %d is empty\n", i);
			abort();
		}
	}
	for(int i = 0; i < n; i++) {
		for(int j = i + 1; j < n; j++) {
			if(edge_same(s[i], s[j])) {
				fprintf(stderr, "drawings %d and %d are the same\n", i, j);
				abort();
			}
		}
	}
	for(int i = 0; i < n; i++)
		cairo_surface_destroy(s[i]);
}

/* A Trend of count readings, as when a file is loaded. positions: 0 none set, 1 one,
 * 2 three; amplitude 0 leaves the amplitude unavailable */
static struct trend *edge_trend(int count, int positions, int amplitude)
{
	static float tm[120], rate[120], amp[120], be[120];
	static int position[120], settling[120];
	CHECK(count > 0 && count <= 120);
	for(int i = 0; i < count; i++) {
		tm[i] = i * TREND_INTERVAL_S;
		rate[i] = 3 + 2 * sin(i / 5.0);
		amp[i] = amplitude ? 250 + 10 * sin(i / 7.0) : 0;
		be[i] = 0.3f;
		if(positions == 0)
			position[i] = POS_NONE;
		else if(positions == 1)
			position[i] = POS_DU;
		else
			position[i] = POS_DU + i * 3 / count;
		settling[i] = 0;
	}
	struct trend *t = calloc(1, sizeof(*t));
	CHECK(t);
	t->bph = 21600;
	t->la = 52;
	t->nominal_sr = 44100;
	const struct trend_readings readings = {count, tm, rate, amp, be, position, settling};
	CHECK(trend_set_samples(t, &readings, count * TREND_INTERVAL_S) == 0);
	return t;
}

/* The text of the amplitude of a snapshot, with and without tic and toc */
static void edge_amplitude_text(void)
{
	struct snapshot s = {0};
	char text[64];
	snapshot_amp_string(text, sizeof(text), &s);
	CHECK(!strcmp(text, "---"));
	s.amp = 280;
	snapshot_amp_string(text, sizeof(text), &s);
	CHECK(!strcmp(text, "280\xC2\xB0"));
	s.tic_amp = 282;
	s.toc_amp = 278;
	snapshot_amp_string(text, sizeof(text), &s);
	CHECK(!strcmp(text, "280\xC2\xB0 (282/278)"));
	s.toc_amp = 0;
	snapshot_amp_string(text, sizeof(text), &s);
	CHECK(!strcmp(text, "280\xC2\xB0 (282/\xE2\x80\x94)"));
	s.tic_amp = 0;
	s.toc_amp = 278;
	snapshot_amp_string(text, sizeof(text), &s);
	CHECK(!strcmp(text, "280\xC2\xB0 (\xE2\x80\x94/278)"));
	s.amp = -1; // not available
	snapshot_amp_string(text, sizeof(text), &s);
	CHECK(!strcmp(text, "---"));
}

/* The themes, the symbols of the positions and their legend */
static void edge_symbols(void)
{
	CHECK(render_theme_get(RENDER_THEME_COUNT) == render_theme_get(RENDER_SCREEN));
	CHECK(render_theme_get(-1) == render_theme_get(RENDER_SCREEN));

	/* In monochrome the positions stay apart by their shape, and one that does not
	 * exist is drawn as "not set" */
	const struct render_theme *mono = render_theme_get(RENDER_DOC_MONO);
	cairo_surface_t *s[POS_COUNT];
	for(int pos = POS_NONE; pos < POS_COUNT; pos++) {
		cairo_t *cr = edge_begin(&s[pos], 40, 40);
		render_position_symbol(cr, mono, pos, 20, 20, 8);
		cairo_destroy(cr);
	}
	cairo_surface_t *beyond, *below;
	cairo_t *cr = edge_begin(&beyond, 40, 40);
	render_position_symbol(cr, mono, 99, 20, 20, 8);
	cairo_destroy(cr);
	cr = edge_begin(&below, 40, 40);
	render_position_symbol(cr, mono, -1, 20, 20, 8);
	cairo_destroy(cr);
	CHECK(edge_same(beyond, s[POS_NONE]) && edge_same(below, s[POS_NONE]));
	cairo_surface_destroy(beyond);
	cairo_surface_destroy(below);
	edge_check_all(s, POS_COUNT);

	/* The legend: the positions of the mask only, each one wider than none */
	cairo_surface_t *surface;
	cr = edge_begin(&surface, EDGE_W, EDGE_H);
	const struct render_theme *th = render_theme_get(RENDER_SCREEN);
	double all = render_position_legend(cr, th, 10, 20, 10, 0);
	double two = render_position_legend(cr, th, 10, 20, 10, (1u << POS_DU) | (1u << POS_DD));
	double one = render_position_legend(cr, th, 10, 20, 10, 1u << POS_NONE);
	CHECK(all > two && two > one && one > 10);
	cairo_destroy(cr);
	cairo_surface_destroy(surface);
}

/* A message centred in its area, on every theme; one that does not fit is wrapped */
static void edge_message(void)
{
	int single_height = 0;
	for(int id = 0; id < RENDER_THEME_COUNT; id++) {
		cairo_surface_t *surface;
		cairo_t *cr = edge_begin(&surface, 200, 100);
		render_message(cr, render_theme_get(id), 200, 100, "No data");
		cairo_destroy(cr);
		int box[4];
		CHECK(edge_drawn(surface, box) > 30);
		CHECK(abs((box[0] + box[2]) / 2 - 100) <= 12);
		CHECK(abs((box[1] + box[3]) / 2 - 50) <= 12);
		if(id == RENDER_SCREEN) single_height = box[3] - box[1];
		cairo_surface_destroy(surface);
	}
	cairo_surface_t *surface;
	cairo_t *cr = edge_begin(&surface, 120, 100);
	render_message(cr, render_theme_get(RENDER_SCREEN), 120, 100,
		"A message that is longer than the width of the area, so it takes more lines");
	cairo_destroy(cr);
	int box[4];
	CHECK(edge_drawn(surface, box) > 30);
	CHECK(box[0] >= 0 && box[2] < 120);
	CHECK(box[3] - box[1] > single_height);
	cairo_surface_destroy(surface);
}

/* A scatter plot says why it has no points */
static void edge_correlation_messages(void)
{
	const struct render_theme *th = render_theme_get(RENDER_SCREEN);
	struct trend_sample samples[3] = {
		{.t = 0, .rate = 1, .amp = 250, .be = 0.2f, .position = POS_DU},
		{.t = 2, .rate = 2, .amp = 252, .be = 0.2f, .position = POS_DU},
		{.t = 4, .rate = 3, .amp = 254, .be = 0.2f, .position = POS_DU}};
	struct trend with_samples = {0};
	with_samples.samples = samples;
	with_samples.count = 3;
	struct trend empty = {0};

	/* Too small for a graph: only the background */
	cairo_surface_t *surface;
	struct correlation_options o = {
		.kind = CORRELATION_AMP_RATE, .position = -1, .t0 = 0, .t1 = 60, .font = 10};
	cairo_t *cr = edge_begin(&surface, 80, 80);
	render_correlation(cr, 80, 80, &with_samples, &o, th);
	cairo_destroy(cr);
	CHECK(edge_drawn(surface, NULL) == 0);
	cairo_surface_destroy(surface);

	const struct {
		const struct trend *t;
		double t0, t1;
		int position;
	} cases[4] = {
		{NULL, 0, 60, -1},		 // no statistics saved
		{&empty, 0, 60, -1},		 // nothing was recorded
		{&with_samples, 1000, 2000, -1}, // none in the time range
		{&with_samples, 0, 60, POS_CR},	 // none in the position
	};
	cairo_surface_t *s[4];
	for(int i = 0; i < 4; i++) {
		o.t0 = cases[i].t0;
		o.t1 = cases[i].t1;
		o.position = cases[i].position;
		cr = edge_begin(&s[i], EDGE_W, EDGE_H);
		render_correlation(cr, EDGE_W, EDGE_H, cases[i].t, &o, th);
		cairo_destroy(cr);
	}
	edge_check_all(s, 4);
}

/* The statistics have the row of the beat error, in its colour, also without amplitudes of
 * tic and toc (files of older versions have none) */
static void edge_beat_error_row(const struct trend *t)
{
	const struct render_theme *th = render_theme_get(RENDER_SCREEN);
	const struct trend_render_options o = {.sections = TREND_RENDER_STATS, .font = 24};
	const int wanted[3] = {
		(int)(th->be.b * 255 + .5), (int)(th->be.g * 255 + .5), (int)(th->be.r * 255 + .5)};
	cairo_surface_t *s;
	cairo_t *cr = edge_begin(&s, 900, 400);
	render_trend(cr, 900, 400, t, &o, th);
	cairo_destroy(cr);
	cairo_surface_flush(s);
	const unsigned char *data = cairo_image_surface_get_data(s);
	const int stride = cairo_image_surface_get_stride(s);
	int found = 0;
	CHECK(!t->tic_amp.n && !t->toc_amp.n && t->be.n);
	for(int y = 0; y < 400; y++)
		for(int x = 0; x < 900; x++) {
			const unsigned char *p = data + y * stride + 4 * x;
			found += abs(p[0] - wanted[0]) < 3 && abs(p[1] - wanted[1]) < 3 &&
				abs(p[2] - wanted[2]) < 3;
		}
	CHECK(found > 0);
	cairo_surface_destroy(s);
}

/* The Trend page without readings says why, and with them it adapts to what there is */
static void edge_trend_page(void)
{
	const struct render_theme *th = render_theme_get(RENDER_SCREEN);
	struct trend_render_options o = {
		.sections = TREND_RENDER_STATS | TREND_RENDER_GRAPHS, .font = 12};
	cairo_surface_t *s[5];
	cairo_t *cr;

	struct trend empty = {0};
	struct trend frozen = {0};
	frozen.frozen = 1;
	const struct {
		const struct trend *t;
		int paused, calibrating;
	} messages[5] = {
		{NULL, 0, 0},	 // the snapshot was saved without a Trend
		{&empty, 1, 0},	 // paused
		{&empty, 0, 1},	 // calibrating
		{&frozen, 0, 0}, // a copy that has no readings
		{&empty, 0, 0},	 // waiting for a signal
	};
	for(int i = 0; i < 5; i++) {
		o.paused = messages[i].paused;
		o.calibrating = messages[i].calibrating;
		cr = edge_begin(&s[i], EDGE_W, EDGE_H);
		render_trend(cr, EDGE_W, EDGE_H, messages[i].t, &o, th);
		cairo_destroy(cr);
	}
	edge_check_all(s, 5);

	/* The height that the page needs */
	struct trend *plain = edge_trend(60, 0, 1);
	struct trend *several = edge_trend(60, 2, 1);
	CHECK(render_trend_min_height(NULL, 600, 12) == 0);
	CHECK(render_trend_min_height(&empty, 600, 12) == 0);
	CHECK(render_trend_min_height(plain, 600, 12) > 0);
	CHECK(render_trend_min_height(plain, 600, 16) > render_trend_min_height(plain, 600, 12));
	// Side by side, the tables need less height
	CHECK(render_trend_min_height(several, 800, 12) < render_trend_min_height(several, 400, 12));
	CHECK(render_trend_stats_height(several, 12) > render_trend_stats_height(plain, 12));

	/* With readings: no position set, one, several without amplitude, the 100 h limit,
	 * tic and toc, a fixed span and scales, graphs only and statistics only */
	struct trend *one = edge_trend(60, 1, 1);
	struct trend *no_amp = edge_trend(60, 2, 0);
	struct trend *full = edge_trend(60, 0, 1);
	full->full = 1;
	const struct {
		const struct trend *t;
		int sections, span_s, rate_range, be_range;
		double tic, toc;
	} variants[8] = {
		{plain, TREND_RENDER_STATS | TREND_RENDER_GRAPHS, 0, 0, 0, 0, 0},
		{one, TREND_RENDER_STATS | TREND_RENDER_GRAPHS, 0, 0, 0, 0, 0},
		{no_amp, TREND_RENDER_STATS | TREND_RENDER_GRAPHS, 0, 0, 0, 0, 0},
		{full, TREND_RENDER_STATS | TREND_RENDER_GRAPHS, 0, 0, 0, 0, 0},
		{plain, TREND_RENDER_STATS | TREND_RENDER_GRAPHS, 0, 0, 0, 250, 255},
		{plain, TREND_RENDER_STATS | TREND_RENDER_GRAPHS, 60, 10, 2, 0, 0},
		{plain, TREND_RENDER_GRAPHS, 0, 0, 0, 0, 0},
		{plain, TREND_RENDER_STATS, 0, 0, 0, 0, 0},
	};
	cairo_surface_t *v[8];
	for(int i = 0; i < 8; i++) {
		struct trend_render_options vo = {.sections = variants[i].sections,
			.span_s = variants[i].span_s,
			.rate_range = variants[i].rate_range,
			.be_range = variants[i].be_range,
			.font = 8,
			.now_tic_amp = variants[i].tic,
			.now_toc_amp = variants[i].toc};
		cr = edge_begin(&v[i], 420, 420);
		render_trend(cr, 420, 420, variants[i].t, &vo, th);
		cairo_destroy(cr);
	}
	edge_check_all(v, 8);
	edge_beat_error_row(plain);
	trend_free(plain);
	trend_free(several);
	trend_free(one);
	trend_free(no_amp);
	trend_free(full);
}

/* The paperstrip with the rate guide, other tick labels, in calibration and where it cannot
 * be drawn */
static void edge_paperstrip(void)
{
	const struct render_theme *th = render_theme_get(RENDER_SCREEN);
	struct snapshot *base = synthetic_snapshot();
	struct paperstrip_options o = {.tick_seconds = 10,
		.window_seconds = 60,
		.guide_rate = NAN,
		.now = base->timestamp,
		.font = 8,
		.legend = 1};
	struct snapshot calibration = *base;
	calibration.calibrate = 1;
	calibration.cal = 100;
	struct snapshot unusable = *base;
	unusable.sample_rate = 0;
	unusable.nominal_sr = 0;

	cairo_surface_t *s[5];
	cairo_t *cr = edge_begin(&s[0], 200, 400);
	render_paperstrip(cr, 200, 400, base, &o, th);
	cairo_destroy(cr);

	o.guide_rate = 8; // a rate guide, and its entry in the legend
	cr = edge_begin(&s[1], 200, 400);
	render_paperstrip(cr, 200, 400, base, &o, th);
	cairo_destroy(cr);

	o.guide_rate = NAN;
	o.tick_seconds = 5; // labels with the hundredths of a second
	cr = edge_begin(&s[2], 200, 400);
	render_paperstrip(cr, 200, 400, base, &o, th);
	cairo_destroy(cr);

	o.tick_seconds = 10;
	o.legend = 0;
	cr = edge_begin(&s[3], 200, 400);
	render_paperstrip(cr, 200, 400, base, &o, th);
	cairo_destroy(cr);

	o.legend = 1; // calibration: one row of scales, its own ruler and legend
	cr = edge_begin(&s[4], 200, 400);
	render_paperstrip(cr, 200, 400, &calibration, &o, th);
	cairo_destroy(cr);
	edge_check_all(s, 5);

	/* Without a sample rate there is no sweep, and with no width no strip */
	cairo_surface_t *none;
	cr = edge_begin(&none, 200, 400);
	render_paperstrip(cr, 200, 400, &unusable, &o, th);
	cairo_destroy(cr);
	CHECK(edge_drawn(none, NULL) == 0);
	cairo_surface_destroy(none);
	cr = edge_begin(&none, 200, 400);
	render_paperstrip(cr, 0, 400, base, &o, th);
	cairo_destroy(cr);
	CHECK(edge_drawn(none, NULL) == 0);
	cairo_surface_destroy(none);
}

static void edge_cases(void)
{
	edge_amplitude_text();
	edge_symbols();
	edge_message();
	edge_correlation_messages();
	edge_trend_page();
	edge_paperstrip();
}

static int report_preview(int argc, char **argv, struct trend *t, int variant);

int main(int argc, char **argv)
{
	edge_cases();
	const char *path = argc > 1 ? argv[1] : "render-preview.pdf";
	const double page_w = 595, page_h = 842; // A4 in points
	cairo_surface_t *surface = cairo_pdf_surface_create(path, page_w, page_h);
	CHECK(cairo_surface_status(surface) == CAIRO_STATUS_SUCCESS);
	cairo_t *cr = cairo_create(surface);
	struct trend *t = synthetic_trend();
	// Marks of events: drawn on the graphs, the last one with its averages since
	CHECK(trend_add_mark(t, 600, TREND_MARK_ADJUST, NULL) == 0);
	CHECK(trend_add_mark(t, 1800, TREND_MARK_NOTE, "Regulator moved two divisions") == 0);

	for(int theme = 0; theme < RENDER_THEME_COUNT; theme++) {
		const struct render_theme *th = render_theme_get(theme);
		double side = (page_w - 4 * 20) / 3;
		for(int row = 0; row < 2; row++) {
			for(int kind = 0; kind < CORRELATION_COUNT; kind++) {
				struct correlation_options o = {0};
				o.kind = kind;
				o.position = -1;
				correlation_time_range(t, 0, &o.t0, &o.t1);
				o.rate_range =
					row ? 10 : 0; // second row: fixed ±10 s/d, some off scale
				o.be_range = 0;
				o.font = 7;
				cairo_save(cr);
				cairo_translate(
					cr, 20 + kind * (side + 20), 40 + row * (side + 40));
				render_correlation(cr, side, side, t, &o, th);
				cairo_restore(cr);
			}
		}
		// The legend, drawn with the same symbols as the points (shared with
		// the report). Its text uses the theme colour: on the screen theme it
		// is white, so it gets a black strip behind it.
		double ly = 40 + 2 * (side + 40) + 10;
		render_set_rgb(cr, th->background, 1);
		cairo_rectangle(cr, 20, ly - 10, page_w - 40, 14);
		cairo_fill(cr);
		render_position_legend(cr, th, 30, ly, 8, 0);
		// The Trend page below: statistics and the three graphs, rate fixed
		// at ±10 s/d so that some readings are off scale
		struct trend_render_options to = {
			.sections = TREND_RENDER_STATS | TREND_RENDER_GRAPHS,
			.span_s = 0,
			.rate_range = 10,
			.be_range = 0,
			.font = 8,
			.calibrating = 0};
		double top = 40 + 2 * (side + 40) + 30;
		cairo_save(cr);
		cairo_translate(cr, 20, top);
		render_trend(cr, page_w - 40, page_h - top - 30, t, &to, th);
		cairo_restore(cr);
		cairo_show_page(cr);

		// Second page: one snapshot laid out as on screen, the paperstrip
		// on the left and the tic, toc and full period waveforms stacked on
		// the right, with the waveform legend below them
		struct snapshot *snap = synthetic_snapshot();
		const double top2 = 40, block_h = 480, gap = 16;
		const double strip_w = 200;
		const double wave_x = 20 + strip_w + gap, wave_w = page_w - 20 - wave_x;
		const double legend_h = 16;
		const double wave_h = (block_h - legend_h - 2 * 8) / 3;

		// The report draws no rate guide (NAN): it is for the live display
		struct paperstrip_options po = {.tick_seconds = 10,
			.window_seconds = 60,
			.guide_rate = NAN,
			.now = snap->timestamp,
			.font = 8,
			.legend = 1};
		cairo_save(cr);
		cairo_translate(cr, 20, top2);
		render_paperstrip(cr, strip_w, block_h, snap, &po, th);
		cairo_restore(cr);

		for(int k = 0; k < 3; k++) {
			struct waveform_options wo = {.kind = k == 0 ? WAVEFORM_TIC
					: k == 1		     ? WAVEFORM_TOC
								     : WAVEFORM_PERIOD,
				.negative_span = NEGATIVE_SPAN,
				.font = 8};
			cairo_save(cr);
			cairo_translate(cr, wave_x, top2 + k * (wave_h + 8));
			render_waveform(cr, wave_w, wave_h, snap, &wo, th);
			cairo_restore(cr);
		}
		// The waveform legend (the text in the theme colour: a strip of the
		// background behind it, for the screen theme)
		double wy = top2 + 3 * wave_h + 2 * 8 + legend_h - 4;
		render_set_rgb(cr, th->background, 1);
		cairo_rectangle(cr, wave_x, wy - 11, wave_w, 15);
		cairo_fill(cr);
		render_waveform_legend(cr, th, wave_x + 6, wy, wave_w - 12, 8);
		cairo_show_page(cr);
	}
	cairo_destroy(cr);
	cairo_surface_finish(surface);
	CHECK(cairo_surface_status(surface) == CAIRO_STATUS_SUCCESS);
	cairo_surface_destroy(surface);
	printf("%s written\n", path);
	CHECK(report_preview(argc, argv, t, 0) == 0);
	CHECK(report_preview(argc, argv, t, 1) == 0);
	trend_free(t);
	return 0;
}

/* The whole report, as File > Export report writes it, with Markdown notes (including syntax
 * that is not supported, shown as written). Variant 1 is the same without the program icon, so
 * that the report draws its own logo; its file is deleted. */
static int report_preview(int argc, char **argv, struct trend *t, int variant)
{
	struct report_data d;
	memset(&d, 0, sizeof(d));
	project_metadata_init(&d.project);
	d.project.title = strdup("Revisi\xC3\xB3n Omega \xE2\x80\x9C"
				 "Seamaster\xE2\x80\x9D");
	d.project.project_reference = strdup("OT-2026/0142");
	d.project.watch_label = strdup("Omega 565");
	d.project.owner = strdup("Mar\xC3\xAD"
				 "a Garc\xC3\xAD"
				 "a");
	d.project.last_service_date = strdup("2019-05");
	d.project.notes = strdup(
		"# Estado inicial\n"
		"Reloj recibido **parado**. Cristal rayado, corona _floja_.\n"
		"Segunda l\xC3\xADnea del mismo p\xC3\xA1rrafo.\n"
		"\n"
		"## Trabajos\n"
		"- Desmontaje y limpieza\n"
		"- Cambio de *muelle real*\n"
		"- Lubricaci\xC3\xB3n con 9010 y 9415\n"
		"\n"
		"1. Primera prueba en 6 posiciones\n"
		"2. Ajuste de **error de batido**\n"
		"\n"
		"Literal: snake_case, 2 * 3 = 6, <etiqueta> & [enlace](https://example.com), `c\xC3\xB3"
		"digo`, ** sin cerrar\n"
		"#### Nivel 4 queda como texto\n");
	d.include_owner = 0;
	d.theme = argc > 2 && !strcmp(argv[2], "mono") ? RENDER_DOC_MONO : RENDER_DOC_COLOR;
	d.date = g_strdup("2026-11-25 18:40");
	d.paperstrip_tick_seconds = 10;
	d.paperstrip_window_seconds = 60;
	// The program icon, from the source tree (run from the source folder)
	d.logo = gdk_pixbuf_new_from_file("icons/256x256/apps/tg-timer.png", NULL);
	if(!d.logo)
		fprintf(stderr,
			"icons/256x256/apps/tg-timer.png not found: the report uses the drawn logo\n");
	else if(d.theme == RENDER_DOC_MONO) // as the export dialog does
		gdk_pixbuf_saturate_and_pixelate(d.logo, d.logo, 0, FALSE);
	if(variant) g_clear_object(&d.logo); // the report then draws its own logo
	// The workshop's letterhead, in the first report; the variant has none, so
	// that it shows the program's own header
	if(!variant) {
		d.letterhead.company = g_strdup("Relojer\xC3\xAD"
						"a Ejemplo S.L.");
		d.letterhead.watchmaker = g_strdup("Ana P\xC3\xA9rez");
		d.letterhead.address = g_strdup("Calle Mayor 12, local 3\n28013 Madrid");
		d.letterhead.phone = g_strdup("+34 910 000 000");
		d.letterhead.email = g_strdup("taller@example.com");
		d.letterhead.tax_id = g_strdup("B00000000");
		// A wide logo: the program icon twice, side by side
		if(d.logo) {
			int s = gdk_pixbuf_get_width(d.logo);
			GdkPixbuf *wide = gdk_pixbuf_new(GDK_COLORSPACE_RGB, TRUE, 8, 2 * s, s);
			gdk_pixbuf_fill(wide, 0);
			gdk_pixbuf_copy_area(d.logo, 0, 0, s, s, wide, 0, 0);
			gdk_pixbuf_copy_area(d.logo, 0, 0, s, s, wide, s, 0);
			d.letterhead.logo = wide;
		}
	}
	d.summary = 1;
	d.notes = 1;
	d.positional = 1;
	// Run 1, closed, with two snapshots: its final state is left out, as the
	// dialog does by default for a run with snapshots
	const int64_t t0 = 1795620000; // 2026-11-25 16:20 in Madrid (15:20 UTC)
	d.runs = g_new0(struct report_run, 3);
	d.run_count = 2;
	struct report_run *r1 = &d.runs[0];
	r1->number = 1;
	r1->name = g_strdup("antes del ajuste");
	r1->start = t0;
	r1->end = t0 + 5400;
	r1->trend = trend_clone(t);
	r1->show_trends = 1;
	r1->show_pages = 1;
	r1->state = (struct report_measurement){preview_snapshot(POS_DU, t0 + 5400, 1, 1, 0),
		g_strdup("Tramo 1: estado final"), NEGATIVE_SPAN};
	r1->state.snapshot->run_start = r1->start;
	r1->state.snapshot->notes = strdup("Notas del **tramo 1**: esfera arriba y luego abajo.");
	r1->show_state = 0;
	r1->snapshots = g_new0(struct report_measurement, 3);
	r1->snapshot_count = 2;
	r1->snapshots_taken = 2;
	r1->snapshots[0] = (struct report_measurement){
		preview_snapshot(POS_DU, t0 + 1800, 0, 1, 1), g_strdup("1.1 (DU)"), NEGATIVE_SPAN};
	r1->snapshots[0].snapshot->notes =
		strdup("Tras el ajuste.\n\n- Amplitud **estable**\n- Sin ruidos _an\xC3\xB3malos_");
	r1->snapshots[1] = (struct report_measurement){preview_snapshot(POS_DD, t0 + 4800, 0, 1, 2),
		g_strdup("1.2 esfera abajo (DD)"), NEGATIVE_SPAN};
	// Run 2, being recorded: no snapshots, so its state is shown
	struct report_run *r2 = &d.runs[1];
	r2->number = 2;
	r2->in_progress = 1;
	r2->start = t0 + 7200;
	r2->end = 1795628400; // the export, 2026-11-25 18:40
	r2->trend = trend_clone(t);
	r2->show_trends = 1;
	r2->show_pages = 1;
	r2->state = (struct report_measurement){preview_snapshot(POS_CU, r2->end, 1, 2, 0),
		g_strdup("Tramo 2 (en curso): estado al exportar"), NEGATIVE_SPAN};
	r2->state.snapshot->run_start = r2->start;
	r2->show_state = 1;
	// A snapshot of an older file, without a run
	d.others = g_new0(struct report_measurement, 2);
	d.other_count = 1;
	d.others[0] = (struct report_measurement){
		preview_snapshot(POS_NONE, 0, 0, 0, 0), g_strdup("Omega 565"), NEGATIVE_SPAN};
	const char *report_path = variant ? "report-no-logo-preview.pdf" : "report-preview.pdf";
	CHECK(report_write_pdf(report_path, &d) == 0);
	// Counted without the graphs: the same pages as drawn with them
	{
		cairo_surface_t *rec = cairo_recording_surface_create(CAIRO_CONTENT_COLOR_ALPHA, NULL);
		cairo_t *rc = cairo_create(rec);
		int drawn = report_render(rc, &d, 0);
		cairo_destroy(rc);
		cairo_surface_destroy(rec);
		CHECK(report_count_pages(&d) == drawn);
	}
	printf("%s written\n", report_path);
	if(variant) g_remove(report_path);
	report_data_free(&d); // the copies: see snapshot_destroy() above
	return 0;
}
