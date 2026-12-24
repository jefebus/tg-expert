/*
    tg
    Copyright (C) 2015 Marcello Mamino
    Copyright (C) 2026 jefebus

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

/* The analysis cycles on the audio of the input buffer (audio_buffer.h).
 * It does not use PortAudio: the buffer is filled by audio.c. */

#include "tg.h"
#include "audio_buffer.h"

uint64_t get_timestamp(int light)
{
	pthread_mutex_lock(&audio_mutex);
	uint64_t ts = light ? timestamp / 2 : timestamp;
	pthread_mutex_unlock(&audio_mutex);
	return ts;
}

/* The analysis timestamp, and the audio_clock_us() time it corresponds to */
uint64_t get_timestamp_clock(int light, gint64 *clock_us)
{
	pthread_mutex_lock(&audio_mutex);
	uint64_t ts = light ? timestamp / 2 : timestamp;
	*clock_us = audio_clock_us();
	pthread_mutex_unlock(&audio_mutex);
	return ts;
}

/* Copy into each of the count buffers the audio that ends at the analysis timestamp
 * end, or the latest audio if end is 0 or not reached yet. The caller makes sure that
 * the audio from end back to the longest buffer is still in the input buffer. */
static void fill_buffers(struct processing_buffers *ps, int count, int light, uint64_t end)
{
	pthread_mutex_lock(&audio_mutex);
	uint64_t ts = timestamp;
	int wp = write_pointer;
	pthread_mutex_unlock(&audio_mutex);

	if(light) ts /= 2;
	uint64_t back = end && end < ts ? ts - end : 0; // samples newer than end
	ts -= back;

	int i;
	for(i = 0; i < count; i++) {
		ps[i].timestamp = ts;

		long start = (long)wp - (long)back - ps[i].sample_count;
		while(start < 0)
			start += PA_BUFF_SIZE;
		int len = (int)MIN((long)ps[i].sample_count, (long)PA_BUFF_SIZE - start);
		memcpy(ps[i].samples, pa_buffers + start, len * sizeof(*pa_buffers));
		if(len < ps[i].sample_count)
			memcpy(ps[i].samples + len, pa_buffers,
				(ps[i].sample_count - len) * sizeof(*pa_buffers));
	}
}

/* One analysis step, in a thread of its own */
struct step_job {
	struct processing_buffers *p;
	int bph;
	int light;
};

static void *step_thread(void *data)
{
	struct step_job *job = data;
	process_period(job->p, job->bph, job->light);
	return NULL;
}

/* Process all the steps at once, the longest (the slowest) in this thread
 * and the others in threads of their own. The steps of a cycle do not depend
 * on each other: they share only their inputs, set before. Returns 1 if the
 * threads could not be started (nothing has been processed then). */
static int process_steps_parallel(struct processing_buffers *p, int bph, int light)
{
	pthread_t threads[NSTEPS - 1];
	struct step_job jobs[NSTEPS - 1];
	int started = 0;
	for(int i = 0; i < NSTEPS - 1; i++) {
		jobs[i] = (struct step_job){.p = &p[i], .bph = bph, .light = light};
		if(pthread_create(&threads[i], NULL, step_thread, &jobs[i])) break;
		started++;
	}
	if(started < NSTEPS - 1) {
		for(int i = 0; i < started; i++)
			pthread_join(threads[i], NULL);
		// The steps already done are processed again, in order, by the caller
		return 1;
	}
	process_period(&p[NSTEPS - 1], bph, light);
	for(int i = 0; i < NSTEPS - 1; i++)
		pthread_join(threads[i], NULL);
	return 0;
}

int analyze_pa_data(
	struct processing_data *pd, int bph, double la, uint64_t events_from, uint64_t end)
{
	struct processing_buffers *p = pd->buffers;
	fill_buffers(p, NSTEPS, pd->is_light, end);
	/* Trend readings keep their own reference, independent of the live cadence.
	 * Live cycles follow that reference once available: a transient harmonic in
	 * between readings must not establish a competing tic/toc polarity. */
	uint64_t *last_tic = end ? &pd->reading_last_tic : &pd->last_tic;
	uint64_t *last_toc = end ? &pd->reading_last_toc : &pd->last_toc;
	double *last_period = end ? &pd->reading_last_period : &pd->last_period;
	int use_reading = !end && pd->reading_last_period > 0;
	uint64_t reference_tic = use_reading ? pd->reading_last_tic : *last_tic;
	uint64_t reference_toc = use_reading ? pd->reading_last_toc : *last_toc;
	double reference_period = use_reading ? pd->reading_last_period : *last_period;

	int i;
	for(i = 0; i < NSTEPS; i++) {
		p[i].candidate_period = 0;
		p[i].ready = 0;
		p[i].period_ready = 0;
		p[i].last_tic = reference_tic;
		p[i].last_toc = reference_toc;
		p[i].previous_period = reference_period;
		p[i].events_from = events_from;
	}
	debug("\nSTART OF COMPUTATION CYCLE\n\n");
	/* The steps run in parallel. In order, a step is processed only if the
	 * one before found a period, so the later steps are then put back as if
	 * not processed: nothing reads them but these flags. The algorithm trace
	 * (debug view) keeps the processing in order. */
#ifdef DEBUG
	int parallel = 0; // in order, so that the debug messages of a step stay together
#else
	int parallel =
		!algorithm_trace_enabled() && !process_steps_parallel(p, bph, pd->is_light);
#endif
	for(i = 0; i < NSTEPS; i++) {
		if(!parallel) {
			debug("-- step %d: %.0f s window\n", i,
				(double)p[i].sample_count / p[i].sample_rate);
			process_period(&p[i], bph, pd->is_light);
		}
		if(!p[i].period_ready) break;
		debug("step %d : %f +- %f\n", i, p[i].period / p[i].sample_rate,
			p[i].sigma / p[i].sample_rate);
	}
	for(int j = i + 1; j < NSTEPS; j++) {
		p[j].candidate_period = 0;
		p[j].ready = 0;
		p[j].period_ready = 0;
	}
	reject_inconsistent_periods(p, reference_period);
	int selected = select_best_ready_buffer(p);
	if(selected >= 0) {
		// The other steps were only needed to choose this one
		process_beats(&p[selected], la);
		*last_tic = p[selected].last_tic;
		*last_toc = p[selected].last_toc;
		*last_period = p[selected].period;
		debug("%f +- %f\n", p[selected].period / p[selected].sample_rate,
			p[selected].sigma / p[selected].sample_rate);
	} else {
		debug("---\n");
	}
	return i;
}

void track_pa_data(struct processing_data *pd, int step, uint64_t events_from)
{
	fill_buffers(&pd->tracker, 1, pd->is_light, 0);
	pd->tracker.events_from = events_from;
	track_beats(&pd->tracker, &pd->buffers[step], pd->is_light);
}

int analyze_pa_data_cal(struct processing_data *pd, struct calibration_data *cd)
{
	struct processing_buffers *p = pd->buffers;
	fill_buffers(p, NSTEPS, pd->is_light, 0);

	int i, j;
	int failed_signal = NSTEPS - 1;
	debug("\nSTART OF CALIBRATION CYCLE\n\n");
	for(j = 0; p[j].sample_count < 2 * p[j].sample_rate; j++)
		;
	for(i = 0; i + j < NSTEPS - 1; i++) {
		if(test_cal(&p[i + j])) {
			failed_signal = i ? i + j : 0;
			break;
		}
	}
	if(process_cal(&p[NSTEPS - 1], cd)) return failed_signal;
	return NSTEPS;
}
