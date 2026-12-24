#include <assert.h>
#include <math.h>

#include "../src/core/algo.c"

double algorithm_parameters[ALG_COUNT];

static int by_value(const void *a, const void *b)
{
	const float x = *(const float *)a, y = *(const float *)b;
	return (x > y) - (x < y);
}

/* quickselect() leaves the median in its place, with the higher values before it, in lists
 * like the ones it gets: smooth hills, which made it slow, sorted, equal and random ones */
static void test_quickselect(void)
{
	enum {
		MOST = 2001
	};
	static float x[MOST], sorted[MOST];
	unsigned seed = 1;
	const int sizes[] = {1, 2, 3, 64, 65, 66, 400, MOST};
	for(unsigned s = 0; s < G_N_ELEMENTS(sizes); s++)
		for(int shape = 0; shape < 5; shape++) {
			const int n = sizes[s], k = n / 2;
			for(int i = 0; i < n; i++) {
				const double t = (i - .4 * n) / n;
				seed = seed * 1103515245u + 12345u;
				x[i] = shape == 0    ? (float)exp(-20 * t * t)
					: shape == 1 ? (float)i
					: shape == 2 ? (float)-i
					: shape == 3 ? 1
						     : (float)(seed >> 16 & 0xff);
			}
			memcpy(sorted, x, n * sizeof(float));
			qsort(sorted, n, sizeof(float), by_value);
			quickselect(x, n, k);
			assert(x[k] == sorted[n - 1 - k]);
			for(int i = 0; i < n; i++)
				assert(i < k ? x[i] >= x[k] : x[i] <= x[k]);
		}
}

/* The means of several phase positions at once are the ones of tmean() */
static void test_lanes(void)
{
	enum {
		MOST = 80
	};
	static float lists[MOST][TMEAN_LANES];
	unsigned seed = 1;
	const int trims[] = {0, 20, 30, 100};
	for(unsigned t = 0; t < G_N_ELEMENTS(trims); t++)
		for(int n = 2; n <= MOST; n++) {
			algorithm_parameters[ALG_TRIM] = trims[t];
			float one[MOST], means[TMEAN_LANES], expected[TMEAN_LANES];
			for(int lane = 0; lane < TMEAN_LANES; lane++) {
				for(int i = 0; i < n; i++) {
					seed = seed * 1103515245u + 12345u;
					one[i] = lists[i][lane] = (seed >> 16 & 0xff) / 256.f;
				}
				expected[lane] = tmean(one, n);
			}
			tmean_lanes(lists, n, means);
			for(int lane = 0; lane < TMEAN_LANES; lane++)
				assert(fabsf(means[lane] - expected[lane]) < 1e-6);
		}
}

static void test_round_index(void)
{
	for(int i = 0; i < 4000; i++)
		assert(round_index(i / 8.) == (int)round(i / 8.));
	assert(round_index(705599.5) == 705600);
	assert(round_index(705599.4999) == 705599);
}

/* The autocorrelation is right in all the lags used, although its FFT has fewer zeros than
 * samples in the longer windows */
static void test_autocorrelation(int seconds, int lags)
{
	struct processing_buffers b = {.sample_rate = 600, .sample_count = 600 * seconds};
	algorithm_parameters[ALG_FILTER] = 100;
	algorithm_parameters[ALG_TAPER] = 1;
	setup_buffers(&b);
	assert(correlation_lags(&b) == lags);
	unsigned seed = 1;
	for(int i = 0; i < b.sample_count; i++) {
		seed = seed * 1103515245u + 12345u;
		b.samples[i] = (seed >> 16 & 0xff) / 256.f + (i % 100 < 10);
	}
	prepare_data(&b, 0);
	const double scale = correlation_length(&b);
	double zero = 0;
	for(int i = 0; i < b.sample_count; i++)
		zero += b.samples[i] * b.samples[i];
	for(int lag = 0; lag<lags; lag += lag> lags - 20 ? 1 : 7) {
		double sum = 0;
		for(int i = 0; i + lag < b.sample_count; i++)
			sum += b.samples[i] * b.samples[i + lag];
		assert(fabs(b.samples_sc[lag] / scale - sum) < 1e-5 * zero);
	}
	pb_destroy(&b);
}

/* The folded waveform: the trimmed mean of the samples of each phase, computed here one
 * by one, whatever the rounding of the period and the last period cut short */
static void test_folding(double period)
{
	struct processing_buffers p = {.sample_rate = 600, .sample_count = 2400};
	algorithm_parameters[ALG_TRIM] = 20;
	setup_buffers(&p);
	unsigned seed = 1;
	for(int i = 0; i < p.sample_count; i++) {
		seed = seed * 1103515245u + 12345u;
		p.samples[i] = (seed >> 16 & 0xff) / 256.f;
	}
	compute_phase(&p, period);
	for(int i = 0; i < period; i++) {
		float sum = 0;
		int j = 0;
		for(; round(i + j * period) < p.sample_count; j++)
			sum += p.samples[(int)round(i + j * period)];
		assert(fabsf(p.waveform[i] - sum / j) < 1e-6);
	}
	compute_waveform(&p, period);
	double base = 0;
	for(int i = 0; i < period; i++) {
		const double k = fmod(i + p.phase, period);
		float bin[100];
		int j = 0;
		for(; round(k + j * period) < p.sample_count; j++)
			bin[j] = p.samples[(int)round(k + j * period)];
		const double mean = tmean(bin, j);
		if(!i) base = mean - p.waveform[0]; // the median level taken from all of them
		assert(fabs(p.waveform[i] + base - mean) < 1e-6);
	}
	pb_destroy(&p);
}

int main(void)
{
	test_quickselect();
	test_lanes();
	test_round_index();
	test_autocorrelation(2, 1200);
	test_autocorrelation(3, 1200);
	test_autocorrelation(4, 1600);
	test_folding(150);
	test_folding(150.3);
	test_folding(151.5);
	test_folding(137.77);

	algorithm_parameters[ALG_TRIM] = 30;
	float one[] = {7};
	float two[] = {7, 3};
	float six[] = {1, 2, 3, 4, 5, 6};
	float eleven[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
	assert(tmean(one, 1) == 7);
	assert(tmean(two, 2) == 3);
	assert(tmean(six, 6) == 2.5f);
	assert(tmean(eleven, 11) == 4);

	algorithm_parameters[ALG_TRIM] = 100;
	float short_bin[] = {4, 2, 1};
	assert(tmean(short_bin, 3) == 1);

	float waveform[400] = {0};
	waveform[110] = 5;
	struct processing_buffers p = {0};
	p.sample_rate = 1000;
	p.period = 200;
	p.waveform = waveform;
	p.tic = 50;
	p.toc = 150;
	algorithm_parameters[ALG_AMP_SMOOTH] = 1;
	algorithm_parameters[ALG_AMP_SMOOTH_STRENGTH] = 100;
	algorithm_parameters[ALG_AMP_FALL_THRESHOLD] = 20;
	algorithm_parameters[ALG_AMP_NOISE] = 1.4;
	algorithm_parameters[ALG_AMP_LIMIT] = 20;
	algorithm_parameters[ALG_AMP_STEP] = 1.4;
	algorithm_parameters[ALG_AMP_INITIAL] = 0;
	compute_amplitude(&p, 52);
	assert(p.amp < 0);
	assert(p.detection_status != DETECTION_STATUS_OK);
	algorithm_parameters[ALG_AMP_INITIAL] = 1;
	algorithm_parameters[ALG_AMP_STEP] = 1;
	compute_amplitude(&p, 52);
	assert(p.amp < 0);
	assert(p.detection_status != DETECTION_STATUS_OK);

	float low_waveform[2000] = {0};
	for(int i = 0; i < 10; i++) {
		low_waveform[125 + i] = i + 1;
		low_waveform[625 + i] = i + 1;
	}
	low_waveform[247] = low_waveform[747] = 6;
	low_waveform[248] = low_waveform[748] = 16;
	low_waveform[249] = low_waveform[749] = 10;
	low_waveform[250] = low_waveform[750] = 20;
	p.waveform = low_waveform;
	p.period = 1000;
	p.tic = 250;
	p.toc = 750;
	algorithm_parameters[ALG_AMP_MIN] = 100;
	algorithm_parameters[ALG_AMP_DIFFERENCE] = 100;
	compute_amplitude(&p, 52);
	assert(p.amp < 0);
	assert(p.detection_status == DETECTION_STATUS_AMPLITUDE_TOO_LOW);
	algorithm_parameters[ALG_AMP_MIN] = 60;
	compute_amplitude(&p, 52);
	assert(p.amp > 0);
	assert(p.detection_status == DETECTION_STATUS_OK);
	/* compute_amplitude() keeps the smoothed waveform; pb_destroy() frees it */
	g_free(p.smooth_waveform);
	return 0;
}
