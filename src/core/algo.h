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

/* algo.c: the signal analysis (beat detection, rate, beat error, amplitude,
 * calibration). */

#ifndef TG_EXPERT_ALGO_H_INCLUDED
#define TG_EXPERT_ALGO_H_INCLUDED

#include <stddef.h>
#include <stdint.h>
#include <complex.h> // before fftw3.h: fftwf_complex is then the C99 complex type
#include <fftw3.h>

enum algorithm_parameter {
	ALG_FILTER,
	ALG_NOISE_WINDOW,
	ALG_NOISE_SEGMENT,
	ALG_NOISE_THRESHOLD,
	ALG_TAPER,
	ALG_LOBES,
	ALG_GUESS_SEARCH,
	ALG_HARMONIC,
	ALG_DOUBLE_TRIGGER,
	ALG_PERIOD_REFINE,
	ALG_BE_SEARCH,
	ALG_TIC_SMOOTH,
	ALG_EVENT_SEARCH,
	ALG_TRIM,
	ALG_AMP_SMOOTH,
	ALG_AMP_SMOOTH_STRENGTH,
	ALG_AMP_FALL_THRESHOLD,
	ALG_AMP_INITIAL,
	ALG_AMP_NOISE,
	ALG_AMP_LIMIT,
	ALG_AMP_STEP,
	ALG_AMP_MIN,
	ALG_AMP_DIFFERENCE,
	ALG_AMP_ONSET_GAP,
	ALG_AMP_ONSET_BURST,
	ALG_PERIOD_LIMIT,
	ALG_PERIOD_SIGMA,
	ALG_CAL_COUNT,
	ALG_CAL_EDGE,
	ALG_CAL_INTERVAL,
	ALG_CAL_PRECISION,
	ALG_CAL_LOCK_LOW,
	ALG_CAL_LOCK_HIGH,
	ALG_COUNT
};
extern double algorithm_parameters[ALG_COUNT];

enum detection_status {
	DETECTION_STATUS_OK,
	DETECTION_STATUS_NO_WAVEFORM,
	DETECTION_STATUS_PERIOD_TOO_LONG,
	DETECTION_STATUS_NO_BEAT,
	DETECTION_STATUS_UNSTABLE,
	DETECTION_STATUS_RATE_ONLY,
	DETECTION_STATUS_AMPLITUDE_NOT_FOUND,
	DETECTION_STATUS_AMPLITUDE_TOO_LOW,
	DETECTION_STATUS_AMPLITUDE_TOO_HIGH,
	DETECTION_STATUS_AMPLITUDE_INCONSISTENT
};

enum algorithm_trace_stage {
	TRACE_RAW,
	TRACE_HIGHPASS,
	TRACE_NOISE,
	TRACE_RECTIFIED,
	TRACE_ENVELOPE,
	TRACE_DC,
	TRACE_TAPER,
	TRACE_STAGE_COUNT
};

struct algorithm_trace {
	int count, sample_rate, noise_applied, smooth_count;
	int tic_valid, tic_index;
	int threshold_valid, threshold_accepted;
	double threshold;
	float peak;
	float data[];
};

static inline float *algorithm_trace_stage(struct algorithm_trace *trace, int stage)
{
	return trace->data + (size_t)stage * trace->count;
}

static inline float *algorithm_trace_smooth(struct algorithm_trace *trace)
{
	return algorithm_trace_stage(trace, TRACE_STAGE_COUNT);
}

void algorithm_trace_enable(int enabled);
int algorithm_trace_enabled(void);

struct processing_buffers {
	int sample_rate;
	int sample_count;
	float *samples, *samples_sc, *waveform, *waveform_sc, *tic_wf, *slice_wf, *tic_c;
	float *smooth_waveform;
	int smooth_count;
	fftwf_complex *fft, *sc_fft, *tic_fft, *slice_fft;
	fftwf_plan plan_a, plan_b, plan_c, plan_d, plan_e, plan_f, plan_g;
	struct filter *hpf, *lpf;
	double period, sigma, be, waveform_max, phase, tic_pulse, toc_pulse, amp;
	double tic_fall_offset, toc_fall_offset;
	double previous_period;
	double candidate_period;
	double cal_phase;
	int waveform_max_i;
	int tic, toc;
	int ready;
	int period_ready;
	enum detection_status detection_status;
	uint64_t timestamp, last_tic, last_toc, events_from;
	uint64_t *events;
	unsigned char *events_tictoc;
	float amp_history;
	int debug_size;
	float *debug;
	struct algorithm_trace *trace;
	int trace_failed;
};

struct calibration_data {
	int wp;
	int size;
	int state;
	double calibration;
	uint64_t start_time;
	double *times;
	double *phases;
	uint64_t *events;
};

struct calibration_estimate {
	double calibration;
	double uncertainty;
	double duration;
	int observations;
};

void setup_buffers(struct processing_buffers *b);
void pb_destroy(struct processing_buffers *b);
struct processing_buffers *pb_clone(struct processing_buffers *p);
void pb_destroy_clone(struct processing_buffers *p);
void process(struct processing_buffers *p, int bph, double la, int light);
int select_best_ready_buffer(const struct processing_buffers *buffers);
void setup_cal_data(struct calibration_data *cd);
void cal_data_destroy(struct calibration_data *cd);
int estimate_calibration(const struct calibration_data *cd, struct calibration_estimate *estimate);
int test_cal(struct processing_buffers *p);
int process_cal(struct processing_buffers *p, struct calibration_data *cd);

#endif
