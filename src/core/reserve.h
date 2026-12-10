/*
    tg-expert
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

/* reserve.c: the power reserve test, without GTK. The watch, fully wound, is
 * recorded in one position in one run until it stops. The stop is the last
 * reading, once no reading has come for RESERVE_STOP_CONFIRM_S: a short loss
 * of the signal (a noise, the microphone touched) does not end the test.
 * The results compare the start, 24 hours and the end of the run down, as
 * the isochronism tests of watchmakers do (rate and amplitude at 0 h and
 * 24 h), and give the running time against the nominal reserve, if known. */

#ifndef TG_EXPERT_RESERVE_H_INCLUDED
#define TG_EXPERT_RESERVE_H_INCLUDED

#include <glib.h>

#include "trend.h"

#define RESERVE_STOP_CONFIRM_S 300 // no reading for this long: the watch has stopped
#define RESERVE_MIN_READINGS 30	   // before a stop can be found: the watch has been running
#define RESERVE_WINDOW_S 600	   // the averages at the start, at 24 h and at the end
#define RESERVE_DAY_S (24 * 3600)
#define RESERVE_LOW_AMP_1 200 // degrees: the end of the useful reserve, roughly
#define RESERVE_LOW_AMP_2 180 // below it the rate is no longer stable
#define RESERVE_MAX_NOMINAL_H TREND_MAX_HOURS

enum reserve_state {
	RESERVE_CONFIG,	  // the window asks for the position and the nominal reserve
	RESERVE_RUNNING,  // the watch runs down; the run records it
	RESERVE_STOPPED,  // no reading for RESERVE_STOP_CONFIRM_S: the watch stopped
	RESERVE_FULL,	  // the Trend is full (TREND_MAX_HOURS): the watch still runs
	RESERVE_ENDED,	  // ended by the user before the watch stopped
	RESERVE_CANCELLED // the run or its Trend ended: the test no longer controls it
};

struct reserve {
	enum reserve_state state;
	int position;	       // enum watch_position, for the whole test
	double nominal_h;      // the reserve given by the maker, 0 = unknown
	int run;	       // the run that records it
	gint64 trend_start_us; // of its Trend, 0 until the first reading: a new one is a reset
	int seen_count;	       // readings of the Trend at the last update
	int waiting_count;     // after "Keep waiting": no stop until readings come after these
	double end_s;	       // when it stopped, or ended: s since the start of the Trend
};

/* The averages of a stretch of the test */
struct reserve_window {
	double from_s, to_s;
	struct trend_stats rate, amp, be;
};

struct reserve_results {
	double running_s;		       // from the first reading to the end
	double nominal_h;		       // 0 = unknown
	struct reserve_window start, day, end; // day: around 24 h, if the watch ran that long
	int has_day;
	struct trend_stats rate;	     // the whole test, settled readings
	double accumulated_s;		     // the time gained (+) or lost over the test, s
	double amp_slope_per_h;		     // degrees per hour, over the first 24 h at most; NAN if unknown
	double below_amp_1_s, below_amp_2_s; // when the amplitude fell below 200 and 180, -1 = never
};

/**
 * @brief Prepare a test, in its configuration.
 * @param r Test to prepare.
 * @param position Position of the watch for the whole test (enum watch_position).
 * @param nominal_h Nominal reserve in hours, 0 if unknown.
 */
void reserve_init(struct reserve *r, int position, double nominal_h);
/**
 * @brief Name the run of a power reserve test.
 * @return Newly allocated, translated name; free with g_free().
 */
gchar *reserve_run_name(void);
/**
 * @brief Start the test in a run.
 * @param r Test in its configuration.
 * @param run Number of the run that records it.
 * @param t Trend of that run.
 */
void reserve_begin(struct reserve *r, int run, const struct trend *t);
/**
 * @brief Follow the run: find the stop, a full Trend, or the end of the run.
 * @param r Running test.
 * @param t Trend of the run.
 * @param now_us Current audio-clock time.
 * @param recording Whether the run is still being recorded.
 * @param run_number Number of the run being recorded.
 * @return Nonzero if the state changed.
 */
int reserve_update(struct reserve *r, const struct trend *t, gint64 now_us, int recording,
	int run_number);
/**
 * @brief The stop found was not one: wait for the watch again.
 *
 * Another stop is found only after new readings have come.
 * @param r Stopped test.
 * @param t Trend of the run.
 */
void reserve_keep_waiting(struct reserve *r, const struct trend *t);
/**
 * @brief End the test now, before the watch stops.
 * @param r Running test.
 * @param t Trend of the run.
 * @param now_us Current audio-clock time.
 */
void reserve_end(struct reserve *r, const struct trend *t, gint64 now_us);
/**
 * @brief Whether the test controls the run (running, or with its results).
 * @param r Test to inspect.
 * @return Nonzero while running, stopped, full or ended.
 */
int reserve_active(const struct reserve *r);
/**
 * @brief The time since the start of the test.
 * @param r Test to inspect.
 * @param t Trend of the run.
 * @param now_us Current audio-clock time.
 * @return Seconds since the first reading (the end once stopped), 0 before it.
 */
double reserve_elapsed_s(const struct reserve *r, const struct trend *t, gint64 now_us);
/**
 * @brief The time without readings, while running.
 * @param r Test to inspect.
 * @param t Trend of the run.
 * @param now_us Current audio-clock time.
 * @return Seconds since the last reading; 0 if not running or before the first one.
 */
double reserve_silence_s(const struct reserve *r, const struct trend *t, gint64 now_us);
/**
 * @brief The averages of a stretch of a Trend: its settled readings between two times.
 * @param t Trend to inspect.
 * @param from_s Start, seconds since the start of the Trend.
 * @param to_s End, seconds since the start of the Trend.
 * @param window Receives the averages.
 */
void reserve_window_stats(const struct trend *t, double from_s, double to_s,
	struct reserve_window *window);
/**
 * @brief The results of a test, up to its end.
 * @param t Trend of the run.
 * @param end_s End of the test, seconds since the start of the Trend.
 * @param nominal_h Nominal reserve in hours, 0 if unknown.
 * @param res Receives the results.
 */
void reserve_results(const struct trend *t, double end_s, double nominal_h,
	struct reserve_results *res);
/**
 * @brief The results as text, for the notes of the run.
 * @param res Results to describe.
 * @param state RESERVE_STOPPED, RESERVE_FULL or RESERVE_ENDED.
 * @param position Position of the watch.
 * @return Owned UTF-8 text; free with g_free().
 */
gchar *reserve_results_text(const struct reserve_results *res, int state, int position);

#endif
