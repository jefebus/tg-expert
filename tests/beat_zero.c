/* The 0 ms of the tic and toc graphs (src/core/beat_zero.c): it stays in the same place of
 * the sound when the analysis takes another peak as its reference, it is the mean of the
 * falls, and both scales start at it (src/ui/render/waveform_render.c). */
#include "../src/tg.h"

#define CHECK(X)                                                                      \
	do {                                                                          \
		if(!(X)) {                                                            \
			fprintf(stderr, "%s, line %d: %s\n", __FILE__, __LINE__, #X); \
			exit(1);                                                      \
		}                                                                     \
	} while(0)

#define RATE 44100
#define PERIOD 14700.4 // 21600 bph
#define SIZE 14701
#define MS (RATE / 1000.)

static float waveform[SIZE];
static struct processing_buffers pb;
static unsigned seed = 1;

static double noise(void) // -1 to 1
{
	seed = seed * 1103515245u + 12345u;
	return ((seed >> 16) & 0x7fff) / 16384.0 - 1;
}

static void add_peak(double at, double level)
{
	for(int i = 0; i < 200; i++) {
		int j = (int)fmod(at + i + 2 * PERIOD, PERIOD);
		waveform[j] += (float)(level * exp(-i / 25.));
	}
}

/* An analysis of a watch whose falls are at tic and toc. The last block of each beat has a
 * second peak 1 ms later, as high as the first but for the noise; the reference is the
 * second one if late. The fall is detected fall_error ms after the real one. */
static void analyse(double tic, double toc, int late, double fall_error)
{
	double beats[2] = {tic, toc};
	for(int i = 0; i < SIZE; i++)
		waveform[i] = (float)(0.01 * noise());
	for(int k = 0; k < 2; k++) {
		add_peak(beats[k] - 11.4 * MS, 0.2 + 0.02 * noise());
		add_peak(beats[k] - 8 * MS, 0.4 + 0.02 * noise());
		add_peak(beats[k], 1 + 0.05 * noise());
		add_peak(beats[k] + 1 * MS, 0.7 + 0.05 * noise());
	}
	double reference = late ? MS : 0;
	pb.sample_rate = RATE;
	pb.sample_count = SIZE;
	pb.period = PERIOD;
	pb.waveform = waveform;
	pb.waveform_max = 1.5;
	pb.tic = (int)lround(tic + reference);
	pb.toc = (int)lround(toc + reference);
	pb.tic_fall_offset = pb.tic - tic - fall_error * MS;
	pb.toc_fall_offset = pb.toc - toc - fall_error * MS;
	pb.tic_pulse = pb.tic - tic + 11.4 * MS;
	pb.toc_pulse = pb.toc - toc + 11.4 * MS;
}

/* The zero of the tic and of the toc, in ms after the real fall */
static double tic_error(double tic)
{
	return (pb.tic - pb.tic_zero - tic) / MS;
}

static double toc_error(double toc)
{
	return (pb.toc - pb.toc_zero - toc) / MS;
}

static void test_reference_jumps(void)
{
	static struct beat_zero z;
	for(int i = 0; i < 100; i++) {
		// Anywhere in the period, also across its end
		double tic = fmod(137.3 * i, PERIOD / 2);
		double toc = tic + PERIOD / 2 + 20;
		analyse(tic, toc, i % 3 == 1, 0);
		beat_zero_update(&z, &pb, 52);
		CHECK(pb.zero_set);
		CHECK(fabs(tic_error(tic)) < 0.05 && fabs(toc_error(toc)) < 0.05);
	}
	CHECK(z.tic.falls == 100 && z.toc.falls == 100);
}

static void test_mean_of_falls(void)
{
	static struct beat_zero z;
	double sum = 0;
	for(int i = 0; i < 60; i++) {
		double error = i % 4 == 3 ? 1 : 0; // one in four takes the second peak
		sum += error;
		analyse(3000, 10350, i & 1, error);
		beat_zero_update(&z, &pb, 52);
		CHECK(fabs(tic_error(3000) - sum / (i + 1)) < 0.06);
		CHECK(fabs(toc_error(10350) - sum / (i + 1)) < 0.06);
	}

	/* Without an amplitude there is no fall: the zero stays, and nothing is added */
	analyse(3000, 10350, 1, 0);
	pb.tic_pulse = pb.toc_pulse = -1;
	pb.tic_fall_offset = pb.toc_fall_offset = 0;
	beat_zero_update(&z, &pb, 52);
	CHECK(pb.zero_set && z.tic.falls == 60);
	CHECK(fabs(tic_error(3000) - 0.25) < 0.06);
}

static void test_start_over(void)
{
	static struct beat_zero z;
	analyse(3000, 10350, 0, 0);
	pb.tic_pulse = pb.toc_pulse = -1;
	beat_zero_update(&z, &pb, 52);
	CHECK(!pb.zero_set && z.tic.sounds == 1); // no fall yet

	analyse(3000, 10350, 0, 0);
	beat_zero_update(&z, &pb, 52);
	CHECK(pb.zero_set && z.tic.sounds == 2 && z.tic.falls == 1);
	beat_zero_update(&z, &pb, 50); // another lift angle
	CHECK(pb.zero_set && z.tic.sounds == 1);
	pb.period = PERIOD * 0.98; // another beat rate
	beat_zero_update(&z, &pb, 50);
	CHECK(z.tic.sounds == 1);

	/* Another sound is not added to the mean; if it stays, it starts a new one */
	analyse(3000, 10350, 0, 0);
	beat_zero_update(&z, &pb, 50);
	int others = 0;
	do {
		for(int i = 0; i < SIZE; i++)
			waveform[i] = (float)noise();
		beat_zero_update(&z, &pb, 50);
		others++;
	} while(z.mismatches && others < 100);
	CHECK(others == 21 && z.tic.sounds == 1);

	memset(waveform, 0, sizeof(waveform)); // silence: nothing to average
	beat_zero_reset(&z);
	CHECK(!z.tic.sounds && !z.sample_rate);
	beat_zero_update(&z, &pb, 50);
	CHECK(!z.tic.sounds);
}

/* A short loss of the beat keeps the mean; a longer one may be a change of watch */
static void test_signal_lost(void)
{
	static struct beat_zero z;
	analyse(3000, 10350, 0, 0);
	pb.timestamp = 100 * RATE;
	beat_zero_update(&z, &pb, 52);
	pb.timestamp += 4 * RATE;
	beat_zero_update(&z, &pb, 52);
	CHECK(z.tic.sounds == 2);
	pb.timestamp -= RATE; // a Trend reading, a little in the past
	beat_zero_update(&z, &pb, 52);
	CHECK(z.tic.sounds == 3 && z.timestamp == 104 * RATE);
	pb.timestamp = 110 * RATE;
	beat_zero_update(&z, &pb, 52);
	CHECK(z.tic.sounds == 1 && pb.zero_set);
	pb.timestamp = 0;
}

/* The colour of the scales and of the line of the fall, at the top and at the bottom */
static void draw(struct snapshot *s, uint32_t *top, uint32_t *bottom)
{
	cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 700, 200);
	cairo_t *c = cairo_create(surface);
	struct waveform_options o = {.kind = WAVEFORM_TIC, .font = 12, .negative_span = 25};
	render_waveform(c, 700, 200, s, &o, render_theme_get(RENDER_SCREEN));
	cairo_destroy(c);
	cairo_surface_flush(surface);
	const unsigned char *data = cairo_image_surface_get_data(surface);
	int stride = cairo_image_surface_get_stride(surface);
	memcpy(top, data + 30 * stride, 480 * sizeof(*top)); // to the left of the fall
	memcpy(bottom, data + 198 * stride, 480 * sizeof(*bottom));
	cairo_surface_destroy(surface);
}

static void test_scales_stay(void)
{
	struct snapshot s = {.pb = &pb, .sample_rate = RATE, .nominal_sr = RATE, .la = 52, .guessed_bph = 21600};
	uint32_t top[480], bottom[480], top2[480], bottom2[480];
	analyse(3000, 10350, 0, 0);
	memset(waveform, 0, sizeof(waveform)); // only the scales and the lines
	pb.tic_pulse = 11.4 * MS;
	pb.zero_set = 1;
	pb.tic_zero = pb.tic_fall_offset = 0;
	draw(&s, top, bottom);

	/* Another reference, 1 ms later: the same picture */
	pb.tic += 44;
	pb.tic_zero = pb.tic_fall_offset = 44;
	pb.tic_pulse += 44;
	draw(&s, top2, bottom2);
	CHECK(!memcmp(top, top2, sizeof(top)) && !memcmp(bottom, bottom2, sizeof(bottom)));

	/* Another fall: its line moves, the scales do not */
	pb.tic_fall_offset = 0;
	draw(&s, top2, bottom2);
	CHECK(!memcmp(top, top2, sizeof(top)) && !memcmp(bottom, bottom2, sizeof(bottom)));

	/* Without a zero, as in older files, the amplitude scale follows the fall */
	pb.zero_set = 0;
	pb.tic_fall_offset = 44;
	draw(&s, top, bottom);
	pb.tic_fall_offset = 0;
	draw(&s, top2, bottom2);
	CHECK(memcmp(top, top2, sizeof(top)));
}

int main(void)
{
	test_reference_jumps();
	test_mean_of_falls();
	test_start_over();
	test_signal_lost();
	test_scales_stay();
	printf("All passed\n");
	return 0;
}
