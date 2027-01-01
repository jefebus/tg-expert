/*
    tg
    Copyright (C) 2015 Marcello Mamino
    Copyright (C) 2026 jefebus (tg-expert contributions)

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
#include <time.h>

/* The beat rates offered, ended by 0; also the rows of the combo box of the window */
int preset_bph[] = PRESET_BPH;

static int count_events_buffer(const uint64_t *events, int wp, int nevents)
{
	int i, cnt = 0;
	if(!nevents || !events || !events[wp]) return 0;
	for(i = wp; events[i];) {
		cnt++;
		if(--i < 0) i = nevents - 1;
		if(i == wp) break;
	}
	return cnt;
}

struct snapshot *snapshot_clone(struct snapshot *s)
{
	struct snapshot *t = tg_malloc(sizeof(struct snapshot));
	memcpy(t, s, sizeof(struct snapshot));
	if(s->pb) t->pb = pb_clone(s->pb);
	t->notes = s->notes ? tg_strdup(s->notes) : NULL;
	t->events_count = count_events_buffer(s->events, s->events_wp, s->events_count);
	if(t->events_count) {
		t->events_wp = t->events_count - 1;
		t->events = tg_malloc(t->events_count * sizeof(uint64_t));
		t->events_tictoc = tg_malloc(t->events_count * sizeof(unsigned char));
		int i, j;
		for(i = t->events_wp, j = s->events_wp; i >= 0; i--) {
			t->events[i] = s->events[j];
			t->events_tictoc[i] = s->events_tictoc ? s->events_tictoc[j] : 0;
			if(--j < 0) j = s->events_count - 1;
		}
	} else {
		t->events_wp = 0;
		t->events = NULL;
		t->events_tictoc = NULL;
	}

	t->amps_count = count_events_buffer(s->amps_time, s->amps_wp, s->amps_count);
	if(t->amps_count) {
		t->amps_wp = t->amps_count - 1;
		t->amps = tg_malloc(t->amps_count * sizeof(*t->amps));
		t->amps_time = tg_malloc(t->amps_count * sizeof(*t->amps_time));
		int i, j;
		for(i = t->amps_wp, j = s->amps_wp; i >= 0; i--) {
			t->amps[i] = s->amps[j];
			t->amps_time[i] = s->amps_time[j];
			if(--j < 0) j = s->amps_count - 1;
		}
	} else {
		t->amps_wp = 0;
		t->amps = NULL;
		t->amps_time = NULL;
	}
	return t;
}

void snapshot_destroy(struct snapshot *s)
{
	if(s->pb) pb_destroy_clone(s->pb);
	free(s->amps_time);
	free(s->amps);
	free(s->events_tictoc);
	free(s->events);
	free(s->notes);
	free(s);
}

void snapshot_clear_trace(struct snapshot *s)
{
	memset(s->events, 0, s->events_count * sizeof(*s->events));
	memset(s->events_tictoc, 0, s->events_count * sizeof(*s->events_tictoc));
	memset(s->amps, 0, s->amps_count * sizeof(*s->amps));
	memset(s->amps_time, 0, s->amps_count * sizeof(*s->amps_time));
}

static int guess_bph(double period)
{
	double bph = 7200 / period;
	double min = bph;
	int i, ret;

	ret = 0;
	for(i = 0; preset_bph[i]; i++) {
		double diff = fabs(bph - preset_bph[i]);
		if(diff < min) {
			min = diff;
			ret = i;
		}
	}

	return preset_bph[ret];
}

static void copy_calibration_estimate(struct snapshot *s, const struct calibration_data *cd)
{
	struct calibration_estimate estimate;
	s->cal_estimate_available = estimate_calibration(cd, &estimate);
	if(s->cal_estimate_available) {
		int result = round(10 * estimate.calibration);
		if(result >= MIN_CAL && result <= MAX_CAL) {
			s->cal_estimate_result = result;
			s->cal_estimate_observations = estimate.observations;
			s->cal_estimate_duration = estimate.duration;
			return;
		}
		s->cal_estimate_available = 0;
	}
	s->cal_estimate_result = 0;
	s->cal_estimate_observations = 0;
	s->cal_estimate_duration = 0;
}

static void compute_update_cal(struct computer *c)
{
	c->actv->signal = analyze_pa_data_cal(c->pdata, c->cdata);
	if(c->actv->pb) {
		pb_destroy_clone(c->actv->pb);
		c->actv->pb = NULL;
	}
	c->actv->rate_only = 0;
	c->actv->cal_state = c->cdata->state;
	c->actv->cal_percent = 100 * c->cdata->wp / c->cdata->size;
	copy_calibration_estimate(c->actv, c->cdata);
	if(c->cdata->state == 1) c->actv->cal_result = round(10 * c->cdata->calibration);
}

/* The results of the step p are the ones shown */
static void adopt_step(struct snapshot *s, struct processing_buffers *p)
{
	if(s->pb) pb_destroy_clone(s->pb);
	s->pb = pb_clone(p);
	s->is_old = 0;
}

/* The longest step with a steady period, although tic and toc could not be
 * told apart; -1 if there is none */
static int select_rate_only_step(const struct processing_buffers *p)
{
	for(int i = NSTEPS - 1; i >= 0; i--)
		if(p[i].period_ready && !p[i].ready && isfinite(p[i].period) && p[i].period > 0 &&
			isfinite(p[i].sigma) &&
			p[i].sigma <= p[i].period * algorithm_parameters[ALG_PERIOD_SIGMA])
			return i;
	return -1;
}

/* The beat rate that a free estimate of the period would give, 0 if there is none */
static int find_candidate_bph(const struct processing_buffers *p)
{
	for(int i = NSTEPS - 1; i >= 0; i--) {
		if(p[i].candidate_period <= 0) continue;
		double candidate = 7200.0 * p[i].sample_rate / p[i].candidate_period;
		if(candidate >= MIN_BPH && candidate <= MAX_BPH)
			return guess_bph(p[i].candidate_period / p[i].sample_rate);
	}
	return 0;
}

static void compute_update(struct computer *c, uint64_t end)
{
	struct snapshot *s = c->actv;
	int signal = analyze_pa_data(c->pdata, s->bph, s->la, s->events_from, end);
	struct processing_buffers *p = c->pdata->buffers;
	int best = select_best_ready_buffer(p);
	s->candidate_bph = 0;
	c->analysed = 1;
	c->analysed_step = best;
	c->analysed_ts = p[0].timestamp;
	c->analysed_bph = s->bph;
	c->analysed_la = s->la;
	if(best >= 0) {
		adopt_step(s, &p[best]);
		beat_zero_update(&c->zero, s->pb, s->la);
		s->rate_only = 0;
		s->signal = best == NSTEPS - 1 && p[best].amp < 0 ? signal - 1 : signal;
		s->detection_status = p[best].detection_status;
		return;
	}
	int rate_only = select_rate_only_step(p);
	if(rate_only >= 0) {
		adopt_step(s, &p[rate_only]);
		s->rate_only = 1;
		s->signal = signal;
		s->detection_status = DETECTION_STATUS_RATE_ONLY;
		return;
	}
	s->detection_status = signal ? DETECTION_STATUS_UNSTABLE : p[0].detection_status;
	if(s->bph) s->candidate_bph = find_candidate_bph(p);
	s->is_old = 1;
	s->signal = -signal;
}

static void compute_events_cal(struct computer *c)
{
	struct calibration_data *d = c->cdata;
	struct snapshot *s = c->actv;
	int i;
	for(i = d->wp - 1; i >= 0 && d->events[i] > s->events[s->events_wp]; i--)
		;
	for(i++; i < d->wp; i++) {
		if(d->events[i] / s->nominal_sr <= s->events[s->events_wp] / s->nominal_sr)
			continue;
		if(++s->events_wp == s->events_count) s->events_wp = 0;
		s->events[s->events_wp] = d->events[i];
		s->events_tictoc[s->events_wp] = 1;
		debug("event at %llu\n", s->events[s->events_wp]);
	}
	s->events_from = get_timestamp(s->is_light);
}

/* The beats located in p that are new, for the paperstrip. The next cycle looks for
 * them again from a period before the end of p, where the last ones may be missing. */
static void add_events(struct snapshot *s, const struct processing_buffers *p)
{
	uint64_t last = s->events[s->events_wp];
	int i;
	for(i = 0; i < EVENTS_MAX && p->events[i]; i++)
		if(p->events[i] > last + floor(p->period / 4)) {
			if(++s->events_wp == s->events_count) s->events_wp = 0;
			s->events[s->events_wp] = p->events[i];
			s->events_tictoc[s->events_wp] = p->events_tictoc ? p->events_tictoc[i] : 0;
			debug("event at %llu\n", s->events[s->events_wp]);
		}
	s->events_from = p->timestamp - ceil(p->period);
}

static void compute_events(struct computer *c)
{
	struct snapshot *s = c->actv;
	struct processing_buffers *p = c->actv->pb;
	if(p && !s->is_old && !s->rate_only) {
		add_events(s, p);
		if(s->amps_count && p->amp > 0) {
			if(++s->amps_wp == s->amps_count) s->amps_wp = 0;
			s->amps[s->amps_wp] = p->amp;
			s->amps_time[s->amps_wp] = p->timestamp;
		}
	} else {
		s->events_from = get_timestamp(s->is_light);
	}
}

#define READINGS_MAX 64 // readings kept until taken; older ones are dropped

/* One cycle of the analysis ending at the analysis timestamp end (0 for the latest
 * audio). Its paperstrip events and amplitudes are added only if it is not older
 * than the cycles before: a Trend reading of a live input ends a little in the past. */
static void compute_cycle(struct computer *c, uint64_t end, uint64_t ts)
{
	compute_update(c, end);
	uint64_t cycle_end = end ? end : ts;
	if(cycle_end >= c->events_end) {
		compute_events(c);
		c->events_end = cycle_end;
	}
}

/* Seconds of new audio between two analyses of the live input. The longest step holds
 * 16 s: analysing it in every cycle, ten times a second, would do nearly the same work
 * again and keep more than one processor core busy. */
#define LIVE_ANALYSIS_S 0.5

/* Whether a live cycle analyses all the steps, or goes on from the last analysis */
static int analysis_due(const struct computer *c, uint64_t ts, int asked)
{
	if(!c->analysed || asked || algorithm_trace_enabled()) return 1;
	if(c->actv->bph != c->analysed_bph || c->actv->la != c->analysed_la) return 1;
	if(ts < c->analysed_ts) return 1; // the input started over
	if(ts - c->analysed_ts >= LIVE_ANALYSIS_S * c->pdata->buffers[0].sample_rate) return 1;
	// The input stopped (a recording paused or at its end): the results include it all
	return ts == c->cycle_ts && ts > c->analysed_ts;
}

/* A live cycle between two analyses: only the new beats, for the paperstrip */
static void track_cycle(struct computer *c, uint64_t ts)
{
	if(ts <= c->analysed_ts) return; // nothing new
	if(c->analysed_step < 0) {
		c->actv->events_from = ts;
	} else {
		track_pa_data(c->pdata, c->analysed_step, c->actv->events_from);
		add_events(c->actv, &c->pdata->tracker);
	}
	if(ts > c->events_end) c->events_end = ts;
}

/* The cycles asked for by one request. Every instant of the input that is a multiple
 * of TREND_INTERVAL_S gets exactly one cycle, a Trend reading, analysing the audio
 * that ends there, whenever it is computed: the readings do not depend on the pace of
 * the cycles (100 ms live, one per reading at maximum speed) nor on the load of the
 * computer. Without a reading due, the cycle is for the screen: the latest audio is
 * analysed, or, up to LIVE_ANALYSIS_S after an analysis, only its beats are located.
 * asked is set for a cycle that somebody waits for: it is always an analysis. */
static void compute_cycles(struct computer *c, int asked)
{
	gint64 clock_us;
	uint64_t ts = get_timestamp_clock(c->actv->is_light, &clock_us);
	struct processing_buffers *p = c->pdata->buffers;
	double rate = p[0].sample_rate;
	uint64_t grid = (uint64_t)llround(TREND_INTERVAL_S * rate);
	/* How far back a reading can start: the buffer holds the longest step, a second
	 * of margin for the frames arriving meanwhile, and the rest */
	uint64_t needed = (uint64_t)p[NSTEPS - 1].sample_count + (uint64_t)rate;
	uint64_t keep = PA_BUFF_SIZE > needed ? PA_BUFF_SIZE - needed : 0;

	/* First readings of this analysis, or the input started over (a recording
	 * imported, the light algorithm): the next multiple of the interval */
	if(!c->next_reading_set || c->next_reading > ts + grid) {
		c->next_reading = (ts + grid - 1) / grid * grid;
		if(!c->next_reading) c->next_reading = grid;
		c->next_reading_set = 1;
		c->pdata->last_tic = 0;
		c->pdata->last_toc = 0;
		c->pdata->last_period = 0;
		c->pdata->reading_last_tic = 0;
		c->pdata->reading_last_toc = 0;
		c->pdata->reading_last_period = 0;
		c->events_end = 0;
		beat_zero_reset(&c->zero);
	}

	int readings = 0;
	while(c->next_reading <= ts) {
		uint64_t end = c->next_reading;
		if(ts - end > keep) {
			/* So far behind that the audio is gone (a computer much slower than the
			 * input): this reading takes the latest audio, the next ones are on time */
			debug("trend reading %.1f s late: taken from the latest audio\n",
				(ts - end) / rate);
			end = ts;
			c->next_reading = ts / grid * grid;
		}
		compute_cycle(c, end, ts);
		/* The time of the end of its audio: exact for a recording (its frames count from
		 * 0 with the clock, except in light mode, which halves them); for a live input,
		 * from now */
		gint64 live_us = clock_us - (gint64)llround((double)(ts - end) * 1e6 / rate);
		c->actv->reading_us =
			c->actv->is_light ? live_us : audio_clock_us_at_frame(end, live_us);
		struct snapshot *reading = snapshot_clone(c->actv);
		c->actv->reading_us = 0;
		pthread_mutex_lock(&c->mutex);
		g_queue_push_tail(&c->readings, reading);
		while(g_queue_get_length(&c->readings) > READINGS_MAX)
			snapshot_destroy(g_queue_pop_head(&c->readings));
		pthread_mutex_unlock(&c->mutex);
		c->next_reading += grid;
		readings++;
	}
	if(!readings) {
		if(analysis_due(c, ts, asked))
			compute_cycle(c, 0, ts);
		else
			track_cycle(c, ts);
	}
	c->cycle_ts = ts;
}

struct snapshot *computer_take_reading(struct computer *c)
{
	return g_queue_pop_head(&c->readings);
}

/* An amplitude, 0 (not available) if it is out of the accepted range */
static double accepted_amplitude(double amp)
{
	return amp < algorithm_parameters[ALG_AMP_MIN] || amp > 360 ? 0 : amp;
}

/* Amplitude of one beat, from the samples that its lift lasts */
static double lift_amplitude(double la, double lift, double period)
{
	if(lift <= 0) return 0;
	return accepted_amplitude(la * .5 / sin(M_PI * lift / period));
}

/* Tic and toc amplitudes separately, when the accepted pair is stored */
static void compute_separate_amplitudes(struct snapshot *s)
{
	const struct processing_buffers *p = s->pb;
	s->tic_amp = s->toc_amp = 0;
	if(s->rate_only || p->tic_pulse <= 0 || p->toc_pulse <= 0 || p->period <= 0) return;
	double ta = lift_amplitude(s->la, p->tic_pulse - p->tic_fall_offset, p->period);
	double ca = lift_amplitude(s->la, p->toc_pulse - p->toc_fall_offset, p->period);
	if(ta > 0 && ca > 0) {
		s->tic_amp = ta;
		s->toc_amp = ca;
	}
}

void compute_results(struct snapshot *s)
{
	s->sample_rate = s->nominal_sr * (1 + (double)s->cal / (10 * 3600 * 24));
	if(!s->pb) {
		s->guessed_bph = s->bph ? s->bph : DEFAULT_BPH;
		return;
	}
	s->guessed_bph = s->bph ? s->bph : guess_bph(s->pb->period / s->sample_rate);
	s->rate = (7200 / (s->guessed_bph * s->pb->period / s->sample_rate) - 1) * 24 * 3600;
	s->be = s->rate_only ? 0 : fabs(s->pb->be) * 1000 / s->sample_rate;
	s->amp = s->rate_only ? 0 : accepted_amplitude(s->la * s->pb->amp);
	compute_separate_amplitudes(s);
}

void computer_clear_zero(struct computer *c)
{
	if(!c) return;
	lock_computer(c);
	c->clear_zero = 1;
	unlock_computer(c);
}

/* With the computer locked, before a cycle: the mean is only used by its thread */
static void take_clear_zero(struct computer *c)
{
	if(c->clear_zero) {
		beat_zero_reset(&c->zero);
		c->analysed = 0;
	}
	c->clear_zero = 0;
}

/* Calibration starts or ends with this cycle: start its data over, or keep
 * its estimate, and clear the paperstrip, whose beats are of the other kind */
static void switch_calibration(struct computer *c, int calibrate)
{
	struct snapshot *s = c->actv;
	if(calibrate) {
		c->cdata->wp = 0;
		c->cdata->state = 0;
		s->cal_state = 0;
		s->cal_percent = 0;
		s->cal_estimate_available = 0;
		s->cal_estimate_result = 0;
		s->cal_estimate_observations = 0;
		s->cal_estimate_duration = 0;
	} else {
		copy_calibration_estimate(s, c->cdata);
	}
	memset(s->events, 0, s->events_count * sizeof(*s->events));
	memset(s->events_tictoc, 0, s->events_count * sizeof(*s->events_tictoc));
	s->calibrate = calibrate;
}

/* One cycle of calibration or measurement, as calibrate says */
static void run_cycle(struct computer *c, int calibrate, int asked)
{
	if(!calibrate != !c->actv->calibrate) switch_calibration(c, calibrate);
	if(calibrate) {
		compute_update_cal(c);
		compute_events_cal(c);
		c->analysed = 0; // the steps hold the calibration signal
	} else {
		compute_cycles(c, asked);
	}
}

/* Leave the results in curr, and tell who waits for the cycle */
static void publish_results(struct computer *c, uint64_t serving)
{
	pthread_mutex_lock(&c->mutex);
	if(c->curr) snapshot_destroy(c->curr);
	if(c->clear_trace && !c->actv->calibrate) snapshot_clear_trace(c->actv);
	c->clear_trace = 0;
	c->curr = snapshot_clone(c->actv);
	c->cycles_done = serving;
	pthread_cond_broadcast(&c->done_cond);
	pthread_mutex_unlock(&c->mutex);
}

static void *computing_thread(void *void_computer)
{
	struct computer *c = void_computer;
	for(;;) {
		pthread_mutex_lock(&c->mutex);
		while(!c->recompute)
			pthread_cond_wait(&c->cond, &c->mutex);
		if(c->recompute > 0) c->recompute = 0;
		uint64_t serving = c->cycles_requested;
		int asked = serving != c->cycles_done;
		int calibrate = c->calibrate;
		c->actv->bph = c->bph;
		c->actv->la = c->la;
		take_clear_zero(c);
		void (*callback)(void *) = c->callback;
		void *callback_data = c->callback_data;
		pthread_mutex_unlock(&c->mutex);

		if(c->recompute < 0) {
			if(callback) callback(callback_data);
			break;
		}

		run_cycle(c, calibrate, asked);
		publish_results(c, serving);
		if(callback) callback(callback_data);
	}

	debug("Terminating computation thread\n");

	return NULL;
}

void computer_join(struct computer *c)
{
	if(!c->thread_joined) {
		pthread_join(c->thread, NULL);
		c->thread_joined = 1;
	}
}

/* Everything but the thread and what it is synchronized with */
static void computer_free(struct computer *c)
{
	for(int i = 0; i < NSTEPS; i++)
		pb_destroy(&c->pdata->buffers[i]);
	pb_destroy(&c->pdata->tracker);
	free(c->pdata->buffers);
	free(c->pdata);
	cal_data_destroy(c->cdata);
	free(c->cdata);
	snapshot_destroy(c->actv);
	if(c->curr) snapshot_destroy(c->curr);
	struct snapshot *reading;
	while((reading = g_queue_pop_head(&c->readings)))
		snapshot_destroy(reading);
	free(c);
}

void computer_destroy(struct computer *c)
{
	computer_join(c);
	pthread_mutex_destroy(&c->mutex);
	pthread_cond_destroy(&c->cond);
	pthread_cond_destroy(&c->done_cond);
	computer_free(c);
}

/* The buffers of every analysis step, and the one that follows the beats */
static struct processing_data *new_processing_data(int nominal_sr, int light)
{
	struct processing_data *pd = tg_calloc(1, sizeof(*pd));
	pd->is_light = light;
	pd->buffers = tg_calloc(NSTEPS, sizeof(*pd->buffers));
	int first_step = light ? FIRST_STEP_LIGHT : FIRST_STEP;
	for(int i = 0; i < NSTEPS; i++) {
		pd->buffers[i].sample_rate = nominal_sr;
		pd->buffers[i].sample_count = nominal_sr * (1 << (i + first_step));
		setup_buffers(&pd->buffers[i]);
	}
	// Room for a period of the slowest beat and what comes after it
	pd->tracker.sample_rate = nominal_sr;
	pd->tracker.sample_count = 2 * nominal_sr;
	setup_buffers(&pd->tracker);
	return pd;
}

/* A snapshot without results: everything not set here is 0 or NULL */
static struct snapshot *new_snapshot(int nominal_sr, int bph, double la, int cal, int light)
{
	struct snapshot *s = tg_calloc(1, sizeof(*s));
	s->nominal_sr = nominal_sr;
	s->bph = bph;
	s->la = la;
	s->cal = cal;
	s->is_light = light;
	s->is_old = 1;
	s->events_count = EVENTS_COUNT;
	s->events = tg_calloc(s->events_count, sizeof(*s->events));
	s->events_tictoc = tg_calloc(s->events_count, sizeof(*s->events_tictoc));
	s->amps_count = EVENTS_COUNT / 2;
	s->amps = tg_calloc(s->amps_count, sizeof(*s->amps));
	s->amps_time = tg_calloc(s->amps_count, sizeof(*s->amps_time));
	s->trace_zoom = 1.0;
	s->audio_status = AUDIO_STATUS_UNAVAILABLE;
	s->detection_status = DETECTION_STATUS_OK;
	s->position = POS_NONE;
	s->sample_rate = s->nominal_sr * (1 + (double)s->cal / (10 * 3600 * 24));
	s->guessed_bph = s->bph ? s->bph : DEFAULT_BPH;
	return s;
}

/* Start the thread of the analysis. Returns nonzero, leaving nothing
 * initialized, if it cannot be started. */
static int start_computing_thread(struct computer *c)
{
	if(pthread_mutex_init(&c->mutex, NULL)) return 1;
	if(pthread_cond_init(&c->cond, NULL)) goto no_cond;
	if(pthread_cond_init(&c->done_cond, NULL)) goto no_done_cond;
	if(pthread_create(&c->thread, NULL, computing_thread, c)) goto no_thread;
	return 0;

no_thread:
	pthread_cond_destroy(&c->done_cond);
no_done_cond:
	pthread_cond_destroy(&c->cond);
no_cond:
	pthread_mutex_destroy(&c->mutex);
	return 1;
}

struct computer *start_computer(int nominal_sr, int bph, double la, int cal, int light)
{
	if(light) nominal_sr /= 2;
	set_audio_light(light);

	/* The callback is set by the caller before the first cycle; without one
	 * (as in tg-expert-cli) the results are only taken from curr */
	struct computer *c = tg_calloc(1, sizeof(*c));
	c->pdata = new_processing_data(nominal_sr, light);
	c->cdata = tg_calloc(1, sizeof(*c->cdata));
	setup_cal_data(c->cdata);
	c->actv = new_snapshot(nominal_sr, bph, la, cal, light);
	c->curr = snapshot_clone(c->actv);
	c->bph = bph;
	c->la = la;
	g_queue_init(&c->readings);
	c->analysed_step = -1;
	beat_zero_reset(&c->zero);

	if(start_computing_thread(c)) {
		error(_("Unable to initialize computing thread"));
		computer_free(c);
		return NULL;
	}
	return c;
}

void lock_computer(struct computer *c)
{
	pthread_mutex_lock(&c->mutex);
}

void unlock_computer(struct computer *c)
{
	if(c->recompute) pthread_cond_signal(&c->cond);
	pthread_mutex_unlock(&c->mutex);
}

/* Wait, up to timeout_ms, until the analysis has finished the cycle asked
 * for (cycles_requested). Returns 1 if it has, 0 on timeout or if the
 * computer is being terminated. */
int computer_wait_cycle(struct computer *c, uint64_t cycle, int timeout_ms)
{
	struct timespec ts;
	clock_gettime(CLOCK_REALTIME, &ts);
	ts.tv_sec += timeout_ms / 1000;
	ts.tv_nsec += (long)(timeout_ms % 1000) * 1000000L;
	if(ts.tv_nsec >= 1000000000L) {
		ts.tv_sec++;
		ts.tv_nsec -= 1000000000L;
	}
	int done = 1;
	pthread_mutex_lock(&c->mutex);
	while(c->cycles_done < cycle && c->recompute >= 0)
		if(pthread_cond_timedwait(&c->done_cond, &c->mutex, &ts)) {
			done = 0;
			break;
		}
	if(c->cycles_done < cycle) done = 0;
	pthread_mutex_unlock(&c->mutex);
	return done;
}
