#include <assert.h>
#include <math.h>

#include "../src/core/algo.c"

double algorithm_parameters[ALG_COUNT];

void print_debug(char *format, ...)
{
	UNUSED(format);
}

static cairo_surface_t *render_test_waveform(
	struct snapshot *snapshot, const struct waveform_options *options)
{
	cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 800, 200);
	cairo_t *cr = cairo_create(surface);
	render_waveform(cr, 800, 200, snapshot, options, render_theme_get(RENDER_SCREEN));
	assert(cairo_status(cr) == CAIRO_STATUS_SUCCESS);
	cairo_destroy(cr);
	cairo_surface_flush(surface);
	return surface;
}

static int same_image(cairo_surface_t *a, cairo_surface_t *b)
{
	int stride = cairo_image_surface_get_stride(a);
	return !memcmp(cairo_image_surface_get_data(a), cairo_image_surface_get_data(b),
		stride * cairo_image_surface_get_height(a));
}

static int amplitude_pixel(cairo_surface_t *surface, int x, int y)
{
	uint32_t pixel;
	const unsigned char *data = cairo_image_surface_get_data(surface);
	memcpy(&pixel, data + y * cairo_image_surface_get_stride(surface) + 4 * x, sizeof(pixel));
	struct render_rgb color = render_theme_get(RENDER_SCREEN)->amp;
	return abs((int)((pixel >> 16) & 255) - (int)lround(color.r * 255)) <= 1 &&
		abs((int)((pixel >> 8) & 255) - (int)lround(color.g * 255)) <= 1 &&
		abs((int)(pixel & 255) - (int)lround(color.b * 255)) <= 1;
}

static void fill_signal(struct processing_buffers *p)
{
	for(int i = 0; i < p->sample_count; i++)
		p->samples[i] = (float)(.02 * sin(i * .17) + (i == 1500 ? 8 : 0));
}

static void test_fall_interval(void)
{
	struct processing_buffers p = {0};
	p.sample_rate = 48000;
	p.period = 12000;
	p.waveform = calloc(24000, sizeof(float));
	assert(p.waveform);
	p.tic = 3000;
	p.toc = 9000;
	for(int k = 0; k < 2; k++) {
		int ref = k ? p.toc : p.tic;
		p.waveform[ref - 484] = 4;
		p.waveform[ref - 483] = 6;
		p.waveform[ref - 482] = 8;
		p.waveform[ref - 481] = 2;
		for(int i = 0; i <= 7; i++)
			p.waveform[ref - 55 + i] = 5 + 11.0f * i / 7;
		for(int i = 1; i <= 24; i++)
			p.waveform[ref - 48 + i] = 16 - 6.0f * i / 24;
		for(int i = 1; i <= 24; i++)
			p.waveform[ref - 24 + i] = 10 + 10.0f * i / 24;
	}
	algorithm_parameters[ALG_AMP_SMOOTH_STRENGTH] = 0;
	algorithm_parameters[ALG_AMP_FALL_THRESHOLD] = 20;
	algorithm_parameters[ALG_AMP_MIN] = 135;
	compute_amplitude(&p, 51);
	assert(p.detection_status == DETECTION_STATUS_OK);
	assert(p.tic_pulse == 480 && p.toc_pulse == 480);
	assert(p.tic_fall_offset == 48 && p.toc_fall_offset == 48);
	assert(fabs(51 * p.amp - 225.96) < .1);
	g_free(p.smooth_waveform);
	free(p.waveform);
}

static void test_tic_toc_tracking(void)
{
	struct processing_buffers reference = {
		.period = 1000,
		.previous_period = 1000,
		.last_tic = 998,
		.last_toc = 498,
	};
	/* The raw positions cross the phase origin, but the crossed pairing is closer. */
	assert(swap_tic_toc_for_tracking(&reference, 503, 3, 0));
	assert(!swap_tic_toc_for_tracking(&reference, 1002, 502, 1));

	/* Ambiguous candidates keep the established polarity instead of using phase fallback. */
	reference.last_tic = 0;
	reference.last_toc = 500;
	assert(!swap_tic_toc_for_tracking(&reference, 250, 750, 1));

	/* A materially different period cannot reuse stale parity. */
	reference.previous_period = 800;
	reference.last_tic = 998;
	reference.last_toc = 498;
	assert(!swap_tic_toc_for_tracking(&reference, 503, 3, 1));
	/* With no established reference, use the phase estimate. */
	reference.previous_period = 0;
	assert(swap_tic_toc_for_tracking(&reference, 503, 3, 1));
}

static void test_tracking_uses_published_buffer(void)
{
	struct processing_buffers buffers[NSTEPS] = {0};
	algorithm_parameters[ALG_PERIOD_SIGMA] = .0001;
	buffers[NSTEPS - 2].ready = 1;
	buffers[NSTEPS - 2].period = 1000;
	buffers[NSTEPS - 2].sigma = .01;
	buffers[NSTEPS - 1].ready = 1;
	buffers[NSTEPS - 1].period = 1000;
	buffers[NSTEPS - 1].sigma = .2;
	assert(select_best_ready_buffer(buffers) == NSTEPS - 2);
}

/* geckota_jumping: the 8 s window took each beat for a period (a harmonic) while the shorter ones
 * kept the beat rate. Chosen as the longest, it gave events between the beats and swapped tic
 * and toc in the paperstrip. */
static void test_harmonic_window_rejected(void)
{
	struct processing_buffers buffers[NSTEPS] = {0};
	algorithm_parameters[ALG_PERIOD_SIGMA] = .001;
	for(int i = 0; i < NSTEPS; i++) {
		buffers[i].ready = 1;
		buffers[i].period = 16000;
		buffers[i].sigma = 1;
	}
	buffers[NSTEPS - 1].period = 8000;
	reject_inconsistent_periods(buffers, 15998);
	assert(!buffers[NSTEPS - 1].ready);
	assert(buffers[NSTEPS - 1].detection_status == DETECTION_STATUS_UNSTABLE);
	assert(select_best_ready_buffer(buffers) == NSTEPS - 2);

	/* None agrees with the cycles before: a new beat rate, taken as always */
	for(int i = 0; i < NSTEPS; i++) {
		buffers[i].ready = 1;
		buffers[i].period = 12000;
	}
	reject_inconsistent_periods(buffers, 16000);
	assert(select_best_ready_buffer(buffers) == NSTEPS - 1);
	/* Nor without cycles before */
	buffers[NSTEPS - 1].period = 6000;
	reject_inconsistent_periods(buffers, 0);
	assert(buffers[NSTEPS - 1].ready);
}

/* Unlock, impulse and drop blocks as in patek324_DU_30min: the tic's impulse block is louder
 * than its drop block, and the toc's reference sits on the impulse block. Each drop block has a
 * double maximum, so its first maximum must be the endpoint. */
static void test_louder_middle_block(void)
{
	struct processing_buffers p = {0};
	p.sample_rate = 48000;
	p.period = 12000;
	p.waveform = calloc(24000, sizeof(float));
	assert(p.waveform);
	p.tic = 3000;
	p.toc = 9000;
	float *w = p.waveform;
	/* Unlocking: peak 409 samples before the tic reference, so the tic pulse is 407 samples. */
	w[p.tic - 411] = 4;
	w[p.tic - 410] = 6;
	w[p.tic - 409] = 8;
	w[p.tic - 408] = 2;
	/* Impulse block, louder than the drop block. */
	for(int d = -5; d <= 5; d++)
		w[p.tic - 270 + d] = 30 - 4 * abs(d);
	/* Drop block at the reference: first maximum at -6, highest maximum at 0. */
	const float tic_drop[] = {9, 11, 13, 14, 15, 14, 13, 12, 16, 18, 20};
	for(int i = 0; i < 11; i++)
		w[p.tic - 10 + i] = tic_drop[i];
	/* Toc: unlocking 139 samples before the reference (pulse 137), impulse block at the reference. */
	w[p.toc - 141] = 4;
	w[p.toc - 140] = 6;
	w[p.toc - 139] = 8;
	w[p.toc - 138] = 2;
	for(int d = -5; d <= 5; d++)
		w[p.toc + d] = 18 - 2 * abs(d);
	/* Drop block 258..270 samples later: first maximum at +264, highest maximum at +270. */
	const float toc_drop[] = {10, 13, 16, 18, 19, 19.5, 20, 18, 16, 15, 20, 23, 25};
	for(int i = 0; i < 13; i++)
		w[p.toc + 258 + i] = toc_drop[i];

	algorithm_parameters[ALG_AMP_SMOOTH] = 1;
	algorithm_parameters[ALG_AMP_SMOOTH_STRENGTH] = 0;
	algorithm_parameters[ALG_AMP_FALL_THRESHOLD] = 40;
	algorithm_parameters[ALG_AMP_INITIAL] = 1;
	algorithm_parameters[ALG_AMP_NOISE] = 1.4;
	algorithm_parameters[ALG_AMP_LIMIT] = 20;
	algorithm_parameters[ALG_AMP_STEP] = 1.4;
	algorithm_parameters[ALG_AMP_MIN] = 135;
	algorithm_parameters[ALG_AMP_DIFFERENCE] = 60;

	/* The strongest groups alone (impulse block for the tic) give an impossible amplitude. */
	int ends[AMP_FALL_CANDIDATES];
	const struct lift_envelope wave = {.wf = w, .size = 12000, .period = 12000};
	const struct fall_search tic_search = {.wave = &wave,
		.reference = p.tic,
		.lo = -1499,
		.hi = 1499,
		.radius = 1500,
		.fraction = .4};
	struct fall_search toc_search = tic_search;
	toc_search.reference = p.toc;
	assert(amplitude_fall_candidates(&tic_search, ends, AMP_FALL_CANDIDATES) == 2 &&
		ends[0] == -270 && ends[1] == -6);
	assert(amplitude_fall_candidates(&toc_search, ends, AMP_FALL_CANDIDATES) == 2 &&
		ends[0] == 264 && ends[1] == 0);

	compute_amplitude(&p, 52);
	assert(p.detection_status == DETECTION_STATUS_OK);
	assert(p.tic_pulse == 407 && p.toc_pulse == 137);
	assert(p.tic_fall_offset == 6 && p.toc_fall_offset == -264);
	/* Both lift times are 401 samples: 26 / sin(pi * 401 / 12000) = 248.0 degrees. */
	double expected = 26 / sin(M_PI * 401 / 12000);
	assert(fabs(52 * p.amp - expected) < 1e-9);
	assert(fabs(expected - 248.0) < .5);

	double amp = p.amp, be = fabs(p.be);
	int tic = p.tic, toc = p.toc;
	p.tic = toc;
	p.toc = tic;
	compute_amplitude(&p, 52);
	assert(p.detection_status == DETECTION_STATUS_OK);
	assert(p.tic_pulse == 137 && p.toc_pulse == 407);
	assert(fabs(p.amp - amp) < 1e-9 && fabs(fabs(p.be) - be) < 1e-9);
	p.tic = tic;
	p.toc = toc;
	compute_amplitude(&p, 52);

	/* An impulse block three times louder than the drop block hides the drop block from a search
	 * over the whole range (it is below 40% of the strongest group), but not from the search in
	 * the window of plausible lift times. */
	for(int d = -5; d <= 5; d++)
		w[p.tic - 270 + d] = 60 - 8 * abs(d);
	assert(amplitude_fall_candidates(&tic_search, ends, AMP_FALL_CANDIDATES) == 1 &&
		ends[0] == -270);
	compute_amplitude(&p, 52);
	assert(p.detection_status == DETECTION_STATUS_OK);
	assert(p.tic_pulse == 407 && p.toc_pulse == 137);
	assert(p.tic_fall_offset == 6 && p.toc_fall_offset == -264);
	assert(fabs(52 * p.amp - expected) < 1e-9);

	/* Without a plausible final pulse, the strongest groups still give the reason. */
	for(int i = 0; i < 11; i++)
		w[p.tic - 10 + i] = 0;
	compute_amplitude(&p, 52);
	assert(p.amp < 0 && p.detection_status == DETECTION_STATUS_AMPLITUDE_TOO_HIGH);
	g_free(p.smooth_waveform);
	free(p.waveform);
}

/* Noise before the toc: at the first thresholds the toc onset is found on a noise spike 1400
 * samples before the reference, and a noise bump lies where such an onset would end a plausible
 * lift time. Neither may give the amplitude or the beat error. */
static void test_noise_before_beat(void)
{
	struct processing_buffers p = {0};
	p.sample_rate = 48000;
	p.period = 12000;
	p.waveform = calloc(24000, sizeof(float));
	assert(p.waveform);
	p.tic = 3000;
	p.toc = 9000;
	float *w = p.waveform;
	/* Both beats: unlocking peak 409 samples before the reference (pulse 407), drop block at
	 * the reference with its first maximum 6 samples before it. Lift 401 samples, 248 deg. */
	const float drop[] = {9, 11, 13, 14, 15, 14, 13, 12, 16, 18, 20};
	for(int k = 0; k < 2; k++) {
		int ref = k ? p.toc : p.tic;
		w[ref - 411] = 4;
		w[ref - 410] = 6;
		w[ref - 409] = 8;
		w[ref - 408] = 2;
		for(int i = 0; i < 11; i++)
			w[ref - 10 + i] = drop[i];
	}
	algorithm_parameters[ALG_AMP_SMOOTH] = 1;
	algorithm_parameters[ALG_AMP_SMOOTH_STRENGTH] = 0;
	algorithm_parameters[ALG_AMP_FALL_THRESHOLD] = 40;
	algorithm_parameters[ALG_AMP_INITIAL] = 1;
	algorithm_parameters[ALG_AMP_NOISE] = 1.4;
	algorithm_parameters[ALG_AMP_LIMIT] = 20;
	algorithm_parameters[ALG_AMP_STEP] = 1.4;
	algorithm_parameters[ALG_AMP_MIN] = 135;
	algorithm_parameters[ALG_AMP_DIFFERENCE] = 60;
	double expected = 26 / sin(M_PI * 401 / 12000);

	/* A weak spike and a weak bump: the bump is below a quarter of the toc's strongest sound,
	 * so it is no candidate, the threshold rises above the spike and the real onset is found. */
	w[p.toc - 1401] = .5f;
	w[p.toc - 1400] = .6f;
	w[p.toc - 1399] = .5f;
	w[p.toc - 901] = .4f;
	w[p.toc - 900] = .7f;
	w[p.toc - 899] = .4f;
	algorithm_parameters[ALG_BE_SEARCH] = 0; // beat error check off: the floor alone
	compute_amplitude(&p, 52);
	assert(p.detection_status == DETECTION_STATUS_OK);
	assert(p.tic_pulse == 407 && p.toc_pulse == 407);
	assert(p.tic_fall_offset == 6 && p.toc_fall_offset == 6);
	assert(fabs(52 * p.amp - expected) < 1e-9);
	assert(fabs(p.be) < 1e-9);

	/* A strong spike, above every threshold tried, and a bump above the floor. Without the beat
	 * error check, the bump pairs with the tic: 200 deg against 248 deg, and a beat error of
	 * 991 samples (20.6 ms). With it, the onsets are refused and there is no amplitude. */
	w[p.toc - 1401] = 5;
	w[p.toc - 1400] = 7;
	w[p.toc - 1399] = 5;
	w[p.toc - 901] = 2;
	w[p.toc - 900] = 6;
	w[p.toc - 899] = 2;
	compute_amplitude(&p, 52);
	assert(p.detection_status == DETECTION_STATUS_OK && p.toc_pulse == 1398);
	algorithm_parameters[ALG_BE_SEARCH] = 20;
	compute_amplitude(&p, 52);
	assert(p.amp < 0 && p.detection_status != DETECTION_STATUS_OK);
	algorithm_parameters[ALG_BE_SEARCH] = 0;
	g_free(p.smooth_waveform);
	free(p.waveform);
}

/* Isolated sounds before the onset (amplitude_onset): a sound before the beat that falls
 * back to the background for a while is skipped, the unlocking that goes on into the
 * impulse is kept, whatever comes later and however loud the drop is. */
static void set_onset_parameters(double gap_ms, double burst_pct)
{
	algorithm_parameters[ALG_AMP_SMOOTH] = 1;
	algorithm_parameters[ALG_AMP_SMOOTH_STRENGTH] = 0;
	algorithm_parameters[ALG_AMP_FALL_THRESHOLD] = 40;
	algorithm_parameters[ALG_AMP_INITIAL] = 1;
	algorithm_parameters[ALG_AMP_NOISE] = 1.4;
	algorithm_parameters[ALG_AMP_LIMIT] = 20;
	algorithm_parameters[ALG_AMP_STEP] = 1.4;
	algorithm_parameters[ALG_AMP_MIN] = 135;
	algorithm_parameters[ALG_AMP_DIFFERENCE] = 60;
	algorithm_parameters[ALG_BE_SEARCH] = 20;
	algorithm_parameters[ALG_AMP_ONSET_GAP] = gap_ms;
	algorithm_parameters[ALG_AMP_ONSET_BURST] = burst_pct;
}

static void test_isolated_onset(void)
{
	struct processing_buffers p = {0};
	p.sample_rate = 48000;
	p.period = 12000;
	p.tic = 3000;
	p.toc = 9000;
	/* Both lift times are 401 samples: 26 / sin(pi * 401 / 12000) = 248.0 degrees */
	double expected = 26 / sin(M_PI * 401 / 12000);
	const float drop[] = {9, 11, 13, 14, 15, 14, 13, 12, 16, 18, 20};

	/* As ym42_DD_30min: the unlocking (peak 409 samples before the reference) goes on as
	 * the impulse up to the drop. The tic's impulse has a dip shorter than the gap; the toc
	 * has a loud click 700 samples before its reference, alone in the silence. */
	p.waveform = calloc(24000, sizeof(float));
	assert(p.waveform);
	float *w = p.waveform;
	for(int k = 0; k < 2; k++) {
		int ref = k ? p.toc : p.tic;
		w[ref - 411] = 4;
		w[ref - 410] = 6;
		w[ref - 409] = 8;
		for(int i = -408; i <= -11; i++)
			w[ref + i] = 3;
		for(int i = 0; i < 11; i++)
			w[ref - 10 + i] = drop[i];
	}
	for(int i = -400; i < -400 + 24; i++) // 0.5 ms
		w[p.tic + i] = 0;
	w[p.toc - 701] = 2;
	w[p.toc - 700] = 5;
	w[p.toc - 699] = 2;

	/* Without the check, the click is the toc onset at every threshold (it is above
	 * the ceiling): no consistent amplitude */
	set_onset_parameters(1, 0);
	compute_amplitude(&p, 52);
	assert(p.amp < 0 && p.detection_status != DETECTION_STATUS_OK);
	/* With it, the click (3 samples, then 1 ms of background) is skipped */
	set_onset_parameters(1, 40);
	compute_amplitude(&p, 52);
	assert(p.detection_status == DETECTION_STATUS_OK);
	assert(p.tic_pulse == 407 && p.toc_pulse == 407);
	assert(p.tic_fall_offset == 6 && p.toc_fall_offset == 6);
	assert(fabs(52 * p.amp - expected) < 1e-9);
	assert(fabs(p.be) < 1e-9);
	/* A gap longer than the silence after the click: the click is no longer isolated */
	set_onset_parameters(14, 40);
	compute_amplitude(&p, 52);
	assert(p.amp < 0);
	g_free(p.smooth_waveform);
	p.smooth_waveform = NULL;
	free(p.waveform);

	/* A pocket watch: a weak unlocking and impulse, 2% of a drop fifty times louder, with a
	 * silence before the drop. The onset sound is long, so it is kept. */
	p.waveform = calloc(24000, sizeof(float));
	assert(p.waveform);
	w = p.waveform;
	for(int k = 0; k < 2; k++) {
		int ref = k ? p.toc : p.tic;
		w[ref - 411] = 12;
		w[ref - 410] = 16;
		w[ref - 409] = 20;
		for(int i = -408; i <= -150; i++)
			w[ref + i] = 12;
		for(int i = 0; i < 11; i++)
			w[ref - 10 + i] = 50 * drop[i];
	}
	set_onset_parameters(1, 40);
	compute_amplitude(&p, 52);
	assert(p.detection_status == DETECTION_STATUS_OK);
	assert(p.tic_pulse == 407 && p.toc_pulse == 407);
	assert(p.tic_fall_offset == 6 && p.toc_fall_offset == 6);
	assert(fabs(52 * p.amp - expected) < 1e-9);
	g_free(p.smooth_waveform);
	free(p.waveform);
}

/* Locating the latest beats reads half a second past the samples: what was in that memory must
 * not change them */
static void test_tracking_ignores_old_memory(void)
{
	enum {
		RATE = 8000,
		COUNT = 2 * RATE,
		PERIOD = 2000
	};
	double saved[ALG_COUNT];
	memcpy(saved, algorithm_parameters, sizeof(saved));
	algorithm_parameters[ALG_FILTER] = 3000;
	algorithm_parameters[ALG_TAPER] = 20;
	algorithm_parameters[ALG_EVENT_SEARCH] = 10;
	algorithm_parameters[ALG_LOBES] = 5;
	struct processing_buffers p = {.sample_rate = RATE,
		.period = PERIOD,
		.tic = 500,
		.toc = 1500,
		.last_tic = 3 * COUNT - 750,
		.last_toc = 3 * COUNT - 1750};
	p.waveform = calloc(2 * RATE, sizeof(float));
	assert(p.waveform);
	p.waveform[p.tic] = p.waveform[p.toc] = 1;

	uint64_t events[2][EVENTS_MAX] = {{0}};
	for(int k = 0; k < 2; k++) {
		struct processing_buffers t = {.sample_rate = RATE, .sample_count = COUNT};
		setup_buffers(&t);
		for(int i = 0; i < 2 * COUNT; i++)
			t.samples[i] = i < COUNT ? (i % (PERIOD / 2) == PERIOD / 8) : k ? NAN
											: 0;
		t.timestamp = 3 * COUNT;
		t.events_from = t.timestamp - RATE;
		track_beats(&t, &p, 1);
		for(int i = 0; i < EVENTS_MAX && t.events[i]; i++)
			events[k][i] = t.events[i];
		pb_destroy(&t);
	}
	assert(events[0][0] && events[0][1]);
	assert(!memcmp(events[0], events[1], sizeof(events[0])));
	free(p.waveform);
	memcpy(algorithm_parameters, saved, sizeof(saved));
}

/* The final pulses around sample 1 of a waveform of 20 samples */
static int wrapped_candidates(const float *wf, double fraction, double min_peak, int *ends, int max)
{
	const struct lift_envelope wave = {.wf = wf, .size = 20, .period = 20};
	const struct fall_search q = {.wave = &wave,
		.reference = 1,
		.lo = -4,
		.hi = 4,
		.radius = 5,
		.fraction = fraction,
		.min_peak = min_peak};
	return amplitude_fall_candidates(&q, ends, max);
}

int main(void)
{
	test_tracking_ignores_old_memory();
	algorithm_parameters[ALG_FILTER] = 100;
	algorithm_parameters[ALG_NOISE_WINDOW] = 20;
	algorithm_parameters[ALG_NOISE_SEGMENT] = 500;
	algorithm_parameters[ALG_NOISE_THRESHOLD] = 2;
	algorithm_parameters[ALG_TAPER] = 100;
	struct processing_buffers captured = {0}, baseline = {0};
	captured.sample_rate = baseline.sample_rate = 1000;
	captured.sample_count = baseline.sample_count = 2000;
	setup_buffers(&captured);
	setup_buffers(&baseline);
	fill_signal(&captured);
	fill_signal(&baseline);
	algorithm_trace_enable(1);
	trace_begin(&captured, 0);
	assert(captured.trace && captured.trace->count == 1000);
	prepare_data(&captured, 1);
	algorithm_trace_enable(0);
	trace_begin(&baseline, 0);
	assert(!baseline.trace);
	prepare_data(&baseline, 1);
	assert(!memcmp(captured.samples, baseline.samples, 2000 * sizeof(float)));
	assert(!memcmp(captured.samples_sc, baseline.samples_sc, 2000 * sizeof(float)));

	const float *raw = algorithm_trace_stage(captured.trace, TRACE_RAW);
	const float *highpass = algorithm_trace_stage(captured.trace, TRACE_HIGHPASS);
	const float *noise = algorithm_trace_stage(captured.trace, TRACE_NOISE);
	const float *rectified = algorithm_trace_stage(captured.trace, TRACE_RECTIFIED);
	const float *envelope = algorithm_trace_stage(captured.trace, TRACE_ENVELOPE);
	const float *dc = algorithm_trace_stage(captured.trace, TRACE_DC);
	const float *taper = algorithm_trace_stage(captured.trace, TRACE_TAPER);
	assert(raw[500] == (float)(.02 * sin(1500 * .17) + 8));
	assert(highpass[500] != raw[500]);
	assert(noise[500] == 0);
	for(int i = 0; i < 1000; i++)
		assert(rectified[i] == fabsf(noise[i]));
	assert(envelope[600] != rectified[600]);
	assert(dc[600] != envelope[600]);
	assert(taper[999] == 0);

	captured.period = 200.5;
	captured.phase = 35.25;
	captured.tic = 50;
	trace_set_tic(&captured);
	assert(captured.trace->tic_valid && captured.trace->tic_index == 890);
	assert(captured.trace->peak >= fabsf(raw[500]));
	memset(captured.waveform, 0, 201 * sizeof(float));
	struct processing_buffers *copy = pb_clone(&captured);
	assert(copy->trace && copy->trace != captured.trace);
	assert(copy->trace->tic_valid && copy->trace->tic_index == 890);
	assert(algorithm_trace_stage(copy->trace, TRACE_RAW)[500] == raw[500]);
	pb_destroy(&captured);
	assert(algorithm_trace_stage(copy->trace, TRACE_RAW)[500] != 0);
	pb_destroy_clone(copy);

	algorithm_trace_enable(1);
	fill_signal(&baseline);
	trace_begin(&baseline, 1);
	prepare_data(&baseline, 0);
	assert(baseline.trace && !baseline.trace->noise_applied);
	baseline.period = 3000;
	baseline.phase = 0;
	baseline.tic = 100;
	trace_set_tic(&baseline);
	assert(!baseline.trace->tic_valid);
	baseline.period = 1000;
	baseline.tic = 995;
	trace_set_tic(&baseline);
	assert(baseline.trace->tic_valid && baseline.trace->tic_index == 995);
	assert(algorithm_trace_stage(baseline.trace, TRACE_RECTIFIED)[500] ==
		fabsf(algorithm_trace_stage(baseline.trace, TRACE_HIGHPASS)[500]));
	algorithm_trace_enable(0);
	trace_begin(&baseline, 0);
	assert(!baseline.trace);
	pb_destroy(&baseline);

	struct processing_buffers amp = {0};
	float waveform[2000] = {0};
	for(int i = 0; i < 10; i++) {
		waveform[125 + i] = i + 1;
		waveform[625 + i] = i + 1;
	}
	waveform[247] = waveform[747] = 6;
	waveform[248] = waveform[748] = 16;
	waveform[249] = waveform[749] = 10;
	waveform[250] = waveform[750] = 20;
	amp.sample_rate = 1000;
	amp.sample_count = 1000;
	amp.period = 1000;
	amp.waveform = waveform;
	amp.tic = 250;
	amp.toc = 750;
	algorithm_parameters[ALG_AMP_SMOOTH] = 1;
	algorithm_parameters[ALG_AMP_SMOOTH_STRENGTH] = 100;
	algorithm_parameters[ALG_AMP_FALL_THRESHOLD] = 20;
	algorithm_parameters[ALG_AMP_NOISE] = 1.4;
	algorithm_parameters[ALG_AMP_LIMIT] = 20;
	algorithm_parameters[ALG_AMP_STEP] = 1.4;
	algorithm_parameters[ALG_AMP_INITIAL] = 1;
	algorithm_parameters[ALG_AMP_MIN] = 100;
	algorithm_parameters[ALG_AMP_DIFFERENCE] = 100;
	algorithm_trace_enable(1);
	trace_begin(&amp, 0);
	compute_amplitude(&amp, 52);
	assert(amp.trace->smooth_count == 1000);
	assert(amp.trace->threshold_valid && !amp.trace->threshold_accepted);
	trace_begin(&amp, 0);
	algorithm_parameters[ALG_AMP_MIN] = 60;
	compute_amplitude(&amp, 52);
	assert(amp.amp > 0 && amp.trace->threshold_accepted);
	assert(amp.tic_pulse > 0 && amp.toc_pulse > 0);
	assert(amp.tic_fall_offset == 2 && amp.toc_fall_offset == 2);
	double expected = .5 / sin(M_PI * (amp.tic_pulse - 2) / amp.period);
	assert(fabs(amp.amp - expected) < 1e-10);
	float comparison_waveform[2000];
	memcpy(comparison_waveform, waveform, sizeof(waveform));
	struct processing_buffers comparison = {0};
	comparison.sample_rate = amp.sample_rate;
	comparison.period = amp.period;
	comparison.waveform = comparison_waveform;
	comparison.tic = amp.tic;
	comparison.toc = amp.toc;
	compute_amplitude(&comparison, 52);
	assert(comparison.amp == amp.amp && comparison.be == amp.be);
	assert(comparison.tic_pulse == amp.tic_pulse && comparison.toc_pulse == amp.toc_pulse);
	assert(comparison.tic_fall_offset == amp.tic_fall_offset &&
		comparison.toc_fall_offset == amp.toc_fall_offset);
	algorithm_parameters[ALG_AMP_SMOOTH_STRENGTH] = 0;
	algorithm_parameters[ALG_AMP_FALL_THRESHOLD] = 60;
	compute_amplitude(&comparison, 52);
	assert(comparison.amp > 0 && comparison.tic_fall_offset == 0 &&
		comparison.toc_fall_offset == 0);
	assert(comparison.amp < amp.amp);
	algorithm_parameters[ALG_AMP_SMOOTH_STRENGTH] = 100;
	algorithm_parameters[ALG_AMP_FALL_THRESHOLD] = 20;
	comparison_waveform[747] = comparison_waveform[748] = comparison_waveform[749] = 0;
	compute_amplitude(&comparison, 52);
	assert(comparison.amp > 0 && comparison.tic_fall_offset == 2 &&
		comparison.toc_fall_offset == 0);
	assert(comparison.be == amp.be);

	struct snapshot snapshot = {0};
	snapshot.pb = &amp;
	snapshot.sample_rate = 1000;
	snapshot.la = 52;
	struct waveform_options options = {
		.kind = WAVEFORM_TIC, .font = 12, .negative_span = 150, .debug_view = 1};
	cairo_surface_t *plain = render_test_waveform(&snapshot, &options);
	assert(amplitude_pixel(plain, 740, 50));
	options.debug_view = 0;
	cairo_surface_t *normal = render_test_waveform(&snapshot, &options);
	assert(amplitude_pixel(normal, 740, 50));
	float *saved_smooth = amp.smooth_waveform;
	amp.smooth_waveform = NULL;
	cairo_surface_t *normal_without_smooth = render_test_waveform(&snapshot, &options);
	assert(!same_image(normal, normal_without_smooth));
	cairo_surface_destroy(normal_without_smooth);
	amp.smooth_waveform = saved_smooth;
	cairo_surface_destroy(normal);
	options.kind = WAVEFORM_TOC;
	amp.toc_fall_offset = -4;
	cairo_surface_t *toc = render_test_waveform(&snapshot, &options);
	assert(amplitude_pixel(toc, 770, 50));
	cairo_surface_destroy(toc);
	options.debug_view = 1;
	toc = render_test_waveform(&snapshot, &options);
	assert(amplitude_pixel(toc, 770, 50));
	cairo_surface_destroy(toc);
	amp.toc_fall_offset = 2;
	options.kind = WAVEFORM_TIC;
	double tic_pulse = amp.tic_pulse;
	amp.tic_pulse = -1;
	cairo_surface_t *unavailable = render_test_waveform(&snapshot, &options);
	assert(!amplitude_pixel(unavailable, 740, 50));
	cairo_surface_destroy(unavailable);
	amp.tic_pulse = tic_pulse;
	amp.tic_fall_offset = 0;
	cairo_surface_t *old_axis = render_test_waveform(&snapshot, &options);
	assert(amplitude_pixel(old_axis, 750, 50));
	assert(!same_image(plain, old_axis));
	cairo_surface_destroy(old_axis);
	amp.tic_fall_offset = 2;
	options.show_amp_smooth = 1;
	cairo_surface_t *smooth = render_test_waveform(&snapshot, &options);
	assert(!same_image(plain, smooth));
	options.show_amp_smooth = 0;
	options.show_amp_threshold = 1;
	cairo_surface_t *threshold = render_test_waveform(&snapshot, &options);
	assert(!same_image(plain, threshold));
	options.show_amp_threshold = 0;
	options.show_amp_interval = 1;
	cairo_surface_t *interval = render_test_waveform(&snapshot, &options);
	assert(!same_image(plain, interval));
	int middle = (int)round((150 - (amp.tic_pulse + amp.tic_fall_offset) / 2) * 800 / 160);
	int stride = cairo_image_surface_get_stride(plain);
	assert(memcmp(cairo_image_surface_get_data(plain) + 156 * stride + 4 * middle,
		cairo_image_surface_get_data(interval) + 156 * stride + 4 * middle, 4));
	struct algorithm_trace *saved_trace = amp.trace;
	amp.trace = NULL;
	cairo_surface_t *without_capture = render_test_waveform(&snapshot, &options);
	assert(same_image(interval, without_capture));
	options.debug_view = 0;
	cairo_surface_t *normal_interval = render_test_waveform(&snapshot, &options);
	assert(amplitude_pixel(normal_interval, middle, 156));
	double saved_pulse = amp.tic_pulse;
	amp.tic_pulse = -1;
	cairo_surface_t *rejected = render_test_waveform(&snapshot, &options);
	options.show_amp_interval = 0;
	cairo_surface_t *rejected_without_interval = render_test_waveform(&snapshot, &options);
	assert(same_image(rejected, rejected_without_interval));
	amp.tic_pulse = saved_pulse;
	amp.trace = saved_trace;
	cairo_surface_destroy(plain);
	cairo_surface_destroy(smooth);
	cairo_surface_destroy(threshold);
	cairo_surface_destroy(interval);
	cairo_surface_destroy(without_capture);
	cairo_surface_destroy(normal_interval);
	cairo_surface_destroy(rejected);
	cairo_surface_destroy(rejected_without_interval);
	g_free(amp.trace);
	g_free(amp.debug);
	g_free(amp.smooth_waveform);
	algorithm_trace_enable(0);

	int ends[AMP_FALL_CANDIDATES];
	float wrapped[20] = {0};
	wrapped[18] = 3;
	wrapped[19] = 8;
	wrapped[0] = 5;
	wrapped[1] = 10;
	/* One group across the wrap point: its first maximum, two samples before the reference. */
	assert(wrapped_candidates(wrapped, .2, 0, ends, AMP_FALL_CANDIDATES) == 1 &&
		ends[0] == -2);
	/* A higher boundary splits it: the strongest group comes first. */
	assert(wrapped_candidates(wrapped, .6, 0, ends, AMP_FALL_CANDIDATES) == 2 &&
		ends[0] == 0 && ends[1] == -2);
	assert(wrapped_candidates(wrapped, .6, 0, ends, 1) == 1 &&
		ends[0] == 0);
	/* Groups whose peak is below the floor are not candidates. */
	assert(wrapped_candidates(wrapped, .6, 9, ends, AMP_FALL_CANDIDATES) == 1 &&
		ends[0] == 0);
	assert(!wrapped_candidates(wrapped, .6, 11, ends, AMP_FALL_CANDIDATES));
	for(int i = 0; i < 20; i++)
		wrapped[i] = 10;
	assert(!wrapped_candidates(wrapped, .2, 0, ends, AMP_FALL_CANDIDATES));
	for(int i = 625; i < 750; i++)
		comparison_waveform[i] = 20;
	compute_amplitude(&comparison, 52);
	assert(comparison.amp < 0 &&
		comparison.detection_status == DETECTION_STATUS_AMPLITUDE_NOT_FOUND);
	g_free(comparison.smooth_waveform);
	test_fall_interval();
	test_tic_toc_tracking();
	test_tracking_uses_published_buffer();
	test_harmonic_window_rejected();
	test_louder_middle_block();
	test_noise_before_beat();
	test_isolated_onset();
	/* A short sound alone before a later block, whose skipping would leave no plausible
	 * amplitude: the onset as found is used, as without the check */
	algorithm_parameters[ALG_AMP_ONSET_GAP] = 1;
	algorithm_parameters[ALG_AMP_ONSET_BURST] = 40;
	test_fall_interval();
	return 0;
}
