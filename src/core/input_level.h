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

/* input_level.c: the input level meter of the audio settings, and the automatic
 * adjustment of the level of the input.
 *
 * The meter shows peaks, not an average: a tick is a short knock between
 * silences, so its average is far below the peak that clips. The peak falls
 * back slowly; the highest one of the last moments is held a little longer, as
 * on a studio meter; clipping lights an indicator for some seconds.
 *
 * The adjustment moves the level of the input in the operating system, a step
 * every window of a few seconds, until the peaks of the ticks are around
 * LEVEL_TARGET_DB. The level of the system is not in dB: Windows, macOS and
 * PulseAudio each have their own curve, and a microphone boost may sit on top. So
 * the steps assume nothing of it. They close in on the target between the
 * highest level found too weak and the lowest found too loud: halfway while one
 * of the two is missing or clipped, and where the line between the two measured
 * peaks meets the target once both are known. */

#ifndef TG_EXPERT_INPUT_LEVEL_H_INCLUDED
#define TG_EXPERT_INPUT_LEVEL_H_INCLUDED

#define LEVEL_FLOOR_DB -60.0	 // the bottom of the meter
#define LEVEL_FALL_DB_S 20.0	 // how fast the peak falls back, dB a second
#define LEVEL_HOLD_S 1.5	 // how long the highest peak stays before it falls
#define LEVEL_HOLD_FALL_DB_S 5.0 // and how fast it falls then: slower, as the needle of a meter
#define LEVEL_CLIP_S 3.0	 // how long the clipping indicator stays lit

#define LEVEL_TARGET_DB -6.0	  // the adjustment aims at peaks around here
#define LEVEL_LOW_DB -12.0	  // and stops once they are between this
#define LEVEL_HIGH_DB -3.0	  // and this, without clipping
#define LEVEL_SILENT_DB -50.0	  // below this, at the highest level, there is no signal
#define LEVEL_ADJUST_WINDOW_S 2.0 // the peaks of a window, a step each: several ticks
#define LEVEL_ADJUST_SETTLE_S 0.5 // after a step, what was already on its way is not measured
#define LEVEL_ADJUST_MAX_STEPS 12

/* The meter, updated every few tenths of a second */
struct level_meter {
	double peak_db;	   // the bar: the peak, falling back
	double hold_db;	   // the highest of the last moments: held a while, then falling slowly
	double hold_until; // until when (seconds, the clock of the caller)
	double max_db;	   // the highest since the meter was reset
	double clip_until; // the clipping indicator is lit until then
	unsigned clips;	   // the clipped samples since the meter was reset
};

/**
 * @brief Everything back to the floor: no peak, no clipping.
 * @param m The meter.
 */
void level_meter_reset(struct level_meter *m);

/**
 * @brief The peak and the clipped samples that came since the last update.
 * @param m The meter.
 * @param peak The largest absolute sample, 1.0 being full scale.
 * @param clips The samples that clipped.
 * @param now The time, in seconds, of the clock of the caller.
 * @param dt The time since the last update, in seconds.
 */
void level_meter_update(struct level_meter *m, float peak, unsigned clips, double now, double dt);

/**
 * @brief Whether the clipping indicator is lit.
 * @param m The meter.
 * @param now The time, in seconds.
 * @return Nonzero while it is.
 */
int level_meter_clipping(const struct level_meter *m, double now);

/**
 * @brief A level in dBFS from a sample, the floor for silence.
 * @param x The absolute sample, 1.0 being full scale.
 * @return The level, LEVEL_FLOOR_DB at the least.
 */
double level_db(double x);

enum level_adjust_state {
	LEVEL_ADJUST_RUNNING,  // a step was taken: measure again
	LEVEL_ADJUST_DONE,     // the peaks are in the range
	LEVEL_ADJUST_TOO_LOW,  // at the highest level the peaks are still weak
	LEVEL_ADJUST_SILENT,   // at the highest level there are no ticks to hear
	LEVEL_ADJUST_TOO_HIGH, // at the lowest level they still clip
	LEVEL_ADJUST_GAVE_UP   // no settled level after LEVEL_ADJUST_MAX_STEPS
};

struct level_adjust {
	int steps;
	double floor;		 // the lowest level the adjustment uses
	double weak, loud;	 // the highest level found too weak, the lowest too loud; -1: none
	double weak_db, loud_db; // their peaks; NAN for a clipped one, which says nothing
};

/**
 * @brief Start an adjustment.
 * @param a The adjustment.
 */
void level_adjust_start(struct level_adjust *a);

/**
 * @brief One step, from the peaks of a window.
 * @param a The adjustment.
 * @param peak_db The highest peak of the window, in dBFS.
 * @param clips The clipped samples in the window.
 * @param volume The level of the input, 0 to 1, at which the window was measured;
 *        receives the next one. When it ends without reaching the range, the level
 *        left is the highest found that did not clip, if there is one.
 * @return An enum level_adjust_state: RUNNING to measure another window.
 */
int level_adjust_step(struct level_adjust *a, double peak_db, unsigned clips, double *volume);

#endif
