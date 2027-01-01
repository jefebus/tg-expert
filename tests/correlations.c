#include <assert.h>

#include "../src/ui/render/correlations.c"

#define PLOT_SIZE 200
#define PLOT_REPEATS 500

static cairo_surface_t *plot_of(struct trend_sample *samples, int count)
{
	struct trend t = {0};
	t.samples = samples;
	t.count = count;
	struct correlation_options o = {
		.kind = CORRELATION_BE_RATE, .position = -1, .t0 = 0, .t1 = 1e6, .font = 10};
	cairo_surface_t *surface =
		cairo_image_surface_create(CAIRO_FORMAT_ARGB32, PLOT_SIZE, PLOT_SIZE);
	cairo_t *cr = cairo_create(surface);
	render_correlation(cr, PLOT_SIZE, PLOT_SIZE, &t, &o, render_theme_get(RENDER_SCREEN));
	cairo_destroy(cr);
	cairo_surface_flush(surface);
	return surface;
}

/* Readings on the same spot are drawn once, with the newest on top: the graph is the
 * same as with only the last reading of each position */
static void repeated_points(void)
{
	static struct trend_sample many[3 * PLOT_REPEATS];
	const struct trend_sample spots[3] = {{.rate = 1, .amp = 250, .be = .50f, .position = POS_DU},
		{.rate = 1, .amp = 250, .be = .51f, .position = POS_DD},
		{.rate = -1, .amp = 250, .be = .2f, .position = POS_CR}};
	for(int i = 0; i < 3 * PLOT_REPEATS; i++) {
		many[i] = spots[i % 3];
		many[i].t = 2 * i;
	}
	cairo_surface_t *all = plot_of(many, 3 * PLOT_REPEATS);
	cairo_surface_t *last = plot_of(many + 3 * PLOT_REPEATS - 3, 3);
	cairo_surface_t *first_two = plot_of(many, 2);
	size_t bytes = (size_t)cairo_image_surface_get_stride(all) * PLOT_SIZE;
	assert(!memcmp(cairo_image_surface_get_data(all), cairo_image_surface_get_data(last), bytes));
	assert(memcmp(cairo_image_surface_get_data(all), cairo_image_surface_get_data(first_two),
		bytes));
	cairo_surface_destroy(all);
	cairo_surface_destroy(last);
	cairo_surface_destroy(first_two);
}

/* The page is drawn again with a new reading, not with every analysis cycle */
static void redraw_on_change(void)
{
	struct trend_sample samples[3] = {{.t = 0}, {.t = 2}, {.t = 4}};
	struct trend t = {0};
	t.samples = samples;
	t.count = 2;
	t.frozen = 1;
	t.end_us = 2500000;
	static struct output_panel op;
	op.trend = &t;
	assert(correlations_changed(&op));
	assert(!correlations_changed(&op));
	t.count = 3;
	assert(correlations_changed(&op));
	assert(!correlations_changed(&op));
	// Time goes by without readings: only a span moves
	t.end_us = 8500000;
	assert(!correlations_changed(&op));
	op.trend_span_s = 60;
	assert(correlations_changed(&op));
	assert(!correlations_changed(&op));
	t.end_us = 10500000;
	assert(correlations_changed(&op));
	// Started over
	t.start_us = 1;
	assert(correlations_changed(&op));
	op.trend = NULL;
	assert(correlations_changed(&op));
	assert(!correlations_changed(&op));
}

int main(void)
{
	static const double rate_ranges[] = {2, 5, 10, 20, 50, 100, 200, 500, 1000};
	static const double be_ranges[] = {1, 2, 5, 10, 20, 50, 100};
	for(size_t i = 0; i < sizeof(rate_ranges) / sizeof(rate_ranges[0]); i++) {
		double step = rate_ranges[i] / 2;
		int divisions = axis_subdivisions(step, 1);
		assert(divisions >= 5 && divisions <= 10);
		assert(fabs(step * 10 / divisions - round(step * 10 / divisions)) < 1e-9);
	}
	for(size_t i = 0; i < sizeof(be_ranges) / sizeof(be_ranges[0]); i++) {
		double step = be_ranges[i] / 2;
		int divisions = axis_subdivisions(step, 2);
		assert(divisions >= 5 && divisions <= 10);
		assert(fabs(step * 100 / divisions - round(step * 100 / divisions)) < 1e-9);
	}
	assert(axis_subdivisions(120, 1) == 6);
	assert(axis_subdivisions(60, 1) == 6);
	assert(axis_subdivisions(75, 1) == 5);
	assert(axis_subdivisions(150, 1) == 5);

	cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 121, 121);
	cairo_t *cr = cairo_create(surface);
	cairo_set_antialias(cr, CAIRO_ANTIALIAS_NONE);
	struct correlation_plot grid = {0};
	grid.xmin = 120;
	grid.xmax = 360;
	grid.ymin = -20;
	grid.ymax = 20;
	grid.width = grid.height = 120;
	draw_axis_grid(cr, &grid, CORRELATION_AMP_RATE, render_theme_get(RENDER_SCREEN));
	cairo_surface_flush(surface);
	unsigned char *pixels = cairo_image_surface_get_data(surface);
	int stride = cairo_image_surface_get_stride(surface);
	assert(pixels[stride * 1 + 9 * 4 + 3] != 0);
	assert(pixels[stride * 4 + 9 * 4 + 3] == 0);
	assert(pixels[stride * 4 + 59 * 4 + 3] != 0);
	assert(pixels[stride * 5 + 1 * 4 + 3] != 0);
	assert(pixels[stride * 5 + 4 * 4 + 3] == 0);
	cairo_destroy(cr);
	cairo_surface_destroy(surface);

	// Named fields: the test must not break when trend_sample gets a new one
	struct trend_sample samples[] = {
		{.t = 0, .rate = 10, .amp = 180, .be = 0, .position = POS_DU},
		{.t = 2, .rate = 10, .amp = 220, .be = 0, .position = POS_DU},
		{.t = 4, .rate = -20, .amp = 260, .be = 1, .position = POS_DD},
		{.t = 6, .rate = -20, .amp = 300, .be = 1, .position = POS_DD},
		{.t = 8, .rate = 5, .amp = 200, .be = 2, .position = POS_NONE},
		{.t = 10, .rate = 0, .amp = 0, .be = 0, .position = POS_NONE}};
	struct trend trend = {0};
	trend.samples = samples;
	trend.count = sizeof(samples) / sizeof(samples[0]);

	double x, y;
	assert(correlation_values(&samples[5], CORRELATION_BE_RATE, &x, &y));
	assert(x == 0 && y == 0);
	assert(!correlation_values(&samples[5], CORRELATION_AMP_RATE, &x, &y));
	assert(!correlation_values(&samples[5], CORRELATION_BE_AMP, &x, &y));
	assert(correlation_values(&samples[0], CORRELATION_AMP_RATE, &x, &y));
	assert(x == 180 && y == 10);
	assert(correlation_values(&samples[1], CORRELATION_AMP_RATE, &x, &y));
	assert(x == 220 && y == 10);
	assert(correlation_values(&samples[2], CORRELATION_AMP_RATE, &x, &y));
	assert(x == 260 && y == -20);
	assert(correlation_values(&samples[3], CORRELATION_AMP_RATE, &x, &y));
	assert(x == 300 && y == -20);

	struct correlation_plot plot;
	correlation_measure(&plot, &trend, CORRELATION_AMP_RATE, -1, 0, 10);
	assert(plot.valid == 5 && plot.selected == 5);
	correlation_measure(&plot, &trend, CORRELATION_AMP_RATE, POS_DU, 0, 10);
	assert(plot.valid == 5 && plot.selected == 2);
	correlation_measure(&plot, &trend, CORRELATION_BE_RATE, POS_NONE, 0, 10);
	assert(plot.valid == 6 && plot.selected == 2);
	correlation_measure(&plot, &trend, CORRELATION_AMP_RATE, POS_NONE, 0, 10);
	assert(plot.valid == 5 && plot.selected == 1);
	correlation_measure(&plot, &trend, CORRELATION_AMP_RATE, POS_CU, 0, 10);
	assert(plot.valid == 5 && plot.selected == 0);
	correlation_measure(&plot, &trend, CORRELATION_BE_RATE, -1, 8, 10);
	assert(plot.valid == 2 && plot.selected == 2);

	struct correlation_options o = {0};
	o.t0 = 0;
	o.t1 = 10;
	o.kind = CORRELATION_AMP_RATE;
	correlation_ranges(&plot, &trend, &o);
	assert(plot.xmin == 120 && plot.xmax == 360);
	assert(plot.ymin == -20 && plot.ymax == 20);
	o.kind = CORRELATION_BE_AMP;
	correlation_ranges(&plot, &trend, &o);
	assert(plot.xmin == 0 && plot.xmax == 2);
	assert(plot.ymin == 120 && plot.ymax == 360);

	o.rate_range = 10;
	o.kind = CORRELATION_AMP_RATE;
	correlation_ranges(&plot, &trend, &o);
	assert(plot.ymin == -10 && plot.ymax == 10);
	plot.left = 20;
	plot.top = 30;
	plot.width = 100;
	plot.height = 100;
	// A reading beyond the scales is not drawn (not put on the border)
	x = y = -1;
	assert(!correlation_point(&plot, 400, -20, &x, &y));
	assert(x == -1 && y == -1);
	assert(correlation_point(&plot, 360, -10, &x, &y));
	assert(x == 120 && y == 130);
	// Font 10 gives the margins of the screen
	correlation_geometry(&plot, 400, 300, 10);
	assert(plot.width == 228 && plot.height == 228);
	correlation_geometry(&plot, 300, 400, 10);
	assert(plot.width == 227 && plot.height == 227);

	samples[2].settling = 1;
	samples[2].rate = -200;
	samples[2].amp = 90;
	samples[2].be = 50;
	assert(!correlation_values(&samples[2], CORRELATION_AMP_RATE, &x, &y));
	assert(!correlation_values(&samples[2], CORRELATION_BE_RATE, &x, &y));
	assert(!correlation_values(&samples[2], CORRELATION_BE_AMP, &x, &y));
	correlation_measure(&plot, &trend, CORRELATION_BE_RATE, POS_DD, 0, 10);
	assert(plot.valid == 5 && plot.selected == 1);
	o.rate_range = 0;
	o.kind = CORRELATION_BE_AMP;
	correlation_ranges(&plot, &trend, &o);
	assert(plot.xmin == 0 && plot.xmax == 50 && plot.ymin == 60);
	o.kind = CORRELATION_AMP_RATE;
	o.t0 = 8;
	correlation_ranges(&plot, &trend, &o);
	assert(plot.xmin == 60 && plot.ymin == -5 && plot.ymax == 5);

	samples[4].position = -1;
	assert(sample_position(&samples[4]) == POS_NONE);
	samples[5].be = NAN;
	assert(!correlation_values(&samples[5], CORRELATION_BE_RATE, &x, &y));

	struct trend *legacy = trend_new();
	assert(legacy);
	legacy->bph = 21600;
	legacy->la = 52;
	legacy->nominal_sr = 44100;
	float times[] = {0, 2};
	float rates[] = {0, -5};
	float amplitudes[] = {0, 200};
	float beat_errors[] = {0, .5};
	struct trend_readings readings = {2, times, rates, amplitudes, beat_errors, NULL, NULL};
	assert(!trend_set_samples(legacy, &readings, 2));
	assert(legacy->samples[0].position == POS_NONE);
	assert(legacy->samples[1].position == POS_NONE);
	readings.amp = NULL;
	assert(!trend_set_samples(legacy, &readings, 2));
	assert(legacy->samples[0].amp == 0 && legacy->samples[1].amp == 0);
	correlation_measure(&plot, legacy, CORRELATION_BE_RATE, POS_NONE, 0, 2);
	assert(plot.selected == 2);
	correlation_measure(&plot, legacy, CORRELATION_AMP_RATE, POS_NONE, 0, 2);
	assert(plot.valid == 0);
	trend_free(legacy);

	repeated_points();
	redraw_on_change();
	return 0;
}
