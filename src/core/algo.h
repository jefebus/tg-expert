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

/**
 * @brief Access one recorded signal-processing stage.
 * @param trace Trace containing the stage data.
 * @param stage Stage index; TRACE_STAGE_COUNT selects smoothing storage.
 * @return Pointer into trace-owned sample data.
 */
static inline float *algorithm_trace_stage(struct algorithm_trace *trace, int stage)
{
	return trace->data + (size_t)stage * trace->count;
}

/**
 * @brief Access the smoothed waveform stored after the trace stages.
 * @param trace Trace containing the waveform.
 * @return Pointer into trace-owned sample data.
 */
static inline float *algorithm_trace_smooth(struct algorithm_trace *trace)
{
	return algorithm_trace_stage(trace, TRACE_STAGE_COUNT);
}

/**
 * @brief Enable or disable capture of algorithm diagnostic traces.
 * @param enabled Nonzero to capture traces.
 */
void algorithm_trace_enable(int enabled);
/**
 * @brief Check whether diagnostic trace capture is enabled.
 * @return Nonzero if enabled.
 */
int algorithm_trace_enabled(void);

struct processing_buffers {
	int sample_rate;
	int sample_count;
	float *samples, *samples_sc, *waveform, *waveform_sc, *tic_wf, *slice_wf, *tic_c;
	float *smooth_waveform;
	int smooth_count;
	fftwf_complex *fft, *sc_fft, *tic_fft, *toc_fft, *slice_fft, *match_fft;
	fftwf_plan plan_a, plan_b, plan_c, plan_d, plan_e, plan_f, plan_g;
	struct filter *hpf, *lpf;
	double period, sigma, be, waveform_max, phase, tic_pulse, toc_pulse, amp;
	double tic_fall_offset, toc_fall_offset;
	/* The 0 ms of the graphs, in samples before tic and toc (beat_zero.c) */
	double tic_zero, toc_zero;
	int zero_set; // 0: not known, as in older files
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

/**
 * @brief Allocate processing storage and FFT plans.
 * @param b Buffer descriptor with sample_rate and sample_count already set.
 */
void setup_buffers(struct processing_buffers *b);
/**
 * @brief Release storage and FFT plans created by setup_buffers().
 * @param b Processing buffers to clean up.
 */
void pb_destroy(struct processing_buffers *b);
/**
 * @brief Copy the processing results needed by a snapshot.
 * @param p Processing buffers to copy.
 * @return Owned copy; release with pb_destroy_clone().
 */
struct processing_buffers *pb_clone(struct processing_buffers *p);
/**
 * @brief Release a processing-results copy.
 * @param p Copy returned by pb_clone().
 */
void pb_destroy_clone(struct processing_buffers *p);
/**
 * @brief Analyse a block of watch audio.
 *
 * Conditions the samples, detects the period and beats, and derives the
 * waveform and measurement results when the signal permits.
 * @param p Processing buffers containing the input samples and results.
 * @param bph Expected beats per hour, or zero to guess.
 * @param la Lift angle in degrees.
 * @param light Nonzero for the light algorithm.
 */
void process(struct processing_buffers *p, int bph, double la, int light);
/**
 * @brief The first part of process(): the period, the waveform, and tic and toc in it.
 *
 * All that is needed to choose the best of several windows; p->ready is nonzero on success.
 * @param p Processing buffers containing the input samples and results.
 * @param bph Expected beats per hour, or zero to guess.
 * @param light Nonzero for the light algorithm.
 */
void process_period(struct processing_buffers *p, int bph, int light);
/**
 * @brief The second part of process(): the amplitude and the time of each beat.
 *
 * Does nothing if process_period() did not succeed.
 * @param p Processing buffers after process_period().
 * @param la Lift angle in degrees.
 */
void process_beats(struct processing_buffers *p, double la);
/**
 * @brief Locate the latest beats with the results of an analysis just before.
 *
 * Much cheaper than process(): the period and the sound of the beats are those of p,
 * and only the events are looked for, in the audio of t.
 * @param t Buffers with the input samples, timestamp and events_from set, of the sample
 * rate of p; receives events, events_tictoc and period.
 * @param p Buffers processed a moment before, ready.
 * @param light Nonzero for the light algorithm.
 */
void track_beats(struct processing_buffers *t, const struct processing_buffers *p, int light);
/**
 * @brief Put back as not ready the buffers whose period disagrees with the
 * reference (the beat rate of the cycles before), if another ready buffer
 * agrees with it. A long window can lock on a harmonic (each beat taken as a
 * period) while the shorter ones keep the beat rate: chosen as the longest,
 * it would give events between the beats and swap tic and toc. When none
 * agrees, the beat rate has changed and nothing is rejected.
 * @param buffers Array of NSTEPS processing buffers, processed.
 * @param reference_period Period of the cycles before, in samples; 0 if none.
 */
void reject_inconsistent_periods(struct processing_buffers *buffers, double reference_period);
/**
 * @brief Select the longest ready analysis buffer with acceptable period variance.
 * @param buffers Array of NSTEPS processing buffers.
 * @return Selected index, or -1 if none qualifies.
 */
int select_best_ready_buffer(const struct processing_buffers *buffers);
/**
 * @brief Allocate calibration observation storage.
 * @param cd Calibration state to initialize.
 */
void setup_cal_data(struct calibration_data *cd);
/**
 * @brief Release calibration observation storage.
 * @param cd Calibration state initialized by setup_cal_data().
 */
void cal_data_destroy(struct calibration_data *cd);
/**
 * @brief Estimate time-base calibration from collected phase observations.
 * @param cd Calibration observations.
 * @param estimate Receives the estimate.
 * @return Nonzero if an estimate could be calculated.
 */
int estimate_calibration(const struct calibration_data *cd, struct calibration_estimate *estimate);
/**
 * @brief Test a block for the calibration reference period.
 * @param p Processing buffers containing the input samples.
 * @return Zero if the period was found, nonzero otherwise.
 */
int test_cal(struct processing_buffers *p);
/**
 * @brief Process a calibration block and collect a phase observation.
 *
 * When the observation set is complete, computes the time-base correction.
 * @param p Processing buffers containing the input samples.
 * @param cd Calibration state to update.
 * @return Zero on success, nonzero if the signal cannot be processed.
 */
int process_cal(struct processing_buffers *p, struct calibration_data *cd);

#endif
