/*
    tg
    Copyright (C) 2015 Marcello Mamino

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 2 as
    published by the Free Software Foundation.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License along
    with this program; if not, write to the Free Software Foundation, Inc.,
    51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
*/

#include "tg.h"
#include <float.h>

/**
 * @brief Coefficients of a second-order IIR biquad.
 *
 * The same representation is used by the high-pass stage that isolates the
 * short escapement shocks and by the low-pass stage that extracts the acoustic
 * envelope. The recursive filter state is local to run_filter().
 */
struct filter {
	double a0, a1, a2, b1, b2;
};

/**
 * @brief One located acoustic tic or toc event.
 *
 * The sample position locates the event inside the current audio buffer. The
 * tic/toc flag preserves the pallet direction so alternating beats can be
 * displayed, timed, and corrected independently.
 */
struct detected_event {
	int pos;
	unsigned char tictoc;
};

/**
 * @brief Compare two detected acoustic events by their sample position.
 *
 * Sorting the merged event list chronologically preserves the alternating tic/toc sequence
 * used by the trace.
 *
 * @param a Pointer to the first detected_event.
 * @param b Pointer to the second detected_event.
 * @return A negative value if a precedes b, zero if both positions are equal, or a positive value otherwise.
 */
static int detected_event_cmp(const void *a, const void *b)
{
	int x = ((const struct detected_event *)a)->pos;
	int y = ((const struct detected_event *)b)->pos;
	return x < y ? -1 : x > y ? 1
				  : 0;
}

/**
 * @brief Configure a second-order Butterworth high-pass filter.
 *
 * The high-pass stage suppresses slow case movement, handling noise, and baseline drift while
 * retaining the short unlocking, impulse, locking, and banking transients.
 *
 * @param f Filter coefficient structure to initialize.
 * @param freq Cutoff frequency normalized to the audio sample rate.
 */
static void make_hp(struct filter *f, double freq)
{
	double K = tan(M_PI * freq);
	double norm = 1 / (1 + K * sqrt(2) + K * K);
	f->a0 = 1 * norm;
	f->a1 = -2 * f->a0;
	f->a2 = f->a0;
	f->b1 = 2 * (K * K - 1) * norm;
	f->b2 = (1 - K * sqrt(2) + K * K) * norm;
}

/**
 * @brief Configure a second-order Butterworth low-pass filter.
 *
 * After full-wave rectification, the low-pass stage extracts the slowly varying acoustic
 * envelope of each tic and toc.
 *
 * @param f Filter coefficient structure to initialize.
 * @param freq Cutoff frequency normalized to the audio sample rate.
 */
static void make_lp(struct filter *f, double freq)
{
	double K = tan(M_PI * freq);
	double norm = 1 / (1 + K * sqrt(2) + K * K);
	f->a0 = K * K * norm;
	f->a1 = 2 * f->a0;
	f->a2 = f->a0;
	f->b1 = 2 * (K * K - 1) * norm;
	f->b2 = (1 - K * sqrt(2) + K * K) * norm;
}

/**
 * @brief Apply one recursive biquad to a sample buffer.
 *
 * The direct-form state variables implement the configured high-pass or low-pass response
 * without changing sample timing.
 *
 * @param f Filter coefficients.
 * @param buff Audio samples processed in place.
 * @param size Number of samples to process.
 */
static void run_filter(struct filter *f, float *buff, int size)
{
	int i;
	double z1 = 0, z2 = 0;
	for(i = 0; i < size; i++) {
		double in = buff[i];
		double out = in * f->a0 + z1;
		z1 = in * f->a1 + z2 - f->b1 * out;
		z2 = in * f->a2 - f->b2 * out;
		buff[i] = out;
	}
}

static volatile gint trace_enabled;

void algorithm_trace_enable(int enabled)
{
	g_atomic_int_set(&trace_enabled, enabled != 0);
}

int algorithm_trace_enabled(void)
{
	return g_atomic_int_get(&trace_enabled);
}

static size_t trace_size(const struct algorithm_trace *trace)
{
	return sizeof(*trace) +
		((size_t)TRACE_STAGE_COUNT * trace->count + trace->sample_rate) * sizeof(float);
}

static void trace_begin(struct processing_buffers *p, int light)
{
	g_free(p->trace);
	p->trace = NULL;
	g_clear_pointer(&p->debug, g_free);
	p->trace_failed = 0;
	if(!g_atomic_int_get(&trace_enabled)) return;
	int count = MIN(p->sample_count, p->sample_rate);
	struct algorithm_trace prototype = {.count = count, .sample_rate = p->sample_rate};
	p->trace = g_try_malloc0(trace_size(&prototype));
	if(!p->trace) {
		p->trace_failed = 1;
		g_warning("Could not allocate algorithm diagnostic data");
		return;
	}
	p->debug = g_try_malloc_n(p->sample_count, sizeof(float));
	if(!p->debug) {
		g_clear_pointer(&p->trace, g_free);
		p->trace_failed = 1;
		g_warning("Could not allocate diagnostic autocorrelation");
		return;
	}
	p->debug_size = p->sample_count;
	p->trace->count = count;
	p->trace->sample_rate = p->sample_rate;
	p->trace->noise_applied = !light;
}

static void trace_samples(struct processing_buffers *p, int stage)
{
	if(p->trace) {
		memcpy(algorithm_trace_stage(p->trace, stage),
			p->samples + p->sample_count - p->trace->count,
			p->trace->count * sizeof(float));
		const float *samples = algorithm_trace_stage(p->trace, stage);
		for(int i = 0; i < p->trace->count; i++)
			if(isfinite(samples[i]) && fabsf(samples[i]) > p->trace->peak)
				p->trace->peak = fabsf(samples[i]);
	}
}

static void trace_set_tic(struct processing_buffers *p)
{
	struct algorithm_trace *trace = p->trace;
	if(!trace || !isfinite(p->period) || p->period <= 0 || !isfinite(p->phase)) return;
	double first = fmod(p->phase + p->tic, p->period);
	if(first < 0) first += p->period;
	int last = p->sample_count - 1 - (int)(p->sample_rate * .01);
	double cycle = floor((last - first) / p->period);
	int index = -1;
	if(cycle >= 0) {
		int sample = (int)round(first + cycle * p->period);
		if(sample > last) sample = (int)round(first + (cycle - 1) * p->period);
		index = sample - (p->sample_count - trace->count);
	}
	if(index < 0) {
		cycle = floor((p->sample_count - 1 - first) / p->period);
		if(cycle < 0) return;
		int sample = (int)round(first + cycle * p->period);
		if(sample >= p->sample_count) sample = (int)round(first + (cycle - 1) * p->period);
		index = sample - (p->sample_count - trace->count);
	}
	if(index >= 0 && index < trace->count) {
		trace->tic_index = index;
		trace->tic_valid = 1;
	}
}
/* How many lags of the autocorrelation are used: two thirds of the samples, for
 * compute_period(), or all of them in a short window, where estimate_period() goes further */
static int correlation_lags(const struct processing_buffers *b)
{
	return b->sample_count % 3 || b->sample_count < 3 * b->sample_rate
		? b->sample_count
		: b->sample_count / 3 * 2;
}

/* The length of the FFT of the autocorrelation: the zeros after the samples keep the lags
 * used free from circular wraparound. The other lags would need more, and are not valid. */
static int correlation_length(const struct processing_buffers *b)
{
	return b->sample_count + correlation_lags(b);
}

/**
 * @brief Allocate the signal-processing buffers and FFTW plans.
 *
 * The context stores raw audio, the rectified envelope, autocorrelation, folded tic/toc
 * waveforms, template correlations, event timestamps, and optional diagnostic data.
 *
 * @param b Processing context with sample_count and sample_rate already set.
 */
void setup_buffers(struct processing_buffers *b)
{
	const int length = correlation_length(b);
	b->samples = fftwf_malloc(2 * b->sample_count * sizeof(float));
	b->samples_sc = tg_malloc(2 * b->sample_count * sizeof(float));
	b->waveform = tg_malloc(2 * b->sample_rate * sizeof(float));
	b->smooth_waveform = NULL;
	b->smooth_count = 0;
	b->waveform_sc = tg_malloc(2 * b->sample_rate * sizeof(float));
	b->fft = fftwf_malloc((b->sample_count + 1) * sizeof(fftwf_complex));
	b->sc_fft = fftwf_malloc((b->sample_rate + 1) * sizeof(fftwf_complex));
	b->tic_wf = fftwf_malloc(b->sample_rate * sizeof(float));
	b->slice_wf = fftwf_malloc(b->sample_rate * sizeof(float));
	b->tic_fft = fftwf_malloc((b->sample_rate / 2 + 1) * sizeof(fftwf_complex));
	b->toc_fft = fftwf_malloc((b->sample_rate / 2 + 1) * sizeof(fftwf_complex));
	b->slice_fft = fftwf_malloc((b->sample_rate / 2 + 1) * sizeof(fftwf_complex));
	b->match_fft = fftwf_malloc((b->sample_rate / 2 + 1) * sizeof(fftwf_complex));
	b->tic_c = tg_malloc(2 * b->sample_count * sizeof(float));
	b->plan_a = fftwf_plan_dft_r2c_1d(length, b->samples, b->fft, FFTW_ESTIMATE);
	b->plan_b = fftwf_plan_dft_c2r_1d(length, b->fft, b->samples_sc, FFTW_ESTIMATE);
	b->plan_c =
		fftwf_plan_dft_r2c_1d(2 * b->sample_rate, b->waveform, b->sc_fft, FFTW_ESTIMATE);
	b->plan_d =
		fftwf_plan_dft_c2r_1d(2 * b->sample_rate, b->sc_fft, b->waveform_sc, FFTW_ESTIMATE);
	b->plan_e = fftwf_plan_dft_r2c_1d(b->sample_rate, b->tic_wf, b->tic_fft, FFTW_ESTIMATE);
	b->plan_f = fftwf_plan_dft_r2c_1d(b->sample_rate, b->slice_wf, b->slice_fft, FFTW_ESTIMATE);
	b->plan_g = fftwf_plan_dft_c2r_1d(b->sample_rate, b->match_fft, b->slice_wf, FFTW_ESTIMATE);
	b->hpf = tg_malloc(sizeof(struct filter));
	make_hp(b->hpf, algorithm_parameters[ALG_FILTER] / b->sample_rate);
	b->lpf = tg_malloc(sizeof(struct filter));
	make_lp(b->lpf, algorithm_parameters[ALG_FILTER] / b->sample_rate);
	b->events = tg_malloc(EVENTS_MAX * sizeof(uint64_t));
	b->events_tictoc = tg_malloc(EVENTS_MAX * sizeof(unsigned char));
	b->tic_zero = b->toc_zero = 0;
	b->zero_set = 0;
	b->ready = 0;
	b->debug_size = b->sample_count;
	b->debug = NULL;
	b->trace = NULL;
	b->trace_failed = 0;
}

/**
 * @brief Release a complete processing context.
 *
 * All buffers, filters, event arrays, and FFTW plans allocated by setup_buffers() are released
 * here.
 *
 * @param b Processing context to destroy.
 */
void pb_destroy(struct processing_buffers *b)
{
	fftwf_free(b->samples);
	free(b->samples_sc);
	free(b->waveform);
	g_free(b->smooth_waveform);
	free(b->waveform_sc);
	fftwf_free(b->fft);
	fftwf_free(b->sc_fft);
	fftwf_free(b->tic_wf);
	fftwf_free(b->slice_wf);
	fftwf_free(b->tic_fft);
	fftwf_free(b->toc_fft);
	fftwf_free(b->slice_fft);
	fftwf_free(b->match_fft);
	free(b->tic_c);
	fftwf_destroy_plan(b->plan_a);
	fftwf_destroy_plan(b->plan_b);
	fftwf_destroy_plan(b->plan_c);
	fftwf_destroy_plan(b->plan_d);
	fftwf_destroy_plan(b->plan_e);
	fftwf_destroy_plan(b->plan_f);
	fftwf_destroy_plan(b->plan_g);
	free(b->hpf);
	free(b->lpf);
	free(b->events);
	free(b->events_tictoc);
	g_free(b->debug);
	g_free(b->trace);
}

struct processing_buffers *pb_clone(struct processing_buffers *p)
{
	struct processing_buffers *new = tg_malloc(sizeof(struct processing_buffers));
	new->sample_count = ceil(p->period);
	new->waveform = tg_malloc(new->sample_count * sizeof(float));
	memcpy(new->waveform, p->waveform, new->sample_count * sizeof(float));
	new->smooth_count = 0;
	new->smooth_waveform = NULL;
	if(p->smooth_count > 0) {
		new->smooth_waveform = g_try_malloc_n(p->smooth_count, sizeof(float));
		if(new->smooth_waveform) {
			memcpy(new->smooth_waveform, p->smooth_waveform,
				p->smooth_count * sizeof(float));
			new->smooth_count = p->smooth_count;
		} else
			g_warning("Could not copy the smoothed waveform");
	}
	if(p->events) {
		new->events = tg_malloc(EVENTS_MAX * sizeof(uint64_t));
		memcpy(new->events, p->events, EVENTS_MAX * sizeof(uint64_t));
	} else
		new->events = NULL;
	if(p->events_tictoc) {
		new->events_tictoc = tg_malloc(EVENTS_MAX * sizeof(unsigned char));
		memcpy(new->events_tictoc, p->events_tictoc, EVENTS_MAX * sizeof(unsigned char));
	} else
		new->events_tictoc = NULL;

	new->debug_size = p->debug_size;
	if(p->debug) {
		new->debug = tg_malloc(new->debug_size * sizeof(float));
		memcpy(new->debug, p->debug, new->debug_size * sizeof(float));
	} else
		new->debug = NULL;
	new->trace = NULL;
	new->trace_failed = p->trace_failed;
	if(p->trace) {
		size_t bytes = trace_size(p->trace);
		new->trace = g_try_malloc(bytes);
		if(new->trace)
			memcpy(new->trace, p->trace, bytes);
		else {
			new->trace_failed = 1;
			g_warning("Could not copy algorithm diagnostic data");
		}
	}

	new->sample_rate = p->sample_rate;
	new->period = p->period;
	new->sigma = p->sigma;
	new->be = p->be;
	new->waveform_max = p->waveform_max;
	new->tic_pulse = p->tic_pulse;
	new->toc_pulse = p->toc_pulse;
	new->tic_fall_offset = p->tic_fall_offset;
	new->toc_fall_offset = p->toc_fall_offset;
	new->tic_zero = p->tic_zero;
	new->toc_zero = p->toc_zero;
	new->zero_set = p->zero_set;
	new->amp = p->amp;
	new->tic = p->tic;
	new->toc = p->toc;
	new->ready = p->ready;
	new->timestamp = p->timestamp;
	return new;
}

/**
 * @brief Release a snapshot created by pb_clone().
 *
 * Only the fields allocated for the lightweight snapshot are released.
 *
 * @param p Snapshot to destroy.
 */
void pb_destroy_clone(struct processing_buffers *p)
{
	free(p->waveform);
	g_free(p->smooth_waveform);
	free(p->events);
	free(p->events_tictoc);
	free(p->debug);
	g_free(p->trace);
	free(p);
}

/**
 * @brief Find the maximum sample in a half-open interval.
 *
 * Peak level and position are used throughout period detection, waveform alignment, threshold
 * estimation, and calibration.
 *
 * @param v Input vector.
 * @param a Inclusive first index.
 * @param b Exclusive last index.
 * @param i_max Optional destination for the maximum index.
 * @return Maximum value in the interval.
 */
static float vmax(float *v, int a, int b, int *i_max)
{
	float max = v[a];
	if(i_max) *i_max = a;
	int i;
	for(i = a + 1; i < b; i++) {
		if(v[i] > max) {
			max = v[i];
			if(i_max) *i_max = i;
		}
	}
	return max;
}

/* a times the conjugate of b, without the checks for infinities that the compiler adds
 * to the product of two complex numbers */
static inline float complex times_conj(float complex a, float complex b)
{
	const float ar = crealf(a), ai = cimagf(a), br = crealf(b), bi = cimagf(b);
	return (ar * br + ai * bi) + (ai * br - ar * bi) * I;
}

/* Lists shorter than this take their pivot from the first, middle and last values */
#define PIVOT_SCATTER_MIN 64

/* round() for x >= 0, without a call for each sample of the folding loops */
static inline int round_index(double x)
{
	const int n = (int)x;
	return n + (x - n >= .5);
}

/**
 * @brief Select a median-of-three pivot for quickselect.
 *
 * In a long list the three are taken at scattered positions. The correlation peaks are
 * smooth hills: with the first, middle and last values of one, nearly every partition
 * discarded a few samples only, and a selection took 25 times longer than it should.
 *
 * @param x Input values.
 * @param l Left index.
 * @param r Right index.
 * @param seed State of the scattered positions, changed by each call.
 * @return Index of the selected pivot.
 */
static int pivot(const float *x, int l, int r, uint32_t *seed)
{
	int a = l, m = (l + r) / 2, b = r;
	if(r - l >= PIVOT_SCATTER_MIN) {
		const uint32_t n = (uint32_t)(r - l + 1);
		*seed = *seed * 1664525u + 1013904223u;
		a = l + (int)(((uint64_t)*seed * n) >> 32);
		*seed = *seed * 1664525u + 1013904223u;
		m = l + (int)(((uint64_t)*seed * n) >> 32);
		*seed = *seed * 1664525u + 1013904223u;
		b = l + (int)(((uint64_t)*seed * n) >> 32);
	}
	if(x[a] < x[b]) {
		if(x[m] <= x[a]) return a;
		if(x[m] >= x[b]) return b;
		return m;
	} else {
		if(x[m] <= x[b]) return b;
		if(x[m] >= x[a]) return a;
		return m;
	}
}

/** Partition list in ascending order at rank k.
 *
 * Re-orders the list so that the k'th largest values are in the first k
 * elements, the (k+1)'th largest value is x[k], and all the values smaller than
 * x[k] follow it.  Thus, x[0 .. k-1] >= x[k] >= x[k+1 .. n-1].  Note that
 * x[0 .. k-1] and x[k+1 .. n-1] are not sorted, so this is like, but not the
 * same as, a quicksort.  If we avoid worst case behavior in choice of pivots,
 * it's O(n) rather than O(n log n) like quicksort.
 *
 * This uses the "median of three" pivot strategy, see pivot().
 *
 * @param[in,out] x The values to partition.
 * @param[in] n The number of values.
 * @param[in] k The index to partition at.
 * @returns Nothing, but x will be partitioned.
 */
static void quickselect(float *x, int n, int k)
{
	int l = 0, r = n - 1;
	uint32_t seed = 1; // always the same: the results do not depend on the run
	while(1) {
		if(l == r) return;
		if(r - l == 1) {
			/* Only two values left, put them in decending order */
			if(x[l] < x[r]) {
				float t = x[r];
				x[r] = x[l];
				x[l] = t;
			}
			return;
		}

		int p = pivot(x, l, r, &seed);
		const float pv = x[p];
		x[p] = x[r];
		p = l;
		/* Partition:  Everything greater than pv at start, then pv at
		 * position p, then everything smaller.  Without a branch: half of
		 * them would be mispredicted, which took most of the time.  */
		int i;
		for(i = l; i < r; i++) {
			const float t = x[i], first = x[p];
			const int greater = t > pv;
			x[i] = greater ? first : t;
			x[p] = greater ? t : first;
			p += greater;
		}
		/* Swap pivot value into position p */
		x[r] = x[p];
		x[p] = pv;
		if(k == p) return;
		if(k < p)
			r = p - 1;
		else
			l = p + 1;
	};
}

/**
 * @brief Suppress sustained high-energy interference in the recording.
 *
 * Energy is integrated over configurable windows and summarized in sections. Regions
 * greatly exceeding the median section level are cleared before escapement periodicity is
 * measured.
 *
 * @param p Processing context containing raw audio and scratch buffers.
 */
static void noise_suppressor(struct processing_buffers *p)
{
	float *a = p->samples_sc;
	float *b = p->samples_sc + p->sample_count;
	/* Integrate squared signal energy over the configured window. */
	int window = (int)(p->sample_rate * algorithm_parameters[ALG_NOISE_WINDOW] / 1000);
	int i;

	for(i = 0; i < p->sample_count; i++)
		a[i] = p->samples[i] * p->samples[i];

	/* Maintain the running window energy without recomputing every sum. */
	double r_av = 0;
	for(i = 0; i < window; i++)
		r_av += a[i];
	for(i = 0;; i++) {
		b[i] = r_av;
		if(i + window == p->sample_count) break;
		r_av += a[i + window] - a[i];
	}

	int m = p->sample_count - window + 1;
	/* Summarize each section by its strongest local energy. */
	int step = (int)(p->sample_rate * algorithm_parameters[ALG_NOISE_SEGMENT] / 1000);
	int j = 0;
	for(i = 0; i + step - 1 < m; i += step)
		a[j++] = vmax(b, i, i + step, NULL);
	/* Use the median section maximum as a robust background reference. */
	quickselect(a, j, j / 2);
	float k = a[j / 2];
	const double limit = algorithm_parameters[ALG_NOISE_THRESHOLD] * k;

	/* Remove samples exceeding the configured multiple of the reference level. The first
	 * and last ones take the level of the nearest whole window. */
	const int before = window / 2, last = p->sample_count - window;
	for(i = 0; i < before; i++)
		if(b[0] > limit) p->samples[i] = 0;
	for(i = 0; i <= last; i++)
		p->samples[i + before] = b[i] > limit ? 0 : p->samples[i + before];
	for(i = last + before + 1; i < p->sample_count; i++)
		if(b[last] > limit) p->samples[i] = 0;
}

/**
 * @brief Convert raw audio into the acoustic envelope the beats are looked for in.
 *
 * The chain applies high-pass filtering, optional interference suppression, full-wave
 * rectification, low-pass envelope extraction, DC removal and edge tapering.
 *
 * @param b Processing context.
 * @param run_noise_suppressor Nonzero to suppress sustained interference.
 */
static void prepare_envelope(struct processing_buffers *b, int run_noise_suppressor)
{
	int i;

	trace_samples(b, TRACE_RAW);
	/* Retain short escapement impacts while rejecting slow mechanical movement. */
	run_filter(b->hpf, b->samples, b->sample_count);
	trace_samples(b, TRACE_HIGHPASS);
	if(run_noise_suppressor) noise_suppressor(b);
	if(run_noise_suppressor) trace_samples(b, TRACE_NOISE);

	for(i = 0; i < b->sample_count; i++)
		/* Full-wave rectification converts bipolar microphone vibration into a positive envelope input. */
		b->samples[i] = fabs(b->samples[i]);
	trace_samples(b, TRACE_RECTIFIED);

	/* Smooth the rectified audio into the composite tic/toc energy envelope. */
	run_filter(b->lpf, b->samples, b->sample_count);
	trace_samples(b, TRACE_ENVELOPE);

	double sums[4] = {0}; // side by side: each addition would wait for the one before
	for(i = 0; i + 4 <= b->sample_count; i += 4)
		for(int lane = 0; lane < 4; lane++)
			sums[lane] += b->samples[i + lane];
	double average = sums[0] + sums[1] + sums[2] + sums[3];
	for(; i < b->sample_count; i++)
		average += b->samples[i];
	/* Remove the envelope DC level before autocorrelation. */
	average /= b->sample_count;
	for(i = 0; i < b->sample_count; i++)
		b->samples[i] -= average;
	trace_samples(b, TRACE_DC);

	int taper = (int)(b->sample_rate * algorithm_parameters[ALG_TAPER] / 1000);
	for(i = 0; i < taper; i++) {
		/* Apply a raised-cosine taper to reduce FFT edge discontinuities. */
		double k = (1 - cos(i * M_PI / taper)) / 2;
		b->samples[i] *= k;
		b->samples[b->sample_count - i - 1] *= k;
	}
	trace_samples(b, TRACE_TAPER);
}

/**
 * @brief Convert raw audio into an autocorrelated acoustic envelope.
 *
 * @param b Processing context.
 * @param run_noise_suppressor Nonzero to suppress sustained interference.
 */
static void prepare_data(struct processing_buffers *b, int run_noise_suppressor)
{
	prepare_envelope(b, run_noise_suppressor);
	/* Zero-padding prevents circular wraparound from contaminating the autocorrelation. */
	const int length = correlation_length(b);
	memset(b->samples + b->sample_count, 0, b->sample_count * sizeof(float));
	fftwf_execute(b->plan_a);
	for(int i = 0; i < length / 2 + 1; i++)
		/* The power spectrum transforms back into the linear autocorrelation sequence. */
		b->fft[i] = crealf(b->fft[i]) * crealf(b->fft[i]) +
			cimagf(b->fft[i]) * cimagf(b->fft[i]);
	fftwf_execute(b->plan_b);

	if(b->trace && b->debug) {
		b->debug_size = correlation_lags(b);
		memcpy(b->debug, b->samples_sc, b->debug_size * sizeof(float));
	}
}

/**
 * @brief Locate a reliable positive peak inside a bounded interval.
 *
 * The candidate must rise above the median on both sides and must not belong to an excessively
 * fragmented group of lobes.
 *
 * @param buff Correlation or envelope buffer.
 * @param a Inclusive first index.
 * @param b Inclusive last index.
 * @return Peak index, or -1 if no reliable peak is found.
 */
static int peak_detector(float *buff, int a, int b)
{
	int i_max;
	double max = vmax(buff, a, b + 1, &i_max);
	if(max <= 0) {
		debug("no positive peak in [%d, %d]\n", a, b);
		return -1;
	}

	int i;
	float v[b - a + 1];
	memcpy(v, buff + a, sizeof(v));
	quickselect(v, b - a + 1, (b - a + 1) / 2);
	float med = v[(b - a + 1) / 2];

	for(i = a + 1; i < i_max; i++)
		if(buff[i] <= med) break;
	if(i == i_max) {
		debug("peak at %d not isolated on the left in [%d, %d] (max = %f med = %f)\n",
			i_max, a, b, max, med);
		return -1;
	}
	for(i = i_max + 1; i <= b; i++)
		if(buff[i] <= med) break;
	if(i == b + 1) {
		debug("peak at %d not isolated on the right in [%d, %d] (max = %f med = %f)\n",
			i_max, a, b, max, med);
		return -1;
	}

	int cnt = 0, down = 1;
	for(i = a + 1; i <= b; i++) {
		if(buff[i] > (max + med) / 2) {
			cnt += down;
			down = 0;
		}
		if(buff[i] < med) down = 1;
	}
	debug("max = %f med = %f cnt = %d\n", max, med, cnt);
	if(cnt > algorithm_parameters[ALG_LOBES]) return -1;
	return i_max;
}

/**
 * @brief Estimate the interval between equivalent escapement events.
 *
 * The search examines autocorrelation peaks over plausible mechanical-watch periods, checks
 * subharmonics, and rejects double triggering caused by alternating tic/toc structure.
 *
 * @param p Processing context containing the autocorrelation.
 * @return Estimated period in samples, or -1 on failure.
 */
static double estimate_period(struct processing_buffers *p)
{
	int first_estimate;
	int tolerance = (int)(p->sample_rate * algorithm_parameters[ALG_GUESS_SEARCH] / 1000);
	/* Restrict the initial search to plausible mechanical-watch beat periods. */
	vmax(p->samples_sc, p->sample_rate / 12, p->sample_rate, &first_estimate);
	first_estimate = peak_detector(p->samples_sc,
		/* Restrict the initial search to plausible mechanical-watch beat periods. */
		fmax(p->sample_rate / 12, first_estimate - p->sample_rate / 12),
		/* Restrict the initial search to plausible mechanical-watch beat periods. */
		first_estimate + p->sample_rate / 12);
	if(first_estimate == -1) {
		debug("no candidate period\n");
		return -1;
	}
	int estimate = first_estimate;
	int factor = 1;
	int fct;
	/* Restrict the initial search to plausible mechanical-watch beat periods. */
	for(fct = 2; first_estimate / fct > p->sample_rate / 12; fct++) {
		int new_estimate = peak_detector(p->samples_sc, first_estimate / fct - tolerance,
			first_estimate / fct + tolerance);
		if(new_estimate > -1 &&
			p->samples_sc[new_estimate] > algorithm_parameters[ALG_HARMONIC] / 100 *
					p->samples_sc[first_estimate]) {
			estimate = new_estimate;
			factor = fct;
		}
	}
	/* Inspect the alternating tic/toc structure at one and a half candidate periods. */
	int a = estimate * 3 / 2 - tolerance;
	/* Inspect the alternating tic/toc structure at one and a half candidate periods. */
	int b = estimate * 3 / 2 + tolerance;
	double max = vmax(p->samples_sc, a, b + 1, NULL);
	if(max < algorithm_parameters[ALG_DOUBLE_TRIGGER] / 100 * p->samples_sc[estimate]) {
		if(first_estimate * 2 / factor < p->sample_rate) {
			/* Fall back to a doubled interval when each acoustic beat has been counted twice. */
			debug("double triggered\n");
			return peak_detector(p->samples_sc, first_estimate * 2 / factor - tolerance,
				first_estimate * 2 / factor + tolerance);
		} else {
			debug("period rejected (immense beat error?)\n");
			return -1;
		}
	} else
		return estimate;
}

/**
 * @brief Refine the period between consecutive equivalent events.
 *
 * For a known beat rate, the initial search is centered on 7200/BPH seconds, corresponding to
 * tic-to-tic or toc-to-toc. Several correlation cycles are averaged to improve rate
 * resolution.
 *
 * @param b Processing context.
 * @param bph Nominal beats per hour, or zero for automatic estimation.
 * @return Zero on success; nonzero if the period cannot be established.
 */
static int compute_period(struct processing_buffers *b, int bph)
{
	double estimate;
	int tolerance = (int)(b->sample_rate * algorithm_parameters[ALG_GUESS_SEARCH] / 1000);
	if(bph)
		estimate = peak_detector(b->samples_sc,
			/* Convert nominal beats per hour into the expected tic-to-tic or toc-to-toc interval in samples. */
			7200 * b->sample_rate / bph - tolerance,
			/* Convert nominal beats per hour into the expected tic-to-tic or toc-to-toc interval in samples. */
			7200 * b->sample_rate / bph + tolerance);
	else
		estimate = estimate_period(b);
	if(estimate == -1) {
		debug("failed to estimate period\n");
		return 1;
	}
	/* Allow the configured search tolerance around each predicted correlation peak. */
	double delta = b->sample_rate * algorithm_parameters[ALG_PERIOD_REFINE] / 1000;
	double new_estimate = estimate;
	double sum = 0;
	double sq_sum = 0;
	int count = 0;
	int cycle = 1;
	/* Refine the period from successively more distant autocorrelation cycles. */
	for(;;) {
		int inf = floor(new_estimate * cycle - delta);
		int sup = ceil(new_estimate * cycle + delta);
		if(sup > b->sample_count * 2 / 3) break;
		new_estimate = peak_detector(b->samples_sc, inf, sup);
		if(new_estimate == -1) {
			debug("cycle = %d peak not found\n", cycle);
			return 1;
		}
		new_estimate /= cycle;
		if(new_estimate < estimate - delta || new_estimate > estimate + delta) {
			debug("cycle = %d new_estimate = %f invalid peak\n", cycle,
				new_estimate / b->sample_rate);
			return 1;
		} else
			debug("cycle = %d new_estimate = %f\n", cycle,
				new_estimate / b->sample_rate);
		if(inf > b->sample_count / 3) {
			sum += new_estimate;
			/* Accumulate the second moment used to report period dispersion. */
			sq_sum += new_estimate * new_estimate;
			count++;
		}
		cycle++;
	}
	if(count > 0) estimate = sum / count;
	b->period = estimate;
	if(count > 1)
		/* Store timing instability as the standard deviation of the period estimate. */
		b->sigma = sqrt((sq_sum - count * estimate * estimate) / (count - 1));
	else
		/* Store timing instability as the standard deviation of the period estimate. */
		b->sigma = b->period;
	return 0;
}

/** Return the mean with the greatest value excluded.
 *
 * Finds the mean of the values in x with the greatest value excluded from the
 * list.  If n <= 5, then this is the same as a the mean of the lower four
 * quintiles, since the upper quintile is 1 value.
 *
 * @param[in] x The values.
 * @param[in] n Number of values.
 * @returns The mean with the greatest value excluded.
 */
/**
 * @brief Calculate a mean after excluding the greatest sample.
 *
 * For very small bins, this is the efficient equivalent of discarding the upper quintile.
 *
 * @param x Input values.
 * @param n Number of values.
 * @return Mean with the greatest value excluded.
 */
static float mean_less_greatest(const float *x, int n)
{
	float greatest = x[0], sum = x[0];
	int i;
	for(i = 1; i < n; i++) {
		sum += x[i];
		if(x[i] > greatest) greatest = x[i];
	}
	return (sum - greatest) / (n - 1);
}

/** Return the mean with the greatest two values excluded.
 *
 * Finds the mean of the values in x with the greatest and 2nd greatest values
 * excluded from the list.  If 5 < n <= 10, then this is the same as a the mean
 * of the lower four quintiles, since the upper quintile is 2 values.
 *
 * @param[in] x The values.
 * @param[in] n Number of values.
 * @returns The mean with the greatest two values excluded.
 */
/**
 * @brief Calculate a mean after excluding the two greatest samples.
 *
 * This small-bin implementation supports robust folding of repeated escapement cycles.
 *
 * @param x Input values.
 * @param n Number of values.
 * @return Mean with the two greatest values excluded.
 */
static float mean_less_two_greatest(const float *x, int n)
{
	float sum = x[0], greatest[2] = {x[0], -FLT_MAX};
	int i;
	for(i = 1; i < n; i++) {
		sum += x[i];
		if(x[i] > greatest[0]) {
			greatest[1] = greatest[0];
			greatest[0] = x[i];
		} else if(x[i] > greatest[1]) {
			greatest[1] = x[i];
		}
	}
	return (sum - greatest[0] - greatest[1]) / (n - 2);
}

/**
 * @brief Calculate the mean after removing the configured percentage of highest values.
 *
 * Discarding high values prevents occasional impacts, speech, or handling noise
 * from becoming part of the representative tic/toc waveform.
 *
 * @param x Values; ordering may be modified.
 * @param n Number of values.
 * @return Trimmed mean.
 */
static float tmean(float *x, int n)
{
	/* Use a hybrid approach, where for small lists a specialized function
	 * is used, since only a few items will be looked at and just one or two
	 * excluded.  So the simple and linear processing is faster.  For larger
	 * lists, use a quickselect based algorithm with average case O(n)
	 * performance rather than the O(n^2) that the first algorithm has.
	 *
	 * */
	int excluded = (n * (int)algorithm_parameters[ALG_TRIM] + 99) / 100;
	if(n <= 1) return x[0];
	if(excluded >= n) excluded = n - 1;
	if(excluded == 1)
		return mean_less_greatest(x, n);
	else if(excluded == 2)
		return mean_less_two_greatest(x, n);
	else {
		int k = excluded;
		quickselect(x, n, k);
		/* Now x[0] to x[k-1] should be the values to exclude */

		double sum = 0;
		int i;
		for(i = k; i < n; i++)
			sum += x[i];
		return sum / (n - k);
	}
}

#define TMEAN_LANES 8 // phase positions averaged at once

#define TMEAN_TAKEN 4 // highest values taken out in each pass

/* Leave the highest value of each lane in high and the other one in low. Two loops over
 * arrays of their own: compilers turn them into vector instructions, not so a swap. */
static inline void sort_lanes(float *high, float *low)
{
	float highest[TMEAN_LANES];
	for(int lane = 0; lane < TMEAN_LANES; lane++)
		highest[lane] = high[lane] > low[lane] ? high[lane] : low[lane];
	for(int lane = 0; lane < TMEAN_LANES; lane++)
		low[lane] = high[lane] > low[lane] ? low[lane] : high[lane];
	memcpy(high, highest, sizeof(highest));
}

/* Take the TMEAN_TAKEN highest values of every lane out of the first n: they go to the end,
 * and the others move together. */
static void take_highest(float (*x)[TMEAN_LANES], int n)
{
	float top[TMEAN_TAKEN][TMEAN_LANES];
	for(int k = 0; k < TMEAN_TAKEN; k++)
		for(int lane = 0; lane < TMEAN_LANES; lane++)
			top[k][lane] = -INFINITY;
	for(int i = 0; i < n; i++) {
		float rest[TMEAN_LANES];
		memcpy(rest, x[i], sizeof(rest));
		for(int k = 0; k < TMEAN_TAKEN; k++)
			sort_lanes(top[k], rest);
		if(i >= TMEAN_TAKEN) memcpy(x[i - TMEAN_TAKEN], rest, sizeof(rest));
	}
	for(int k = 0; k < TMEAN_TAKEN; k++)
		memcpy(x[n - 1 - k], top[k], sizeof(top[k]));
}

/**
 * @brief Trimmed means, as tmean(), of several phase positions at once.
 *
 * Each pass takes the highest values left in every lane to the end of the list. The
 * same few operations for all the lanes, without branches, let the compiler use
 * vector instructions: it is much faster than one selection after another.
 *
 * @param x Lists of n values, side by side; reordered.
 * @param n Number of values of each list.
 * @param out Receives the means.
 */
static void tmean_lanes(float (*x)[TMEAN_LANES], int n, float *out)
{
	int excluded = (n * (int)algorithm_parameters[ALG_TRIM] + 99) / 100;
	if(excluded >= n) excluded = n - 1;
	int last = n - 1;
	for(; last + 1 - TMEAN_TAKEN >= n - excluded && last >= TMEAN_TAKEN; last -= TMEAN_TAKEN)
		take_highest(x, last + 1);
	for(; last >= n - excluded; last--) {
		float highest[TMEAN_LANES];
		memcpy(highest, x[0], sizeof(highest));
		for(int i = 1; i <= last; i++)
			for(int lane = 0; lane < TMEAN_LANES; lane++) {
				const float a = highest[lane], b = x[i][lane];
				x[i - 1][lane] = a < b ? a : b;
				highest[lane] = a > b ? a : b;
			}
		memcpy(x[last], highest, sizeof(highest));
	}
	double sum[TMEAN_LANES] = {0};
	for(int i = 0; i < n - excluded; i++)
		for(int lane = 0; lane < TMEAN_LANES; lane++)
			sum[lane] += x[i][lane];
	for(int lane = 0; lane < TMEAN_LANES; lane++)
		out[lane] = sum[lane] / (n - excluded);
}

/**
 * @brief Determine the folding phase of the periodic signal.
 *
 * Samples separated by one candidate period are averaged, and the fundamental Fourier
 * component supplies a stable alignment for repeated acoustic events.
 *
 * @param p Processing context.
 * @param period Folding period in samples.
 */
static void compute_phase(struct processing_buffers *p, double period)
{
	int i;
	double x = 0, y = 0;
	const int size = (int)ceil(period);
	int whole = 0;
	float *partial = p->waveform_sc; // how many of the last periods, cut short, have each phase
	memset(p->waveform, 0, size * sizeof(float));
	memset(partial, 0, size * sizeof(float));
	/* Average samples occupying the same phase in successive periods: one period after
	 * another, in the order of the memory. */
	for(int j = 0;; j++) {
		const int start = round_index(j * period);
		const int count = MIN(size, p->sample_count - start);
		if(count <= 0) break;
		const float *samples = p->samples + start;
		for(i = 0; i < count; i++)
			p->waveform[i] += samples[i];
		if(count == size)
			whole++;
		else
			for(i = 0; i < count; i++)
				partial[i]++;
	}
	for(i = 0; i < size; i++)
		p->waveform[i] /= whole + partial[i];
	for(i = 0; i < period; i++) {
		double a = i * 2 * M_PI / period;
		x += p->waveform[i] * cos(a);
		y += p->waveform[i] * sin(a);
	}
	/* Convert the fundamental Fourier vector into the folding offset. */
	p->phase = period * (M_PI + atan2(y, x)) / (2 * M_PI);
}

/* The trimmed means of TMEAN_LANES phase positions from first on, all of them before the
 * end of the period: neighbours in the phase are neighbours in every period. Returns 0 if
 * the samples end between them, and then some have one value more than others. */
static int fold_neighbours(const struct processing_buffers *p, double period, double first,
	float (*bins)[TMEAN_LANES], float *means)
{
	int count, n;
	for(count = 0;; count++) {
		n = round_index(first + count * period);
		if(n + TMEAN_LANES > p->sample_count) break;
		memcpy(bins[count], p->samples + n, sizeof(bins[count]));
	}
	if(n < p->sample_count || count < 2) return 0;
	tmean_lanes(bins, count, means);
	return 1;
}

/**
 * @brief Fold repeated beats into one representative waveform.
 *
 * For every phase position, corresponding samples from multiple cycles are combined with a
 * trimmed mean. The result preserves repeatable unlocking, impulse, and locking/banking
 * features while rejecting isolated disturbances.
 *
 * @param p Processing context.
 * @param period Folding period in samples, including any fractional part.
 */
static void compute_waveform(struct processing_buffers *p, double period)
{
	const int wf_size = (int)ceil(period);
	int i;
	for(i = 0; i < 2 * p->sample_rate; i++)
		p->waveform[i] = 0;
	const int most = (int)ceil(1.0 + p->sample_count / period);
	float bin[most], bins[most][TMEAN_LANES];
	for(i = 0; i < wf_size;) {
		/* Collect all samples occupying one phase position across repeated beats. The
		 * lower-four-quintile mean rejects occasional non-repeating impacts. */
		const double k = fmod(i + p->phase, period);
		if(i + TMEAN_LANES <= wf_size && k + TMEAN_LANES <= period &&
			fold_neighbours(p, period, k, bins, p->waveform + i)) {
			i += TMEAN_LANES;
			continue;
		}
		int j;
		for(j = 0;; j++) {
			int n = round_index(k + j * period);
			if(n >= p->sample_count) break;
			bin[j] = p->samples[n];
		}
		p->waveform[i++] = tmean(bin, j);
	}

	int step = ceil(wf_size / 100);
	for(i = 0; i * step < wf_size; i++)
		p->waveform_sc[i] = p->waveform[i * step];
	quickselect(p->waveform_sc, i, i / 2);
	/* Estimate the folded waveform baseline from a sparse median. */
	double nl = p->waveform_sc[i / 2];
	for(i = 0; i < wf_size; i++)
		p->waveform[i] -= nl;

	/* Retain the dominant folded pulse for display and calibration. */
	p->waveform_max = vmax(p->waveform, 0, wf_size, &p->waveform_max_i);
}

/**
 * @brief Build and autocorrelate the representative tic/toc cycle.
 *
 * Phase is first aligned at half the equivalent-event period so that both alternating pallet
 * actions remain available for beat-error measurement.
 *
 * @param p Processing context.
 */
static void prepare_waveform(struct processing_buffers *p)
{
	compute_phase(p, p->period / 2);
	compute_waveform(p, p->period);

	int i;
	fftwf_execute(p->plan_c);
	for(i = 0; i < p->sample_rate + 1; i++)
		p->sc_fft[i] *= conj(p->sc_fft[i]);
	fftwf_execute(p->plan_d);
}

/**
 * @brief Build a one-second folded waveform for calibration.
 *
 * The calibration input uses a fixed 7200 BPH reference, whose equivalent-event period is one
 * second.
 *
 * @param p Processing context.
 */
static void prepare_waveform_cal(struct processing_buffers *p)
{
	compute_phase(p, p->sample_rate);
	compute_waveform(p, p->sample_rate);
}

/**
 * @brief Generate a peak-following smoothed envelope.
 *
 * The decaying maximum follower retains short escapement shocks while reducing high-frequency
 * ripple, making acoustic lift-time boundaries easier to detect.
 *
 * @param in Input waveform.
 * @param out Output envelope.
 * @param window Smoothing window in samples.
 * @param size Number of input samples.
 * @param strength_pct Smoothing mix in percent; 100 preserves the legacy output.
 */
static void smooth(const float *in, float *out, int window, int size, double strength_pct)
{
	const double mix =
		isfinite(strength_pct) ? fmin(100.0, fmax(0.0, strength_pct)) / 100.0 : 1.0;
	if(mix == 0.0) {
		memcpy(out, in, (size - window) * sizeof *out);
		return;
	}
	const double raw_weight = 1.0 - mix;
	const double smooth_weight = mix / window;
	int i;
	double k = 1 - (1. / window);
	double r_av = 0;
	double u = 0;
	for(i = 0; i < window; i++) {
		u *= k;
		float x = in[i];
		if(x > u) u = x;
		r_av += u;
	}
	double w = 0;
	for(i = 0; i + window < size; i++) {
		/* Compute the smoothed output for the current window. */
		out[i] = mix == 1.0 ? (float)r_av
				    : (float)(raw_weight * in[i] + smooth_weight * r_av);
		u *= k;
		w *= k;
		float x = in[i + window];
		float y = in[i];
		if(x > u) u = x;
		if(y > w) w = y;
		r_av += u - w;
	}
}

static double circular_distance(uint64_t a, uint64_t b, double period)
{
	double distance = fmod(a >= b ? (double)(a - b) : (double)(b - a), period);
	return MIN(distance, period - distance);
}

static int swap_tic_toc_for_tracking(const struct processing_buffers *p, uint64_t first,
	uint64_t second, int fallback)
{
	double period = p->period;
	double previous_period = p->previous_period;
	if(!isfinite(period) || period <= 0) return fallback;
	if(previous_period <= 0) return fallback;
	if(!isfinite(previous_period)) return fallback;
	if(fabs(period - previous_period) > MAX(period, previous_period) * .01) return 0;

	double direct = circular_distance(first, p->last_tic, period) +
		circular_distance(second, p->last_toc, period);
	double crossed = circular_distance(first, p->last_toc, period) +
		circular_distance(second, p->last_tic, period);
	if(fabs(direct - crossed) <= period / 4 || MIN(direct, crossed) > period / 2)
		return 0;
	return crossed < direct;
}

static uint64_t event_timestamp(const struct processing_buffers *p, int position)
{
	double elapsed = fmod(p->sample_count - (p->phase + position), p->period);
	if(elapsed < 0) elapsed += p->period;
	uint64_t offset = (uint64_t)round(elapsed);
	return p->timestamp >= offset ? p->timestamp - offset : 0;
}

/* Two periods are the same beat rate, give or take what the tracking of tic and toc allows */
static int same_period(double a, double b)
{
	return fabs(a - b) <= MAX(a, b) * .01;
}

void reject_inconsistent_periods(struct processing_buffers *buffers, double reference_period)
{
	if(!(reference_period > 0) || !isfinite(reference_period)) return;
	int agree = 0;
	for(int i = 0; i < NSTEPS; i++)
		if(buffers[i].ready && same_period(buffers[i].period, reference_period)) agree = 1;
	if(!agree) return; // a new beat rate, or none yet: the longest buffer, as always
	for(int i = 0; i < NSTEPS; i++)
		if(buffers[i].ready && !same_period(buffers[i].period, reference_period)) {
			debug("step %d: period %f rejected, the others keep %f\n", i,
				buffers[i].period, reference_period);
			buffers[i].ready = 0;
			buffers[i].detection_status = DETECTION_STATUS_UNSTABLE;
		}
}

int select_best_ready_buffer(const struct processing_buffers *buffers)
{
	for(int i = NSTEPS - 1; i >= 0; i--)
		if(buffers[i].ready &&
			buffers[i].sigma <=
				buffers[i].period * algorithm_parameters[ALG_PERIOD_SIGMA])
			return i;
	return -1;
}

/**
 * @brief Locate tic and toc and calculate the preliminary beat error.
 *
 * The opposite pallet action is expected near half the tic-to-tic period. The deviation of the
 * measured tic-to-toc interval from that midpoint provides the initial beat-error estimate.
 *
 * @param p Processing context containing the folded waveform and its autocorrelation.
 * @return Zero on success; nonzero if tic and toc cannot be separated.
 */
static int compute_parameters(struct processing_buffers *p)
{
	int tolerance = (int)(p->sample_rate * algorithm_parameters[ALG_BE_SEARCH] / 1000);
	int low = floor(p->period / 2) - tolerance;
	int high = floor(p->period / 2) + tolerance;
	if(low < 0 || high >= 2 * p->sample_rate) return 1;
	/* Search near half a period, where the opposite pallet action should occur. */
	int tic_to_toc = peak_detector(p->waveform_sc, low, high);
	if(tic_to_toc < 0) {
		debug("beat error = ---\n");
		return 1;
	} else {
		/* Express the initial asymmetry between the two semiperiods in samples. */
		p->be = p->period / 2 - tic_to_toc;
		debug("beat error = %.1f\n", fabs(p->be) * 1000 / p->sample_rate);
	}

	int wf_size = ceil(p->period);
	int window = MAX(1, (int)(p->sample_rate * algorithm_parameters[ALG_TIC_SMOOTH] / 1000));
	if(tic_to_toc >= wf_size || wf_size - tic_to_toc <= window) return 1;
	float fold_wf[wf_size - tic_to_toc];
	int i;
	for(i = 0; i < wf_size - tic_to_toc; i++)
		/* Superimpose tic and shifted toc to obtain a stronger common timing reference. */
		fold_wf[i] = p->waveform[i] + p->waveform[i + tic_to_toc];

	float smooth_wf[wf_size - tic_to_toc - window];
	smooth(fold_wf, smooth_wf, window, wf_size - tic_to_toc, 100.0);
	int max_i;

	float max = vmax(smooth_wf, 0, wf_size - tic_to_toc - window, &max_i);
	if(max <= 0) return 1;
	/* Assign the maximum of the common envelope as the first event reference. */
	p->tic = max_i;
	p->toc = p->tic + tic_to_toc;

	/* Keep the initial phase-based choice when no reliable pair is available. */
	double phase = p->timestamp - p->last_tic;
	double apparent_phase = p->sample_count - (p->phase + p->tic);
	double shift = fmod(apparent_phase - phase, p->period);
	if(shift < 0) shift += p->period;
	debug("shift = %.3f\n", shift / p->period);

	int fallback = fabs(shift - p->period / 2) < p->period / 4;
	uint64_t first = event_timestamp(p, p->tic);
	uint64_t second = event_timestamp(p, p->toc);
	if(swap_tic_toc_for_tracking(p, first, second, fallback)) {
		int t = p->tic;
		p->tic = p->toc;
		p->toc = t;
	}
	p->last_tic = event_timestamp(p, p->tic);
	p->last_toc = event_timestamp(p, p->toc);

	return 0;
}

/* What do_locate_events() looks for: the sounds of one polarity */
struct event_template {
	const float *waveform; // tic or toc template
	fftwf_complex *fft;    // its transform
	float *matches;	       // receives the correlation with the samples
	int last;	       // predicted position of the latest event
	int offset;	       // template timing correction
	unsigned char tictoc;  // polarity label stored with each event
};

/**
 * @brief Locate repeated events of both polarities by template correlation.
 *
 * The half-cycle templates are correlated against successive audio slices, transformed
 * only once for both, and each predicted event is searched within a narrow window around
 * the period estimate.
 *
 * @param events Output event candidates: count of the first polarity, then of the second.
 * @param p Processing context.
 * @param templates The two polarities.
 * @param count Number of events to locate of each.
 */
static void do_locate_events(struct detected_event *events, struct processing_buffers *p,
	const struct event_template templates[2], int count)
{
	int i;
	const double tolerance = p->sample_rate * algorithm_parameters[ALG_EVENT_SEARCH] / 1000;
	for(int k = 0; k < 2; k++) {
		/* Zero-pad the selected half-cycle template to one second. */
		memset(p->tic_wf, 0, p->sample_rate * sizeof(float));
		for(i = 0; i < floor(p->period) / 2; i++)
			p->tic_wf[i] = templates[k].waveform[i];
		fftwf_execute_dft_r2c(p->plan_e, p->tic_wf, templates[k].fft);
		memset(templates[k].matches, 0, p->sample_count * sizeof(float));
	}

	int done[2] = {0};
	for(int s = p->sample_count - p->sample_rate / 2; s >= 0 && !(done[0] && done[1]);
		s -= p->sample_rate / 2) {
		memcpy(p->slice_wf, p->samples + s, p->sample_rate * sizeof(float));
		fftwf_execute(p->plan_f);
		for(int k = 0; k < 2; k++) {
			const struct event_template *t = &templates[k];
			if(done[k]) continue;
			for(i = 0; i < p->sample_rate / 2 + 1; i++)
				/* Form FFT cross-correlation between the template and each audio slice. */
				p->match_fft[i] = times_conj(p->slice_fft[i], t->fft[i]);
			fftwf_execute(p->plan_g);
			memcpy(t->matches + s, p->slice_wf, p->sample_rate / 2 * sizeof(float));
			/* Search each predicted event within the configured tolerance. */
			done[k] = s < t->last - t->offset - (count - 1) * p->period - tolerance;
		}
	}

	for(int k = 0; k < 2; k++) {
		const struct event_template *t = &templates[k];
		for(i = 0; i < count; i++, events++) {
			int a = round(t->last - t->offset - i * p->period - tolerance);
			int b = round(t->last - t->offset - i * p->period + tolerance);
			/* Attach the tic/toc polarity to the located event. */
			events->tictoc = t->tictoc;
			if(a < 0 || b >= p->sample_count - p->period / 2)
				events->pos = -1;
			else {
				int peak = peak_detector(t->matches, a, b);
				events->pos = peak >= 0 ? t->offset + peak : -1;
			}
		}
	}
}

/**
 * @brief Locate and merge all tic and toc events.
 *
 * Separate templates are corrected by the measured tic and toc lift times, correlated with the
 * recording, sorted chronologically, and converted to absolute sample timestamps.
 *
 * @param p Processing context.
 */
static void locate_events(struct processing_buffers *p)
{
	/* Determine how many periods overlap the requested event interval. */
	int count = 1 + ceil((p->timestamp - p->events_from) / p->period);
	if(count <= 0 || 2 * count >= EVENTS_MAX) {
		p->events[0] = 0;
		return;
	}

	struct detected_event events[2 * count];
	int half = p->tic < p->period / 2 ? 0 : round(p->period / 2);
	/* Correct the template phase for unequal tic and toc lift times. */
	const struct event_template tic = {.waveform = p->waveform + half,
		.fft = p->tic_fft,
		.matches = p->tic_c,
		.last = (int)(p->last_tic + p->sample_count - p->timestamp),
		.offset = p->tic - half - (p->tic_pulse - p->toc_pulse) / 2,
		.tictoc = 1};
	half = p->toc < p->period / 2 ? 0 : round(p->period / 2);
	const struct event_template toc = {.waveform = p->waveform + half,
		.fft = p->toc_fft,
		.matches = p->tic_c + p->sample_count,
		.last = (int)(p->last_toc + p->sample_count - p->timestamp),
		.offset = p->toc - half - (p->toc_pulse - p->tic_pulse) / 2,
		.tictoc = 0};
	do_locate_events(events, p, (const struct event_template[2]){tic, toc}, count);
	/* Merge both pallet directions into chronological order. */
	qsort(events, 2 * count, sizeof(struct detected_event), detected_event_cmp);

	int i, j;
	for(i = 0, j = 0; i < 2 * count; i++) {
		uint64_t detected_pos = (uint64_t)events[i].pos;
		if(events[i].pos < 0 || detected_pos + p->timestamp < (uint64_t)p->sample_count ||
			detected_pos + p->timestamp - (uint64_t)p->sample_count < p->events_from)
			continue;
		/* Convert buffer-relative positions into absolute stream timestamps. */
		p->events[j] = detected_pos + p->timestamp - (uint64_t)p->sample_count;
		p->events_tictoc[j] = events[i].tictoc;
		j++;
	}
	/* Convert buffer-relative positions into absolute stream timestamps. */
	p->events[j] = 0;
	if(j < EVENTS_MAX) p->events_tictoc[j] = 0;
}

/* Maximum number of final pulse groups compared per beat. */
#define AMP_FALL_CANDIDATES 4
/* Margin of the lift-time window in which final pulse candidates are searched. */
#define AMP_WINDOW_MARGIN_MS 0.5
/* A final pulse candidate must reach this share of the strongest group of its beat, so
 * that a noise bump in an otherwise silent lift-time window is not taken for the final pulse.
 * Low enough for a final pulse three times quieter than the impulse sound before it. */
#define AMP_CANDIDATE_FLOOR 0.25

/* The smoothed waveform of one period, where the sounds of each beat are measured */
struct lift_envelope {
	const float *wf; // circular
	int size;	 // of wf in samples
	double period;	 // in samples, not rounded
};

static float envelope_at(const struct lift_envelope *w, int i)
{
	return w->wf[(i % w->size + w->size) % w->size];
}

/* Where the final pulse of a beat is searched */
struct fall_search {
	const struct lift_envelope *wave;
	int reference;	 // tic or toc position
	int lo, hi;	 // first and last offset from the reference to search
	int radius;	 // groups must close strictly inside ±radius samples from the reference
	double fraction; // group boundary as a fraction of its peak
	double min_peak; // lowest accepted group peak, in waveform units; 0 accepts any
};

/* A group of pulses, as offsets from the reference */
struct pulse_group {
	int start, end;
};

static float fall_at(const struct fall_search *q, int i)
{
	return envelope_at(q->wave, q->reference + i);
}

static int in_groups(const struct pulse_group *groups, int count, int i)
{
	for(int u = 0; u < count; u++)
		if(i >= groups[u].start && i <= groups[u].end) return 1;
	return 0;
}

/* The strongest local maximum of the window outside the groups already taken. Returns its
 * height, 0 if there is none above 0. */
static float strongest_free_peak(
	const struct fall_search *q, const struct pulse_group *groups, int count, int *peak_at)
{
	float peak = 0;
	for(int i = MAX(q->lo, -q->radius + 1); i <= MIN(q->hi, q->radius - 1); i++) {
		if(in_groups(groups, count, i)) continue;
		float value = fall_at(q, i);
		if(value >= fall_at(q, i - 1) && value > fall_at(q, i + 1) && value > peak) {
			peak = value;
			*peak_at = i;
		}
	}
	return peak;
}

/* The samples around a peak above the threshold, up to ±radius */
static struct pulse_group group_around(const struct fall_search *q, int peak_at, double threshold)
{
	struct pulse_group g = {.start = peak_at, .end = peak_at};
	while(g.start > -q->radius && fall_at(q, g.start - 1) > threshold)
		g.start--;
	while(g.end < q->radius && fall_at(q, g.end + 1) > threshold)
		g.end++;
	return g;
}

static int first_maximum(const struct fall_search *q, int start, int peak_at)
{
	int first = start;
	while(first < peak_at && fall_at(q, first + 1) >= fall_at(q, first))
		first++;
	return first;
}

/**
 * @brief Find candidate endpoints of the lift time for one beat.
 *
 * The strongest local maxima of the window are taken in decreasing order; each one defines
 * a group bounded by a fraction of its height, and the group's first local maximum is the
 * candidate endpoint, so a final pulse with a double maximum resolves to its first maximum.
 * The strongest group comes first: it is the one a single-candidate search would pick.
 * Groups weaker than that fraction of the strongest one, or with a peak below the lowest
 * accepted, end the search; groups that do not close inside the radius are skipped.
 *
 * @param q Where to search.
 * @param ends Receives the endpoint offsets from the reference, strongest group first.
 * @param max Capacity of @p ends.
 * @return Number of candidates stored.
 */
static int amplitude_fall_candidates(const struct fall_search *q, int *ends, int max)
{
	struct pulse_group groups[2 * AMP_FALL_CANDIDATES];
	int count = 0;
	float strongest = 0;
	for(int used = 0; count < max && used < 2 * AMP_FALL_CANDIDATES; used++) {
		int peak_at = 0;
		float peak = strongest_free_peak(q, groups, used, &peak_at);
		if(!isfinite(peak) || peak <= 0) break;
		if(peak < q->min_peak) {
			debug("amp fall: peak at %d (%.1f) below the floor %.1f\n", peak_at, peak,
				q->min_peak);
			break;
		}
		if(!used)
			strongest = peak;
		else if(peak < strongest * q->fraction)
			break;
		const struct pulse_group g = group_around(q, peak_at, peak * q->fraction);
		groups[used] = g;
		if(g.start == -q->radius || g.end == q->radius) {
			debug("amp fall: group at %d not closed (%d..%d, radius %d samples)\n",
				peak_at, g.start, g.end, q->radius);
			continue;
		}
		ends[count] = first_maximum(q, g.start, peak_at);
		debug("amp fall: peak at %d (%.0f), group %d..%d, first max at %d samples from reference\n",
			peak_at, peak, g.start, g.end, ends[count]);
		count++;
	}
	return count;
}

/* Lift time in samples that gives @p amp degrees with lift angle @p la. */
static double amplitude_lift_samples(double period, double la, double amp)
{
	double s = amp > 0 ? la / (2 * amp) : 1;
	return period / M_PI * asin(fmin(1, fmax(0, s)));
}

/* Most sounds skipped before the onset of one beat */
#define AMP_ONSET_SKIPS 4

/* A sound shorter than burst samples, followed by gap samples at the background level, is
 * noise before the beat. burst 0: no sound is. */
struct onset_noise {
	double background;
	int gap, burst;
};

/* How long the sound that starts at index j lasts if it is an isolated one before the beat,
 * with the silence that follows it; 0 if it is not. left: the samples up to the reference. */
static int isolated_sound(
	const struct lift_envelope *w, const struct onset_noise *noise, int j, double left)
{
	int quiet = 0, m;
	for(m = 0; m < left; m++) {
		if(!(w->wf[(j + m) % w->size] <= noise->background))
			quiet = 0;
		else if(++quiet >= noise->gap)
			break;
	}
	int length = m - quiet + 1;
	if(m >= left || length >= noise->burst) return 0;
	debug("amp onset: isolated sound of %d samples, %.0f samples before the reference, skipped\n",
		length, left);
	return m + 1;
}

/**
 * @brief Find the onset of the lift sound of one beat.
 *
 * The eighth of a period before the reference is searched for the first crossing of
 * @p threshold, which is followed up to its local maximum. With a burst in @p noise, a
 * crossing whose sound falls back to the background within burst samples is an
 * isolated sound before the beat, not the unlocking: unlocking and impulse are one
 * continuous sound. It is skipped and the search goes on after its silence. Whatever
 * comes after a sound longer than that (such as the silence before the drop of a
 * pocket watch, however loud the drop is) does not matter.
 *
 * @return The distance from the onset to the reference in samples, -1 if none.
 */
static double amplitude_onset(const struct lift_envelope *w, int reference, double threshold,
	const struct onset_noise *noise)
{
	const double n = w->period / 8;
	const int skips = noise->burst > 0 && noise->gap > 0 ? AMP_ONSET_SKIPS : 0;
	int j = (int)floor(fmod(reference + 7 * w->period / 8, w->period));
	int i = 0;
	for(int skipped = 0;; skipped++) {
		/* The first crossing marks the detectable onset of the composite lift sound, normally near unlocking. */
		for(; i < n && !(w->wf[j] > threshold); i++)
			if(++j >= w->size) j = 0;
		if(i >= n) return -1;
		int sound = skipped < skips ? isolated_sound(w, noise, j, n - i) : 0;
		if(!sound) break;
		i += sound;
		j = (j + sound) % w->size;
	}
	double max = 0;
	/* Follow the rising envelope to a stable local maximum. */
	for(; i < n && w->wf[j] > max; i++) {
		max = w->wf[j];
		if(++j >= w->size) j = 0;
	}
	/* Convert the detected boundary into tic or toc lift time in samples. */
	return i < n ? n - i - 1 : -1;
}

/**
 * @brief Classify a pair of tic and toc lift times.
 *
 * @param tic_amp Receives the tic amplitude in degrees, 0 if the lift time is not positive.
 * @param toc_amp Receives the toc amplitude in degrees, 0 if the lift time is not positive.
 * @return DETECTION_STATUS_OK if both amplitudes are plausible and consistent.
 */
static enum detection_status amplitude_pair_status(double period, double la, double tic_lift,
	double toc_lift, double *tic_amp, double *toc_amp)
{
	*tic_amp = *toc_amp = 0;
	if(tic_lift <= 0 || toc_lift <= 0) return DETECTION_STATUS_AMPLITUDE_TOO_HIGH;
	/* Apply the sinusoidal relation between lift time, event period, and balance amplitude. */
	*tic_amp = la * .5 / sin(M_PI * tic_lift / period);
	*toc_amp = la * .5 / sin(M_PI * toc_lift / period);
	/* Accept only physically plausible and mutually consistent tic/toc amplitudes. */
	if(*tic_amp <= algorithm_parameters[ALG_AMP_MIN] ||
		*toc_amp <= algorithm_parameters[ALG_AMP_MIN])
		return DETECTION_STATUS_AMPLITUDE_TOO_LOW;
	if(*tic_amp >= 360 || *toc_amp >= 360) return DETECTION_STATUS_AMPLITUDE_TOO_HIGH;
	if(fabs(*tic_amp - *toc_amp) >= algorithm_parameters[ALG_AMP_DIFFERENCE])
		return DETECTION_STATUS_AMPLITUDE_INCONSISTENT;
	return DETECTION_STATUS_OK;
}

/* What the search of the amplitude needs to know of a waveform and a movement */
struct amplitude_search {
	struct processing_buffers *p;
	double la;
	struct lift_envelope wave;
	struct onset_noise noise;
	int radius;	      // of the search of the final pulses, samples
	double fall_fraction; // see struct fall_search
	/* Lift times of the accepted amplitude range; candidates are searched only where they
	 * can end such a lift time, with a margin because a group's first maximum precedes its peak. */
	double lift_min, lift_max;
	int margin;
	/* Lowest peak of a final pulse candidate, from the strongest sound of each beat */
	double tic_floor, toc_floor;
	/* Largest beat error the opposite beat search can produce: onsets that give more are wrong. */
	double be_limit;
	/* Why there is no amplitude, if no threshold gives one */
	enum detection_status rejection;
};

/* Distances in samples from the onset of each beat to its reference, negative if not found */
struct lift_onsets {
	double tic, toc;
};

/* Final pulses of tic and toc that give an acceptable amplitude */
struct lift_choice {
	int found;
	double difference;	 // between the amplitudes of tic and toc, degrees
	double tic_amp, toc_amp; // for a lift angle of one degree
	double tic_fall, toc_fall;
};

/* Keep the smoothed waveform for the graphs and for the trace */
static void keep_smooth_waveform(struct processing_buffers *p, const float *smooth_wf, int wf_size)
{
	float *saved_smooth = g_try_realloc_n(p->smooth_waveform, wf_size, sizeof(float));
	if(saved_smooth) {
		p->smooth_waveform = saved_smooth;
		memcpy(p->smooth_waveform, smooth_wf, wf_size * sizeof(float));
		p->smooth_count = wf_size;
	} else {
		p->smooth_count = 0;
		g_warning("Could not retain the smoothed waveform");
	}
	if(p->trace && wf_size <= p->sample_rate) {
		memcpy(algorithm_trace_smooth(p->trace), smooth_wf, wf_size * sizeof(float));
		p->trace->smooth_count = wf_size;
	}
}

/* Smooth the lift-sound envelope using the configured window. */
static void smooth_lift_envelope(struct processing_buffers *p, float *smooth_wf, int wf_size)
{
	int window = MAX(1, (int)(p->sample_rate * algorithm_parameters[ALG_AMP_SMOOTH] / 1000));
	for(int i = 0; i < window; i++)
		/* Extend the waveform circularly because a lift pulse may cross the period boundary. */
		p->waveform[i + wf_size] = p->waveform[i];
	smooth(p->waveform, smooth_wf, window, wf_size + window,
		algorithm_parameters[ALG_AMP_SMOOTH_STRENGTH]);
	keep_smooth_waveform(p, smooth_wf, wf_size);
}

/* The background level: the highest point in the quiet eighth of a period after each beat */
static double background_level(const struct processing_buffers *p, const struct lift_envelope *w)
{
	double max = 0;
	/* Evaluate tic and toc separately because the two pallet directions can have different acoustic levels. */
	for(int k = 0; k < 2; k++) {
		int j = floor(fmod((k ? p->tic : p->toc) + p->period / 8, p->period));
		for(int i = 0; i < p->period / 8; i++) {
			if(w->wf[j] > max) max = w->wf[j];
			if(++j >= w->size) j = 0;
		}
	}
	return max;
}

/* The initial detection threshold, from both global pulse strength and local background. */
static double initial_threshold(double glob_max, double background)
{
	double from_pulses = algorithm_parameters[ALG_AMP_INITIAL] / 100 * glob_max;
	double from_noise = algorithm_parameters[ALG_AMP_NOISE] * background;
	debug("amp threshold from %s\n", from_pulses > from_noise ? "global maximum" : "noise level");
	return fmax(from_pulses, from_noise);
}

static double candidate_floor(const struct lift_envelope *w, int reference, int radius)
{
	double strongest = 0;
	for(int i = -radius + 1; i < radius; i++) {
		double x = envelope_at(w, reference + i);
		if(x > strongest) strongest = x;
	}
	return strongest * AMP_CANDIDATE_FLOOR;
}

static double onsets_beat_error(const struct processing_buffers *p, struct lift_onsets onsets)
{
	return p->period / 2 - fabs(p->toc - p->tic + onsets.tic - onsets.toc);
}

/* The onsets also refine the beat error. If that beat error is beyond the range in which
 * the opposite beat was searched, an onset is in the noise before the beat: a higher
 * threshold has to find it. */
static int onsets_plausible(const struct amplitude_search *q, struct lift_onsets onsets)
{
	if(q->be_limit <= 0) return 1;
	double be = fabs(onsets_beat_error(q->p, onsets));
	if(!(be > q->be_limit)) return 1;
	debug("amp: onsets give a beat error of %.2f ms, beyond %.0f ms\n",
		be * 1000 / q->p->sample_rate, algorithm_parameters[ALG_BE_SEARCH]);
	return 0;
}

/* Two final pulses, as offsets from tic and toc, if they give an acceptable amplitude and
 * agree better than those of the choice */
static enum detection_status consider_pair(const struct amplitude_search *q, struct lift_onsets onsets,
	int tic_end, int toc_end, struct lift_choice *choice)
{
	const double period = q->p->period;
	double tic_lift = onsets.tic + tic_end, toc_lift = onsets.toc + toc_end;
	double tic_amp, toc_amp;
	enum detection_status status =
		amplitude_pair_status(period, q->la, tic_lift, toc_lift, &tic_amp, &toc_amp);
	debug("amp pair: tic %.2f ms = %.0f deg, toc %.2f ms = %.0f deg%s\n",
		1000 * tic_lift / q->p->sample_rate, tic_amp, 1000 * toc_lift / q->p->sample_rate,
		toc_amp, status == DETECTION_STATUS_OK ? "" : " (rejected)");
	if(status == DETECTION_STATUS_OK && fabs(tic_amp - toc_amp) < choice->difference) {
		choice->found = 1;
		choice->difference = fabs(tic_amp - toc_amp);
		choice->tic_amp = .5 / sin(M_PI * tic_lift / period);
		choice->toc_amp = .5 / sin(M_PI * toc_lift / period);
		choice->tic_fall = -tic_end;
		choice->toc_fall = -toc_end;
	}
	return status;
}

/* The strongest group of each beat in the whole search range decides the rejection
 * reason, so that it reports why the most visible pulses give no amplitude.
 * An acceptable strongest pair is a candidate even if it is outside the window. */
static void consider_strongest(
	struct amplitude_search *q, struct lift_onsets onsets, struct lift_choice *choice)
{
	struct fall_search f = {.wave = &q->wave,
		.reference = q->p->tic,
		.lo = -q->radius + 1,
		.hi = q->radius - 1,
		.radius = q->radius,
		.fraction = q->fall_fraction};
	int tic_end, toc_end;
	if(!amplitude_fall_candidates(&f, &tic_end, 1)) return;
	f.reference = q->p->toc;
	if(!amplitude_fall_candidates(&f, &toc_end, 1)) return;
	debug("amp: the strongest pulses\n");
	q->rejection = consider_pair(q, onsets, tic_end, toc_end, choice);
}

/* The candidate final pulses of a beat, only where they can end a plausible lift time:
 * the louder of two blocks is not always the last one. */
static int window_candidates(const struct amplitude_search *q, int reference, double onset,
	double min_peak, int ends[AMP_FALL_CANDIDATES])
{
	const struct fall_search f = {.wave = &q->wave,
		.reference = reference,
		.lo = (int)floor(q->lift_min - onset) - q->margin,
		.hi = (int)ceil(q->lift_max - onset) + q->margin,
		.radius = q->radius,
		.fraction = q->fall_fraction,
		.min_peak = min_peak};
	return amplitude_fall_candidates(&f, ends, AMP_FALL_CANDIDATES);
}

/* Both beats share one balance amplitude: take the pair of candidates that agrees best. */
static void consider_window(
	const struct amplitude_search *q, struct lift_onsets onsets, struct lift_choice *choice)
{
	int tic_ends[AMP_FALL_CANDIDATES], toc_ends[AMP_FALL_CANDIDATES];
	int tic_count = window_candidates(q, q->p->tic, onsets.tic, q->tic_floor, tic_ends);
	int toc_count = window_candidates(q, q->p->toc, onsets.toc, q->toc_floor, toc_ends);
	if(!tic_count || !toc_count) debug("amp: no final pulse group in the lift-time window\n");
	for(int a = 0; a < tic_count; a++)
		for(int b = 0; b < toc_count; b++)
			consider_pair(q, onsets, tic_ends[a], toc_ends[b], choice);
}

static void accept_choice(
	struct amplitude_search *q, struct lift_onsets onsets, const struct lift_choice *choice)
{
	struct processing_buffers *p = q->p;
	debug("amp: fall %.2f ms (tic), %.2f ms (toc) chosen\n",
		1000 * choice->tic_fall / p->sample_rate, 1000 * choice->toc_fall / p->sample_rate);
	/* Apply the sinusoidal relation between lift time, event period, and balance amplitude. */
	p->amp = (choice->tic_amp + choice->toc_amp) / 2;
	p->tic_pulse = onsets.tic;
	p->toc_pulse = onsets.toc;
	p->tic_fall_offset = choice->tic_fall;
	p->toc_fall_offset = choice->toc_fall;
	/* Refine beat error using the independently detected tic and toc lift times. */
	p->be = onsets_beat_error(p, onsets);
	debug("amp: be = %.1f\n", fabs(p->be) * 1000 / p->sample_rate);
	debug("amp = %f\n", q->la * p->amp);
	p->detection_status = DETECTION_STATUS_OK;
	if(p->trace) p->trace->threshold_accepted = 1;
}

/* The amplitude with these onsets. 0 if they give none. */
static int try_onsets(struct amplitude_search *q, struct lift_onsets onsets)
{
	if(onsets.tic < 0 || onsets.toc < 0) return 0;
	debug("amp tic pulse = %f\namp toc pulse = %f\n", 1000 * onsets.tic / q->p->sample_rate,
		1000 * onsets.toc / q->p->sample_rate);
	if(!onsets_plausible(q, onsets)) return 0;
	struct lift_choice choice = {.difference = INFINITY};
	consider_strongest(q, onsets, &choice);
	consider_window(q, onsets, &choice);
	if(choice.found)
		accept_choice(q, onsets, &choice);
	else if(q->rejection != DETECTION_STATUS_AMPLITUDE_NOT_FOUND)
		debug("amp rejected\n");
	return choice.found;
}

static struct lift_onsets find_onsets(
	const struct amplitude_search *q, double threshold, const struct onset_noise *noise)
{
	return (struct lift_onsets){
		.tic = amplitude_onset(&q->wave, q->p->tic, threshold, noise),
		.toc = amplitude_onset(&q->wave, q->p->toc, threshold, noise)};
}

/* The amplitude with the onsets above a threshold, separately because the two pallet
 * directions can have different acoustic levels: first without the isolated sounds before
 * the beat, then, if those give none, as they are found. 0 if none gives one. */
static int try_threshold(struct amplitude_search *q, double threshold)
{
	struct algorithm_trace *trace = q->p->trace;
	if(trace) {
		trace->threshold = threshold;
		trace->threshold_valid = 1;
	}
	struct lift_onsets skipping = find_onsets(q, threshold, &q->noise);
	if(try_onsets(q, skipping)) return 1;
	const struct onset_noise any_sound = {0};
	struct lift_onsets all = find_onsets(q, threshold, &any_sound);
	if(skipping.tic == all.tic && skipping.toc == all.toc) return 0;
	debug("amp: with the isolated sounds\n");
	return try_onsets(q, all);
}

/* Everything that does not depend on the threshold */
static struct amplitude_search amplitude_search_new(
	struct processing_buffers *p, double la, const struct lift_envelope *w, double background)
{
	struct amplitude_search q = {.p = p,
		.la = la,
		.wave = *w,
		.radius = (int)floor(p->period / 8),
		.fall_fraction = algorithm_parameters[ALG_AMP_FALL_THRESHOLD] / 100,
		.lift_min = amplitude_lift_samples(p->period, la, 360),
		.lift_max = amplitude_lift_samples(
			p->period, la, algorithm_parameters[ALG_AMP_MIN]),
		.margin = (int)ceil(p->sample_rate * AMP_WINDOW_MARGIN_MS / 1000),
		.be_limit = p->sample_rate * algorithm_parameters[ALG_BE_SEARCH] / 1000,
		.rejection = DETECTION_STATUS_AMPLITUDE_NOT_FOUND};
	q.tic_floor = candidate_floor(w, p->tic, q.radius);
	q.toc_floor = candidate_floor(w, p->toc, q.radius);
	q.noise = (struct onset_noise){.background = background,
		.gap = (int)ceil(p->sample_rate * algorithm_parameters[ALG_AMP_ONSET_GAP] / 1000),
		.burst = (int)floor(
			q.lift_min * algorithm_parameters[ALG_AMP_ONSET_BURST] / 100)};
	return q;
}

/**
 * @brief Estimate balance amplitude from acoustic lift time.
 *
 * For each tic and toc, measure between the early lift pulse and the first local maximum
 * in the final pulse group, then relate that interval to sinusoidal balance motion.
 *
 * @param p Processing context.
 * @param la Movement lift angle in degrees.
 */
static void compute_amplitude(struct processing_buffers *p, double la)
{
	int wf_size = ceil(p->period);
	float smooth_wf[wf_size];
	smooth_lift_envelope(p, smooth_wf, wf_size);

	p->amp = -1;
	p->tic_pulse = p->toc_pulse = -1;
	p->tic_fall_offset = p->toc_fall_offset = 0;
	const struct lift_envelope wave = {.wf = smooth_wf, .size = wf_size, .period = p->period};
	double background = background_level(p, &wave);
	double glob_max = vmax(smooth_wf, 0, wf_size, NULL);
	struct amplitude_search q = amplitude_search_new(p, la, &wave, background);
	if(q.radius < 1) {
		p->detection_status = q.rejection;
		debug("amp failed: period too short\n");
		return;
	}
	double threshold = initial_threshold(glob_max, background);
	/* Try progressively higher thresholds until both directions produce plausible amplitudes. */
	while(threshold < algorithm_parameters[ALG_AMP_LIMIT] / 100 * glob_max) {
		debug("amp threshold = %f%% glob max\n", threshold * 100 / glob_max);
		if(try_threshold(&q, threshold)) return;
		double next = threshold * algorithm_parameters[ALG_AMP_STEP];
		if(next <= threshold) break;
		threshold = next;
	}
	p->detection_status = q.rejection;
	debug("amp failed\n");
}

/**
 * @brief Allocate time-base calibration storage.
 *
 * The arrays hold observation times, signal phases, and absolute event positions.
 *
 * @param cd Calibration state to initialize.
 */
void setup_cal_data(struct calibration_data *cd)
{
	cd->size = (int)algorithm_parameters[ALG_CAL_COUNT];
	cd->times = tg_malloc(cd->size * sizeof(double));
	cd->phases = tg_malloc(cd->size * sizeof(double));
	cd->events = tg_malloc(cd->size * sizeof(uint64_t));
}

/**
 * @brief Release time-base calibration storage.
 *
 * The observation arrays allocated by setup_cal_data() are released.
 *
 * @param cd Calibration state to destroy.
 */
void cal_data_destroy(struct calibration_data *cd)
{
	free(cd->times);
	free(cd->phases);
	free(cd->events);
}

/**
 * @brief Extract one phase observation from the calibration waveform.
 *
 * The reference pulse must lie near the center of the folded second. Its rising edge defines
 * the phase used to measure audio-clock drift.
 *
 * @param p Processing context.
 * @param cd Calibration observation set.
 * @return Zero when an observation is accepted; nonzero if lock or edge detection fails.
 */
static int add_sample_cal(struct processing_buffers *p, struct calibration_data *cd)
{
	int i;
	double phase = -1;
	int lock_low = (int)(p->sample_rate * algorithm_parameters[ALG_CAL_LOCK_LOW] / 100);
	int lock_high = (int)(p->sample_rate * algorithm_parameters[ALG_CAL_LOCK_HIGH] / 100);
	/* Require the calibration pulse to lie near the center of the folded second. */
	if(p->waveform_max_i < lock_low || p->waveform_max_i > lock_high) {
		debug("unable to lock on signal\n");
		return 1;
	}
	double maxa = vmax(p->waveform, 0, p->sample_rate / 4, NULL);
	double maxb = vmax(p->waveform, p->sample_rate * 3 / 4, p->sample_rate, NULL);
	double max = fmax(maxa, maxb);
	/* Place the rising-edge threshold above the surrounding maxima. */
	double thd = max + (p->waveform_max - max) * algorithm_parameters[ALG_CAL_EDGE] / 100;
	for(i = p->sample_rate / 4; i <= p->waveform_max_i; i++) {
		if(p->waveform[i] > thd) {
			/* Require the calibration pulse to lie near the center of the folded second. */
			if(i > lock_low)
				/* Convert the selected edge into fractional-second phase. */
				phase = fmod((p->timestamp + p->phase + i) / p->sample_rate, 1.);
			break;
		}
	}
	if(phase < 0) {
		debug("unable to find rising edge\n");
		return 1;
	}
	debug("Phase = %f\n", phase);
	if(cd->wp < cd->size) {
		if(cd->wp == 0) cd->start_time = p->timestamp;
		double time = (double)(p->timestamp - cd->start_time) / p->sample_rate;
		/* Keep at least the configured interval between phase observations. */
		if(cd->wp == 0 ||
			time > cd->times[cd->wp - 1] + algorithm_parameters[ALG_CAL_INTERVAL]) {
			cd->times[cd->wp] = time;
			cd->phases[cd->wp] = phase;
			cd->events[cd->wp] = (p->timestamp - p->timestamp % p->sample_rate) +
				(uint64_t)floor(phase * p->sample_rate);
			cd->wp++;
		}
	}
	return 0;
}

/* At least three observations, in order, with phases of a fraction of a second */
static int calibration_observations_valid(const struct calibration_data *cd)
{
	if(cd->wp < 3 || cd->wp > cd->size || !cd->times || !cd->phases) return 0;
	for(int i = 0; i < cd->wp; i++) {
		if(!isfinite(cd->times[i]) || !isfinite(cd->phases[i])) return 0;
		if(cd->phases[i] < 0 || cd->phases[i] >= 1) return 0;
		if(i && cd->times[i] <= cd->times[i - 1]) return 0;
	}
	return 1;
}

/* Half a second away from the circular mean phase: where the phases are unwrapped */
static double calibration_phase_origin(const struct calibration_data *cd)
{
	double x = 0, y = 0;
	for(int i = 0; i < cd->wp; i++) {
		x += cos(cd->phases[i] * 2 * M_PI);
		y += sin(cd->phases[i] * 2 * M_PI);
	}
	return (atan2(y, x) - M_PI) / (2 * M_PI);
}

/* Covariance terms of the phases on the times */
struct calibration_covariance {
	double xx, xy, yy;
};

static struct calibration_covariance calibration_covariance(const struct calibration_data *cd)
{
	const int count = cd->wp;
	double c = calibration_phase_origin(cd);
	double x_av = 0, y_av = 0;
	for(int i = 0; i < count; i++) {
		x_av += cd->times[i];
		y_av += fmod(cd->phases[i] - c, 1);
	}
	x_av /= count;
	y_av /= count;
	struct calibration_covariance v = {0};
	for(int i = 0; i < count; i++) {
		double x = cd->times[i] - x_av;
		double y = fmod(cd->phases[i] - c, 1) - y_av;
		v.xx += x * x;
		v.xy += x * y;
		v.yy += y * y;
	}
	return v;
}

/* What the line does not explain, 0 if it is negative only by rounding. 0 in *valid if there
 * is no line through the observations. */
static double calibration_determinant(const struct calibration_covariance *v, int *valid)
{
	*valid = 0;
	if(!isfinite(v->xx) || !isfinite(v->xy) || !isfinite(v->yy) || v->xx <= 0) return 0;
	double determinant = v->xx * v->yy - v->xy * v->xy;
	double scale = fmax(fabs(v->xx * v->yy), fabs(v->xy * v->xy));
	if(!isfinite(determinant)) return 0;
	if(determinant < 0 && determinant < -DBL_EPSILON * scale * 16) return 0;
	*valid = 1;
	return determinant < 0 ? 0 : determinant;
}

static int calibration_in_range(double calibration)
{
	return isfinite(calibration) && calibration >= MIN_CAL / 10.0 &&
		calibration <= MAX_CAL / 10.0;
}

/**
 * @brief Estimate audio time-base correction from accepted phase observations.
 *
 * The regression is calculated from a local unwrapped view of the phases, so asking for an
 * intermediate estimate never changes the observations used by later calibration cycles.
 *
 * @param cd Calibration observations.
 * @param estimate Receives the fit and the observation span.
 * @return Nonzero when at least three valid observations produce a bounded finite fit.
 */
int estimate_calibration(const struct calibration_data *cd, struct calibration_estimate *estimate)
{
	if(!cd || !estimate) return 0;
	memset(estimate, 0, sizeof(*estimate));
	if(!calibration_observations_valid(cd)) return 0;
	const int count = cd->wp;
	/* Linear regression of the unwrapped phases */
	const struct calibration_covariance v = calibration_covariance(cd);
	int valid;
	double determinant = calibration_determinant(&v, &valid);
	if(!valid) return 0;

	double calibration = v.xy * 3600 * 24 / v.xx;
	double uncertainty = sqrt(determinant / (count - 2)) / v.xx * 3600 * 24;
	double duration = cd->times[count - 1] - cd->times[0];
	if(!calibration_in_range(calibration) || !isfinite(uncertainty)) return 0;
	if(!isfinite(duration) || duration <= 0) return 0;

	estimate->calibration = calibration;
	estimate->uncertainty = uncertainty;
	estimate->duration = duration;
	estimate->observations = count;
	return 1;
}

/**
 * @brief Finalize calibration using the same regression as provisional estimates.
 *
 * @param cd Completed calibration observation set.
 */
static void compute_cal(struct calibration_data *cd)
{
	struct calibration_estimate estimate;
	if(!estimate_calibration(cd, &estimate)) {
		cd->state = -1;
		return;
	}
	cd->calibration = estimate.calibration;
	debug("Calibration result: %f s/d +- %f\n", cd->calibration, estimate.uncertainty);
	cd->state = estimate.uncertainty < algorithm_parameters[ALG_CAL_PRECISION] ? 1 : -1;
}

/**
 * @brief Run the complete mechanical-watch analysis pipeline.
 *
 * The pipeline conditions the recording, measures tic-to-tic period and rate stability,
 * separates tic and toc, estimates beat error and amplitude, and locates individual events for
 * the trace.
 *
 * @param p Processing context.
 * @param bph Nominal beats per hour, or zero for automatic detection.
 * @param la Lift angle in degrees.
 * @param light Nonzero to skip sustained-noise suppression.
 */
void process_period(struct processing_buffers *p, int bph, int light)
{
	/* Clear any alternative period candidate from the previous processing block. */
	p->candidate_period = 0;
	trace_begin(p, light);
	p->smooth_count = 0;
	p->period_ready = 0;
	p->detection_status = DETECTION_STATUS_NO_WAVEFORM;
	/* Condition the audio and calculate its autocorrelation. */
	prepare_data(p, !light);
	/* Measure the interval between consecutive equivalent tic or toc events. */
	p->ready = !compute_period(p, bph);
	/* Limit the period with the configured multiplier, using typical BPH when guessing. */
	const int min_bph = bph ? bph : TYP_BPH;
	/* Reject periods more than 20 percent slower than the configured or typical beat rate. */
	const int max_period =
		(int)(algorithm_parameters[ALG_PERIOD_LIMIT] * 7200 * p->sample_rate / min_bph);
	/* Reject periods more than 20 percent slower than the configured or typical beat rate. */
	if(p->ready && p->period >= max_period) {
		debug("Detected period too long\n");
		p->ready = 0;
		p->detection_status = DETECTION_STATUS_PERIOD_TOO_LONG;
	}
	if(!p->ready && bph) p->candidate_period = estimate_period(p);
	if(!p->ready) {
		/* Measure the interval between consecutive equivalent tic or toc events. */
		debug("abort after compute_period()\n");
		return;
	}
	p->period_ready = 1;
	/* Fold repeated beats into one representative tic/toc cycle. */
	prepare_waveform(p);
	/* Separate tic from toc and calculate their timing asymmetry. */
	p->ready = !compute_parameters(p);
	if(!p->ready) p->detection_status = DETECTION_STATUS_NO_BEAT;
	if(bph && !p->ready) p->candidate_period = estimate_period(p);
	if(bph && p->ready && p->sigma > p->period * algorithm_parameters[ALG_PERIOD_SIGMA])
		p->candidate_period = estimate_period(p);
	if(!p->ready) {
		/* Separate tic from toc and calculate their timing asymmetry. */
		debug("abort after compute_parameters()\n");
		p->tic = p->toc = 0;
		p->tic_pulse = p->toc_pulse = -1;
		p->amp = -1;
		p->be = 0;
		memset(p->events, 0, EVENTS_MAX * sizeof(*p->events));
		memset(p->events_tictoc, 0, EVENTS_MAX * sizeof(*p->events_tictoc));
		return;
	}
	trace_set_tic(p);
}

void process_beats(struct processing_buffers *p, double la)
{
	if(!p->ready) return;
	/* Measure acoustic lift times and infer balance amplitude from the configured lift angle. */
	compute_amplitude(p, la);
	/* Locate individual tic and toc occurrences for the trace. */
	locate_events(p);
}

void process(struct processing_buffers *p, int bph, double la, int light)
{
	process_period(p, bph, light);
	process_beats(p, la);
}

/* The latest beat at or before now of those one period apart, one of them at last */
static uint64_t latest_beat(uint64_t last, uint64_t now, double period)
{
	if(now <= last) return last;
	return last + (uint64_t)round(floor((now - last) / period) * period);
}

/* See algo.h */
void track_beats(struct processing_buffers *t, const struct processing_buffers *p, int light)
{
	t->events[0] = 0;
	t->period = p->period;
	if(t->timestamp <= t->events_from) return;
	/* The representative beat of p, and where its tic and toc are in it */
	memcpy(t->waveform, p->waveform, 2 * p->sample_rate * sizeof(float));
	t->tic = p->tic;
	t->toc = p->toc;
	t->tic_pulse = p->tic_pulse;
	t->toc_pulse = p->toc_pulse;
	t->last_tic = latest_beat(p->last_tic, t->timestamp, p->period);
	t->last_toc = latest_beat(p->last_toc, t->timestamp, p->period);
	prepare_envelope(t, !light);
	/* The last slice of audio correlated with the beats goes on past the samples */
	memset(t->samples + t->sample_count, 0, t->sample_count * sizeof(float));
	locate_events(t);
}

/**
 * @brief Test whether a 7200 BPH calibration reference is detectable.
 *
 * The normal conditioning and period detector are used with the fixed calibration beat rate.
 *
 * @param p Processing context.
 * @return Result returned by compute_period().
 */
int test_cal(struct processing_buffers *p)
{
	g_clear_pointer(&p->trace, g_free);
	g_clear_pointer(&p->debug, g_free);
	p->trace_failed = 0;
	p->smooth_count = 0;
	prepare_data(p, 0);
	return compute_period(p, 7200);
}

/**
 * @brief Process one calibration block and update time-base correction.
 *
 * A phase observation is collected from each valid block; regression is performed when the
 * observation set is complete.
 *
 * @param p Processing context.
 * @param cd Calibration state.
 * @return Zero on success; nonzero if the calibration signal cannot be processed.
 */
int process_cal(struct processing_buffers *p, struct calibration_data *cd)
{
	g_clear_pointer(&p->trace, g_free);
	g_clear_pointer(&p->debug, g_free);
	p->trace_failed = 0;
	p->smooth_count = 0;
	prepare_data(p, 0);
	if(compute_period(p, 7200)) {
		debug("abort after compute_period()\n");
		return 1;
	}
	prepare_waveform_cal(p);
	if(add_sample_cal(p, cd)) return 1;
	if(cd->wp == cd->size && cd->state == 0) compute_cal(cd);
	return 0;
}
