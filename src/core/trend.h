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

/* Marks of events on the Trend, set by the user while recording: the watch
 * adjusted (regulator, stud), wound, or anything else with a note. The
 * changes of position are marked from the readings themselves. */
enum trend_mark_kind {
	TREND_MARK_NOTE,   // another event, described by its text
	TREND_MARK_ADJUST, // the rate or beat error adjusted (regulator, stud)
	TREND_MARK_WIND,   // the watch wound
	TREND_MARK_KINDS
};
#define TREND_MARK_TEXT_MAX 63 // bytes of UTF-8
#define TREND_MAX_MARKS 1000

struct trend_mark {
	float t;			    // s since the start of the recording
	int kind;			    // enum trend_mark_kind
	char text[TREND_MARK_TEXT_MAX + 1]; // optional, UTF-8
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
	struct trend_mark *marks; // in order of time (files of older versions have none)
	int mark_count, mark_capacity;
};

/**
 * @brief Create an empty Trend.
 * @return Owned Trend, or NULL on allocation failure; release with trend_free().
 */
struct trend *trend_new(void);
/**
 * @brief Release a Trend and its readings.
 * @param t Trend to release, or NULL.
 */
void trend_free(struct trend *t);
/**
 * @brief Make a frozen copy of a Trend.
 * @param t Trend to copy, or NULL.
 * @return Owned copy, or NULL on failure; release with trend_free().
 */
struct trend *trend_clone(const struct trend *t);
/**
 * @brief Clear a Trend while retaining its sample storage and settling deadline.
 * @param t Trend to reset.
 */
void trend_reset(struct trend *t);
/**
 * @brief Start or clear the settling interval of a live Trend.
 * @param t Trend to update.
 * @param seconds Settling duration; zero clears it.
 */
void trend_start_settling(struct trend *t, int seconds);
/**
 * @brief Record a usable analysis result in the live Trend.
 *
 * Rejects unsuitable signals, maintains statistics and restarts the Trend
 * when measurement settings make the previous readings incomparable.
 * @param t Live Trend to update.
 * @param s Analysis snapshot.
 * @param position Watch position for the reading.
 */
void trend_update(struct trend *t, const struct snapshot *s, int position);
/**
 * @brief Load and freeze Trend readings from a file.
 * @param t Destination Trend with measurement settings already set.
 * @param tm Reading times in seconds.
 * @param rate Rates in seconds per day.
 * @param amp Amplitudes in degrees, or NULL if unavailable.
 * @param be Beat errors in milliseconds.
 * @param position Position identifiers, or NULL if unknown.
 * @param settling Settling flags, or NULL.
 * @param count Number of readings in each array.
 * @param elapsed Recording duration in seconds.
 * @return Zero on success, nonzero if data is invalid or allocation fails.
 */
int trend_set_samples(struct trend *t, const float *tm, const float *rate, const float *amp,
	const float *be, const int *position, const int *settling, int count, double elapsed);
/* The tic and toc amplitudes of the readings set by trend_set_samples() (from a file),
 * with their statistics. Returns 1, leaving them unavailable, if they do not fit. */
/**
 * @brief Add separate tic and toc amplitudes to loaded readings.
 * @param t Trend previously filled by trend_set_samples().
 * @param tic Tic amplitudes in degrees.
 * @param toc Toc amplitudes in degrees.
 * @param count Number of amplitudes; must match the Trend.
 * @return Zero on success, nonzero if the arrays do not fit.
 */
int trend_set_tic_toc(struct trend *t, const float *tic, const float *toc, int count);
/* The amplitudes scaled to another lift angle (measured with the wrong one) */
/**
 * @brief Correct recorded amplitudes for a different lift angle.
 * @param t Trend to correct.
 * @param la Correct lift angle in degrees.
 * @return Zero on success, nonzero for invalid input.
 */
int trend_rescale_lift_angle(struct trend *t, double la);

/* Why two Trends cannot be joined (trend_append) */
enum trend_append_error {
	TREND_APPEND_OK,
	TREND_APPEND_BPH,  // taken at different frequencies
	TREND_APPEND_FULL, // too many readings or marks for one Trend
	TREND_APPEND_MEMORY
};
/**
 * @brief Put the readings and marks of another Trend right after those of a Trend.
 *
 * Both are kept Trends of closed runs. The readings of @p b go after the end of
 * @p a, one reading interval after its last one at the soonest, with their
 * positions and settling; its amplitudes are scaled to the lift angle of @p a
 * if it differs (rates and beat errors do not depend on it). The settings of
 * @p a are kept. The statistics are computed again.
 * @param a Trend that grows; unchanged on failure.
 * @param b Trend whose readings and marks are added; not changed.
 * @param join_s Receives where the readings of @p b start in @p a (s), or NULL.
 * @return TREND_APPEND_OK, or why they cannot be joined.
 */
int trend_append(struct trend *a, const struct trend *b, double *join_s);
/* The readings from t0 to t1, both included (s since the start, in either order) */
/**
 * @brief Count readings in an inclusive time range.
 * @param t Trend to inspect.
 * @param t0 First endpoint in seconds since the start.
 * @param t1 Second endpoint in seconds since the start.
 * @return Number of readings in the range.
 */
int trend_range_count(const struct trend *t, double t0, double t1);
/* Cut the time range from t0 to t1 out of the Trend (TG-45), with its readings and marks if
 * it has any (it may be a silence): the readings after it move back by its length, so the two
 * parts meet without a gap, and the recording is that much shorter. The statistics are
 * computed again from the rest, with the same rules (settling and readings without
 * amplitude left out). A live trend goes on recording after the join. The range is kept
 * within the recording; one shorter than a reading interval and without readings is not
 * cut. Returns how many readings were deleted, or -1 if nothing was cut. */
/**
 * @brief Remove a time range and join the remaining parts of a Trend.
 *
 * Clips the range to the recording, shifts later readings back and rebuilds
 * the statistics. A live Trend continues recording after the join.
 * @param t Trend to edit.
 * @param t0 First endpoint in seconds since the start.
 * @param t1 Second endpoint in seconds since the start.
 * @return Number of readings deleted, or -1 if no range was cut.
 */
int trend_delete_range(struct trend *t, double t0, double t1);
/* The range is long enough, and within the recording, to be deleted */
/**
 * @brief Check whether a time range can be removed.
 * @param t Trend to inspect.
 * @param t0 First endpoint in seconds since the start.
 * @param t1 Second endpoint in seconds since the start.
 * @return Nonzero if the range can be deleted.
 */
int trend_range_deletable(const struct trend *t, double t0, double t1);
/**
 * @brief Get elapsed recording time.
 * @param t Trend to inspect.
 * @return Elapsed seconds, or zero without readings.
 */
double trend_elapsed(const struct trend *t);
/**
 * @brief Get the time of now in a live Trend, as a mark would have it.
 * @param t Trend to inspect.
 * @return Seconds since the start, or zero before the first reading.
 */
double trend_now_s(const struct trend *t);
/**
 * @brief Add a mark of an event.
 *
 * The mark goes in order of time; its text is cut to TREND_MARK_TEXT_MAX bytes
 * on a character boundary.
 * @param t Trend to mark.
 * @param time_s Seconds since the start of the recording, at least zero.
 * @param kind One of enum trend_mark_kind.
 * @param text Optional UTF-8 text, or NULL.
 * @return Zero on success, nonzero for invalid input, too many marks or no memory.
 */
int trend_add_mark(struct trend *t, double time_s, int kind, const char *text);
/**
 * @brief Get the name of a kind of mark, translated.
 * @param kind One of enum trend_mark_kind.
 * @return Name such as "Winding", or "" for an unknown kind.
 */
const char *trend_mark_kind_name(int kind);
/**
 * @brief Get the label of a mark: its text, or the name of its kind without one.
 * @param m Mark to describe.
 * @return Borrowed label.
 */
const char *trend_mark_label(const struct trend_mark *m);
/**
 * @brief Count the marks in an inclusive time range.
 * @param t Trend to inspect.
 * @param t0 First endpoint in seconds since the start.
 * @param t1 Second endpoint in seconds since the start.
 * @return Number of marks in the range.
 */
int trend_range_mark_count(const struct trend *t, double t0, double t1);
/**
 * @brief Get the latest mark.
 * @param t Trend to inspect.
 * @return The last mark, or NULL without marks.
 */
const struct trend_mark *trend_last_mark(const struct trend *t);
/**
 * @brief Statistics of the settled readings from a time on.
 * @param t Trend to inspect.
 * @param from_s Seconds since the start; readings at or after it count.
 * @param rate Receives the rate statistics.
 * @param amp Receives the amplitude statistics (readings with an amplitude).
 * @param be Receives the beat-error statistics.
 */
void trend_stats_since(const struct trend *t, double from_s, struct trend_stats *rate,
	struct trend_stats *amp, struct trend_stats *be);

/* The readings between two marks, in one position: a change of position ends a zone
 * too, so that its averages never mix positions */
struct trend_zone {
	double t0, t1;			  // times of its first and last readings (s), settling ones included
	int position;			  // enum watch_position
	struct trend_stats rate, amp, be; // of the settled readings: none if n is 0
};
/**
 * @brief Split the readings at the marks and at the changes of position.
 * @param t Trend to inspect.
 * @param zones Receives the zones in order of time, to release with free(); NULL without any.
 * @return Number of zones; 0 without readings or if memory is short.
 */
int trend_zones(const struct trend *t, struct trend_zone **zones);
/**
 * @brief Compare the readings before and after the last mark.
 *
 * Both sides are of the position of the latest reading, so that a change of position
 * is not taken for the effect of an adjustment. Before goes back to the previous mark,
 * or to the start.
 * @param t Trend to inspect.
 * @param before Receives the readings before the mark.
 * @param after Receives the readings from the mark on.
 * @return Nonzero if there are settled readings on both sides to compare.
 */
int trend_mark_effect(
	const struct trend *t, struct trend_zone *before, struct trend_zone *after);
/**
 * @brief Add a value to a statistics accumulator.
 * @param s Accumulator.
 * @param v Value.
 */
void trend_stats_add(struct trend_stats *s, double v);
/**
 * @brief Calculate the mean of a statistics accumulator.
 * @param s Statistics to inspect.
 * @return Mean, or zero without samples.
 */
double trend_stats_mean(const struct trend_stats *s);
/**
 * @brief Calculate the mean rounded as it is shown.
 *
 * The difference of two of them agrees with the two numbers beside it, and a small
 * negative mean gives 0, not -0.
 * @param s Statistics to inspect.
 * @param digits Decimals shown.
 * @return Rounded mean, or zero without samples.
 */
double trend_stats_shown_mean(const struct trend_stats *s, int digits);
/**
 * @brief Calculate the population standard deviation of an accumulator.
 * @param s Statistics to inspect.
 * @return Standard deviation, or zero with fewer than two samples.
 */
double trend_stats_sd(const struct trend_stats *s);
/**
 * @brief Choose plot ranges for Trend readings.
 * @param t Trend to inspect.
 * @param t0 Start of displayed time range in seconds.
 * @param t1 End of displayed time range in seconds.
 * @param fixed_rate Fixed rate range, or nonpositive for automatic.
 * @param fixed_be Fixed beat-error maximum, or nonpositive for automatic.
 * @param ranges Receives the rate, amplitude and beat-error ranges.
 */
void trend_get_plot_ranges(const struct trend *t, double t0, double t1, double fixed_rate,
	double fixed_be, struct trend_plot_ranges *ranges);

#endif
