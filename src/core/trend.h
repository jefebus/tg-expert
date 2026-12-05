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

/* trend.c: long-term statistics of the live measurement */

#ifndef TG_EXPERT_TREND_H_INCLUDED
#define TG_EXPERT_TREND_H_INCLUDED

#include <glib.h>

#include "computer.h"
#include "watch_position.h"

#define TREND_INTERVAL_S 2 // one reading every 2 s
#define TREND_MAX_HOURS 100
#define TREND_MAX_SETTLING_S 3600
#define TREND_GUESS_CHANGE_S 60 // a guessed bph must differ this long to restart the trend
#define TREND_MAX_SAMPLES (TREND_MAX_HOURS * 3600 / TREND_INTERVAL_S)

struct trend_sample {
	float t;		// s since the start of the recording
	float rate;		// s/d
	float amp;		// deg, 0 = not available
	float be;		// ms
	float tic_amp, toc_amp; // deg, 0 = not available (or a file without them)
	signed char position;	// enum watch_position
	unsigned char settling;
};

struct trend_stats {
	int n;
	double sum, sumsq, min, max;
};

struct trend_plot_ranges {
	double rate_min, rate_max;
	double amp_min, amp_max;
	double be_min, be_max;
};

struct trend {
	struct trend_sample *samples;
	int count, capacity;
	int full;			  // TREND_MAX_SAMPLES reached: recording stopped
	int frozen;			  // copy kept by a snapshot tab
	gint64 start_us, last_us, end_us; // audio_clock_us() time; end_us only if frozen
	gint64 settling_until_us;
	// settings the readings were taken with
	int bph, cal, nominal_sr, is_light, algorithm_custom;
	double la;
	gint64 guess_mismatch_us; // since when the guessed bph differs from bph, 0 if it does not
	/* All the readings were deleted by the user (TG-45): the recording goes on with
	 * the same start and settings instead of starting over at 0 */
	int emptied;
	struct trend_stats rate, amp, be;
	struct trend_stats tic_amp, toc_amp; /* 0-count when not separately available */
	struct trend_stats pos_rate[POS_COUNT], pos_amp[POS_COUNT], pos_be[POS_COUNT];
	/* Tic and toc amplitudes per position (files of older versions have none) */
	struct trend_stats pos_tic_amp[POS_COUNT], pos_toc_amp[POS_COUNT];
};

struct trend *trend_new(void);
void trend_free(struct trend *t);
struct trend *trend_clone(const struct trend *t);
void trend_reset(struct trend *t);
void trend_start_settling(struct trend *t, int seconds);
void trend_update(struct trend *t, const struct snapshot *s, int position);
int trend_set_samples(struct trend *t, const float *tm, const float *rate, const float *amp,
	const float *be, const int *position, const int *settling, int count, double elapsed);
/* The tic and toc amplitudes of the readings set by trend_set_samples() (from a file),
 * with their statistics. Returns 1, leaving them unavailable, if they do not fit. */
int trend_set_tic_toc(struct trend *t, const float *tic, const float *toc, int count);
/* The amplitudes scaled to another lift angle (measured with the wrong one) */
int trend_rescale_lift_angle(struct trend *t, double la);
/* The readings from t0 to t1, both included (s since the start, in either order) */
int trend_range_count(const struct trend *t, double t0, double t1);
/* Cut the time range from t0 to t1 out of the Trend (TG-45), with its readings if it has
 * any (it may be a silence): the readings after it move back by its length, so the two
 * parts meet without a gap, and the recording is that much shorter. The statistics are
 * computed again from the rest, with the same rules (settling and readings without
 * amplitude left out). A live trend goes on recording after the join. The range is kept
 * within the recording; one shorter than a reading interval and without readings is not
 * cut. Returns how many readings were deleted, or -1 if nothing was cut. */
int trend_delete_range(struct trend *t, double t0, double t1);
/* The range is long enough, and within the recording, to be deleted */
int trend_range_deletable(const struct trend *t, double t0, double t1);
double trend_elapsed(const struct trend *t);
double trend_stats_mean(const struct trend_stats *s);
double trend_stats_sd(const struct trend_stats *s);
void trend_get_plot_ranges(const struct trend *t, double t0, double t1, double fixed_rate,
	double fixed_be, struct trend_plot_ranges *ranges);

#endif
