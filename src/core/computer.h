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

/* computer.c: the analysis thread and the snapshots of its results */

#ifndef TG_EXPERT_COMPUTER_H_INCLUDED
#define TG_EXPERT_COMPUTER_H_INCLUDED

#include <stdint.h>
#include <pthread.h>
#include <glib.h>

#include "algo.h"
#include "audio.h"
#include "beat_zero.h"
#include "watch_position.h"

struct snapshot {
	struct processing_buffers *pb;
	int is_old;
	int rate_only;
	uint64_t timestamp;
	int is_light;

	int nominal_sr;
	int calibrate;
	int bph;
	double la; // deg
	int cal;   // 0.1 s/d

	int events_count;
	uint64_t *events;	      // used in cal+timegrapher mode
	unsigned char *events_tictoc; //< Tic or Toc for each event
	int events_wp;		      // used in cal+timegrapher mode
	uint64_t events_from;	      // used only in timegrapher mode

	/** Allocated arrays of amplitude measurements and timestamps */
	float *amps;	     //< Circ buffer with history of amplitude measurements
	uint64_t *amps_time; //< Timestamps for amps
	int amps_wp;	     //< Index of recent amp in amps
	int amps_count;	     //< Number of amplitude samples

	int signal;
	int audio_status;
	enum detection_status detection_status;

	int cal_state;
	int cal_percent;
	int cal_result; // 0.1 s/d
	int cal_estimate_available;
	int cal_estimate_result; // 0.1 s/d
	int cal_estimate_observations;
	double cal_estimate_duration;

	// data dependent on bph, la, cal
	double sample_rate;
	int guessed_bph;
	int candidate_bph;
	double rate;
	double be;
	double amp;
	double tic_amp; /* 0 = not available separately */
	double toc_amp; /* 0 = not available separately */

	/** A Trend reading (computer_take_reading): audio_clock_us() time at which its
	 *  analysed audio ends, a multiple of TREND_INTERVAL_S of the input. 0 otherwise. */
	gint64 reading_us;

	double trace_centering;
	double trace_zoom;

	int position; // enum watch_position, set by the user on snapshot tabs

	/** Free text notes of a saved snapshot (UTF-8), NULL if none. Owned: deep-copied
	 *  by snapshot_clone() and freed by snapshot_destroy(). Never set on live data. */
	char *notes;

	/** 1 for a run (tramo): a period of continuous recording, from Record to
	 *  Stop, with its Trend and the real-time tab as it was at its end (or
	 *  when the session was saved). 0 for snapshots taken by the user, which
	 *  do not stop the recording. Stored as the optional "role" field ("run";
	 *  files of 0.11.x before runs wrote "saved-state", read as a run). Older
	 *  readers treat everything as a snapshot. */
	int saved_state;
	/** The run: a run's own number, or for a snapshot the run it was taken
	 *  in; 0 = unknown (older files). Optional field "run". */
	int run;
	/** For a run: when it started, seconds since 1970 UTC, 0 = unknown.
	 *  Optional field "run_start". It ended at wall_time. */
	int64_t run_start;
	/** For a snapshot: its number within its run (the M of "N.M"), given
	 *  when it is taken and kept, 0 = none. Optional field "snap". */
	int snap;

	/** When the snapshot was taken (for a run, when it ended or was saved): seconds since
	 *  1970-01-01 UTC, 0 = unknown (older files, live data). timestamp above
	 *  is the audio sample counter, which does not give a date. Stored as the
	 *  optional "wall_time" field. */
	int64_t wall_time;
};

struct computer {
	pthread_t thread;
	int thread_joined;
	pthread_mutex_t mutex;
	pthread_cond_t cond;
	pthread_cond_t done_cond; // signalled when a cycle ends (computer_wait_cycle)

	// controlled by interface
	int recompute;
	int calibrate;
	int bph;
	double la; // deg
	int clear_trace;
	int clear_zero; // start the 0 ms of the tic and toc graphs over
	void (*callback)(void *);
	void *callback_data;
	/* Analysis cycles asked for by a recording played at maximum speed
	 * (TG-07): each cycle sets cycles_done to the cycles_requested it
	 * started with, so it served every request made before it began */
	uint64_t cycles_requested;
	uint64_t cycles_done;

	struct processing_data *pdata;
	struct calibration_data *cdata;
	struct beat_zero zero; // the 0 ms of the tic and toc graphs

	struct snapshot *actv;
	struct snapshot *curr;

	/* Trend readings (computer.c): cycles whose analysed audio ends exactly at a
	 * multiple of TREND_INTERVAL_S of the input, whatever the pace of the cycles,
	 * so that live, real-time and maximum-speed analyses give the same readings */
	GQueue readings;       // struct snapshot *, oldest first
	uint64_t next_reading; // analysis timestamp of the next one
	int next_reading_set;
	uint64_t events_end; // timestamp of the latest cycle that gave paperstrip events

	/* The last analysis of all the steps, which the live cycles in between go on from
	 * (computer.c, analysis_due) */
	int analysed;	      // 0 = none to go on from
	int analysed_step;    // the step shown, -1 = no beats
	uint64_t analysed_ts; // where its audio ends
	int analysed_bph;     // with these settings
	double analysed_la;
	uint64_t cycle_ts; // input timestamp of the last cycle
};

/**
 * @brief Forget the beats and amplitudes shown on the paperstrip.
 * @param s Snapshot to clear.
 */
void snapshot_clear_trace(struct snapshot *s);
/**
 * @brief Deep-copy a snapshot and its owned results.
 * @param s Snapshot to copy.
 * @return Owned copy; release with snapshot_destroy().
 */
struct snapshot *snapshot_clone(struct snapshot *s);
/**
 * @brief Release a snapshot and its owned results.
 * @param s Snapshot to release.
 */
void snapshot_destroy(struct snapshot *s);
/**
 * @brief Join the analysis thread once it terminates.
 * @param c Computer whose thread is to be joined.
 */
void computer_join(struct computer *c);
/**
 * @brief Join the analysis thread and release its state.
 * @param c Computer to destroy.
 */
void computer_destroy(struct computer *c);
/**
 * @brief Create the analysis state and start its worker thread.
 * @param nominal_sr Nominal sample rate in Hz.
 * @param bph Expected beats per hour, or zero to guess.
 * @param la Lift angle in degrees.
 * @param cal Calibration in tenths of a second per day.
 * @param light Nonzero for the light algorithm.
 * @return Computer state, or NULL if startup fails.
 */
struct computer *start_computer(int nominal_sr, int bph, double la, int cal, int light);
/**
 * @brief Lock the computer state for access by the caller.
 * @param c Computer to lock.
 */
void lock_computer(struct computer *c);
/**
 * @brief Unlock the computer state and signal a pending recomputation.
 * @param c Computer to unlock.
 */
void unlock_computer(struct computer *c);
/**
 * @brief Start the 0 ms of the tic and toc graphs over in the next cycle.
 * @param c Computer, not locked by the caller; NULL does nothing.
 */
void computer_clear_zero(struct computer *c);
/**
 * @brief Wait for a requested analysis cycle to finish.
 * @param c Computer to wait on.
 * @param cycle Requested cycle number.
 * @param timeout_ms Maximum wait in milliseconds.
 * @return Nonzero if completed, zero on timeout or termination.
 */
int computer_wait_cycle(struct computer *c, uint64_t cycle, int timeout_ms);
/* The oldest Trend reading not taken yet, NULL if none; with the computer locked.
 * The caller owns it (snapshot_destroy). */
/**
 * @brief Remove the oldest queued Trend reading.
 * @param c Computer; its lock must be held by the caller.
 * @return Owned snapshot, or NULL if the queue is empty; release with snapshot_destroy().
 */
struct snapshot *computer_take_reading(struct computer *c);
/**
 * @brief Compute displayed measurements from a snapshot's analysis results.
 * @param s Snapshot to update.
 */
void compute_results(struct snapshot *s);

#endif
