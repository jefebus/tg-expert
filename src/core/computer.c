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

static void compute_update(struct computer *c, uint64_t end)
{
	int signal =
		analyze_pa_data(c->pdata, c->actv->bph, c->actv->la, c->actv->events_from, end);
	struct processing_buffers *p = c->pdata->buffers;
	c->actv->candidate_bph = 0;
	int i = select_best_ready_buffer(p);
	c->analysed = 1;
	c->analysed_step = i;
	c->analysed_ts = p[0].timestamp;
	c->analysed_bph = c->actv->bph;
	c->analysed_la = c->actv->la;
	if(i >= 0) {
		if(c->actv->pb) pb_destroy_clone(c->actv->pb);
		c->actv->pb = pb_clone(&p[i]);
		beat_zero_update(&c->zero, c->actv->pb, c->actv->la);
		c->actv->is_old = 0;
		c->actv->rate_only = 0;
		c->actv->signal = i == NSTEPS - 1 && p[i].amp < 0 ? signal - 1 : signal;
		c->actv->detection_status = p[i].detection_status;
	} else {
		for(i = NSTEPS - 1; i >= 0; i--)
			if(p[i].period_ready && !p[i].ready && isfinite(p[i].period) &&
				p[i].period > 0 && isfinite(p[i].sigma) &&
				p[i].sigma <= p[i].period * algorithm_parameters[ALG_PERIOD_SIGMA])
				break;
		if(i >= 0) {
			if(c->actv->pb) pb_destroy_clone(c->actv->pb);
			c->actv->pb = pb_clone(&p[i]);
			c->actv->is_old = 0;
			c->actv->rate_only = 1;
			c->actv->signal = signal;
			c->actv->detection_status = DETECTION_STATUS_RATE_ONLY;
			return;
		}
		c->actv->detection_status =
			signal ? DETECTION_STATUS_UNSTABLE : p[0].detection_status;
		if(c->actv->bph) {
			for(int candidate_index = NSTEPS - 1; candidate_index >= 0;
				candidate_index--) {
				if(p[candidate_index].candidate_period <= 0) continue;
				double candidate = 7200.0 * p[candidate_index].sample_rate /
					p[candidate_index].candidate_period;
				if(candidate >= MIN_BPH && candidate <= MAX_BPH) {
					c->actv->candidate_bph =
						guess_bph(p[candidate_index].candidate_period /
							p[candidate_index].sample_rate);
					break;
				}
			}
		}
		c->actv->is_old = 1;
		c->actv->signal = -signal;
	}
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

void compute_results(struct snapshot *s)
{
	s->sample_rate = s->nominal_sr * (1 + (double)s->cal / (10 * 3600 * 24));
	if(s->pb) {
		s->guessed_bph = s->bph ? s->bph : guess_bph(s->pb->period / s->sample_rate);
		s->rate =
			(7200 / (s->guessed_bph * s->pb->period / s->sample_rate) - 1) * 24 * 3600;
		s->be = s->rate_only ? 0 : fabs(s->pb->be) * 1000 / s->sample_rate;
		s->amp = s->rate_only ? 0 : s->la * s->pb->amp; // 0 = not available
		if(s->amp < algorithm_parameters[ALG_AMP_MIN] || s->amp > 360) s->amp = 0;
		/* Tic and toc amplitudes separately, when the accepted pair is stored. */
		s->tic_amp = s->toc_amp = 0;
		if(!s->rate_only && s->pb->tic_pulse > 0 && s->pb->toc_pulse > 0 &&
			s->pb->period > 0) {
			double tic_lift = s->pb->tic_pulse - s->pb->tic_fall_offset;
			double toc_lift = s->pb->toc_pulse - s->pb->toc_fall_offset;
			if(tic_lift > 0 && toc_lift > 0) {
				double ta = s->la * .5 / sin(M_PI * tic_lift / s->pb->period);
				double ca = s->la * .5 / sin(M_PI * toc_lift / s->pb->period);
				if(ta >= algorithm_parameters[ALG_AMP_MIN] && ta <= 360 &&
					ca >= algorithm_parameters[ALG_AMP_MIN] && ca <= 360) {
					s->tic_amp = ta;
					s->toc_amp = ca;
				}
			}
		}
	} else
		s->guessed_bph = s->bph ? s->bph : DEFAULT_BPH;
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

		if(calibrate && !c->actv->calibrate) {
			c->cdata->wp = 0;
			c->cdata->state = 0;
			c->actv->cal_state = 0;
			c->actv->cal_percent = 0;
			c->actv->cal_estimate_available = 0;
			c->actv->cal_estimate_result = 0;
			c->actv->cal_estimate_observations = 0;
			c->actv->cal_estimate_duration = 0;
		}
		if(!calibrate && c->actv->calibrate) {
			copy_calibration_estimate(c->actv, c->cdata);
		}
		if(calibrate != c->actv->calibrate) {
			memset(c->actv->events, 0, c->actv->events_count * sizeof(uint64_t));
			memset(c->actv->events_tictoc, 0,
				c->actv->events_count * sizeof(unsigned char));
		}
		c->actv->calibrate = calibrate;

		if(c->actv->calibrate) {
			compute_update_cal(c);
			compute_events_cal(c);
			c->analysed = 0; // the steps hold the calibration signal
		} else {
			compute_cycles(c, asked);
		}

		pthread_mutex_lock(&c->mutex);
		if(c->curr) snapshot_destroy(c->curr);
		if(c->clear_trace) {
			if(!calibrate) {
				memset(c->actv->events, 0,
					c->actv->events_count * sizeof(uint64_t));
				memset(c->actv->events_tictoc, 0,
					c->actv->events_count * sizeof(unsigned char));
				memset(c->actv->amps, 0,
					c->actv->amps_count * sizeof(*c->actv->amps));
				memset(c->actv->amps_time, 0,
					c->actv->amps_count * sizeof(*c->actv->amps_time));
			}
			c->clear_trace = 0;
		}
		c->curr = snapshot_clone(c->actv);
		c->cycles_done = serving;
		pthread_cond_broadcast(&c->done_cond);
		pthread_mutex_unlock(&c->mutex);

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

void computer_destroy(struct computer *c)
{
	computer_join(c);
	int i;
	for(i = 0; i < NSTEPS; i++)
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
	pthread_mutex_destroy(&c->mutex);
	pthread_cond_destroy(&c->cond);
	pthread_cond_destroy(&c->done_cond);
	free(c);
}

struct computer *start_computer(int nominal_sr, int bph, double la, int cal, int light)
{
	struct processing_buffers *p = NULL;
	struct processing_data *pd = NULL;
	struct calibration_data *cd = NULL;
	struct snapshot *s = NULL;
	struct computer *c = NULL;
	int initialized_buffers = 0;
	int mutex_initialized = 0;
	int cond_initialized = 0;
	int done_cond_initialized = 0;

	if(light) nominal_sr /= 2;
	set_audio_light(light);

	p = malloc(NSTEPS * sizeof(struct processing_buffers));
	if(!p) goto error;

	int first_step = light ? FIRST_STEP_LIGHT : FIRST_STEP;
	int i;
	for(i = 0; i < NSTEPS; i++) {
		p[i].sample_rate = nominal_sr;
		p[i].sample_count = nominal_sr * (1 << (i + first_step));
		setup_buffers(&p[i]);
		initialized_buffers++;
	}

	pd = malloc(sizeof(struct processing_data));
	if(!pd) goto error;
	pd->buffers = p;
	pd->last_tic = 0;
	pd->last_toc = 0;
	pd->last_period = 0;
	pd->reading_last_tic = 0;
	pd->reading_last_toc = 0;
	pd->reading_last_period = 0;
	pd->is_light = light;
	// Room for a period of the slowest beat and what comes after it
	pd->tracker.sample_rate = nominal_sr;
	pd->tracker.sample_count = 2 * nominal_sr;
	setup_buffers(&pd->tracker);

	cd = malloc(sizeof(struct calibration_data));
	if(!cd) goto error;
	setup_cal_data(cd);

	s = malloc(sizeof(struct snapshot));
	if(!s) goto error;
	s->timestamp = 0;
	s->notes = NULL;
	s->saved_state = 0;
	s->run = 0;
	s->run_start = 0;
	s->snap = 0;
	s->wall_time = 0;
	s->nominal_sr = nominal_sr;
	s->pb = NULL;
	s->is_old = 1;
	s->rate_only = 0;
	s->calibrate = 0;
	s->signal = 0;
	s->events_count = EVENTS_COUNT;
	s->events = malloc(EVENTS_COUNT * sizeof(uint64_t));
	if(!s->events) goto error;
	memset(s->events, 0, EVENTS_COUNT * sizeof(uint64_t));
	s->events_tictoc = malloc(EVENTS_COUNT * sizeof(unsigned char));
	if(!s->events_tictoc) goto error;
	memset(s->events_tictoc, 0, EVENTS_COUNT * sizeof(unsigned char));
	s->events_wp = 0;
	s->events_from = 0;
	s->amps_count = EVENTS_COUNT / 2;
	s->amps = malloc(s->amps_count * sizeof(*s->amps));
	if(!s->amps) goto error;
	memset(s->amps, 0, s->amps_count * sizeof(*s->amps));
	s->amps_time = malloc(s->amps_count * sizeof(*s->amps_time));
	if(!s->amps_time) goto error;
	memset(s->amps_time, 0, s->amps_count * sizeof(*s->amps_time));
	s->amps_wp = 0;
	s->trace_centering = 0;
	s->trace_zoom = 1.0;
	s->cal_state = 0;
	s->cal_percent = 0;
	s->cal_result = 0;
	s->cal_estimate_available = 0;
	s->cal_estimate_result = 0;
	s->cal_estimate_observations = 0;
	s->cal_estimate_duration = 0;
	s->audio_status = AUDIO_STATUS_UNAVAILABLE;
	s->detection_status = DETECTION_STATUS_OK;
	s->candidate_bph = 0;
	s->bph = bph;
	s->la = la;
	s->cal = cal;
	s->is_light = light;
	s->position = POS_NONE;
	s->sample_rate = s->nominal_sr * (1 + (double)s->cal / (10 * 3600 * 24));
	s->guessed_bph = s->bph ? s->bph : DEFAULT_BPH;
	s->rate = 0;
	s->be = 0;
	s->amp = 0;
	s->tic_amp = 0;
	s->toc_amp = 0;
	s->reading_us = 0;

	c = malloc(sizeof(struct computer));
	if(!c) goto error;
	c->cdata = cd;
	c->pdata = pd;
	c->actv = s;
	c->curr = snapshot_clone(s);
	if(!c->curr) goto error;
	c->recompute = 0;
	c->calibrate = 0;
	c->clear_trace = 0;
	c->clear_zero = 0;
	/* Set by the caller before the first cycle; without a callback (as in
	 * tg-expert-cli) the results are only taken from curr */
	c->bph = bph;
	c->la = la;
	c->callback = NULL;
	c->callback_data = NULL;
	c->cycles_requested = 0;
	c->cycles_done = 0;
	c->thread_joined = 0;
	g_queue_init(&c->readings);
	c->next_reading = 0;
	c->next_reading_set = 0;
	c->events_end = 0;
	c->analysed = 0;
	c->analysed_step = -1;
	c->analysed_ts = 0;
	c->analysed_bph = 0;
	c->analysed_la = 0;
	c->cycle_ts = 0;
	beat_zero_reset(&c->zero);

	if(pthread_mutex_init(&c->mutex, NULL)) goto thread_init_error;
	mutex_initialized = 1;
	if(pthread_cond_init(&c->cond, NULL)) goto thread_init_error;
	cond_initialized = 1;
	if(pthread_cond_init(&c->done_cond, NULL)) goto thread_init_error;
	done_cond_initialized = 1;
	if(pthread_create(&c->thread, NULL, computing_thread, c)) goto thread_init_error;

	return c;

thread_init_error:
	error(_("Unable to initialize computing thread"));
error:
	if(done_cond_initialized) pthread_cond_destroy(&c->done_cond);
	if(cond_initialized) pthread_cond_destroy(&c->cond);
	if(mutex_initialized) pthread_mutex_destroy(&c->mutex);

	if(c) {
		if(c->curr) snapshot_destroy(c->curr);
		free(c);
	}

	if(s) {
		free(s->amps_time);
		free(s->amps);
		free(s->events_tictoc);
		free(s->events);
		free(s);
	}

	if(cd) {
		cal_data_destroy(cd);
		free(cd);
	}

	if(pd) {
		pb_destroy(&pd->tracker);
		free(pd);
	}

	if(p) {
		for(i = 0; i < initialized_buffers; i++)
			pb_destroy(&p[i]);
		free(p);
	}

	return NULL;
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
