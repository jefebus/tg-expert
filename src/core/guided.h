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

/* guided.c: the guided positional measurement (TG-11), without GTK. A preset
 * sequence of positions measured one after the other in one run: the user
 * places the watch and starts each position; its settling, then its time of
 * measurement follow; between positions the run is on hold (its Trend gets
 * no readings) until the user starts the next one. A pause of the run stops
 * the time of the position, which settles again when the run goes on. */

#ifndef TG_EXPERT_GUIDED_H_INCLUDED
#define TG_EXPERT_GUIDED_H_INCLUDED

#include <glib.h>

#include "trend.h"

#define GUIDED_MIN_MINUTES 2 // so that each position counts (POSITIONAL_MIN_S)
#define GUIDED_MAX_MINUTES 60
#define GUIDED_DEFAULT_MINUTES 5
#define GUIDED_SUGGESTED_SETTLING_S 30 // suggested when settling is off
#define GUIDED_NO_SIGNAL_S 6	       // no reading for this long: the measurement waits for the signal
enum guided_preset {
	GUIDED_PRESET_2, // DU, CD
	GUIDED_PRESET_3, // DU, CD, CL (workshop)
	GUIDED_PRESET_5, // DU, DD, CU, CD, CL (COSC, ISO 3159)
	GUIDED_PRESET_6, // DU, DD, CU, CD, CL, CR
	GUIDED_PRESETS
};
enum guided_state {
	GUIDED_CONFIG,	  // choosing the sequence and the times
	GUIDED_PLACE,	  // on hold: the user places the watch and starts the position
	GUIDED_SETTLING,  // the position's settling time runs
	GUIDED_MEASURING, // readings of the position are counted
	GUIDED_PAUSED,	  // the run is paused: the time of the position does not advance
	GUIDED_DONE,	  // all the positions measured, on hold
	GUIDED_CANCELLED  // stopped: see guided.cancel
};
enum guided_cancel {
	GUIDED_CANCEL_NONE,
	GUIDED_CANCEL_USER,  // stopped by the user
	GUIDED_CANCEL_RESET, // the Trend started over (a setting changed, Reset)
	GUIDED_CANCEL_RUN    // the run ended (another session, Stop)
};
struct guided {
	enum guided_state state;
	enum guided_cancel cancel;
	int preset, minutes, settling_s;
	int step;	// the position being measured, index in the sequence
	int run_number; // the run measured
	int seen_count; // readings of the Trend last seen, and when it started
	gint64 seen_start_us;
	gint64 last_reading_us; // audio_clock_us() when a reading of the position last came
};
/**
 * @brief Get the position sequence for a guided preset.
 * @param preset Preset identifier.
 * @param positions Optional output for the borrowed position sequence.
 * @return Number of positions, or zero for an invalid preset.
 */
int guided_preset_positions(int preset, const int **positions);
/**
 * @brief Get the name of a guided preset.
 * @param preset Preset identifier.
 * @return Preset name.
 */
const char *guided_preset_name(int preset);
/* The run being recorded can take the measurement: no readings, snapshots or notes */
/**
 * @brief Check whether the current run can host a guided measurement.
 * @param trend_count Number of Trend readings.
 * @param snapshots Number of snapshots.
 * @param notes Run notes, possibly NULL.
 * @return Nonzero if the run is empty.
 */
int guided_run_is_empty(int trend_count, int snapshots, const char *notes);
/**
 * @brief Set up a guided measurement in its configuration state.
 * @param g Guided measurement to initialize.
 * @param preset Position sequence.
 * @param minutes Measurement duration per position.
 * @param settling_s Settling time in seconds.
 */
void guided_init(struct guided *g, int preset, int minutes, int settling_s);
/**
 * @brief Count positions in the selected sequence.
 * @param g Guided measurement.
 * @return Number of steps.
 */
int guided_steps(const struct guided *g);
/**
 * @brief Find the position of the current step.
 * @param g Guided measurement.
 * @return Position, or POS_NONE if there is no current step.
 */
int guided_position(const struct guided *g); // of the current step, POS_NONE if none
/**
 * @brief Check whether a guided measurement is in progress.
 * @param g Guided measurement.
 * @return Nonzero from the first placement through the result.
 */
int guided_active(const struct guided *g); // from the first placement to the result
/**
 * @brief Check whether Trend recording must be held.
 * @param g Guided measurement.
 * @return Nonzero when readings must not be added.
 */
int guided_hold(const struct guided *g); // the Trend must get no readings
/**
 * @brief Begin the sequence in the placement state.
 * @param g Guided measurement.
 * @param run_number Number of the run being measured.
 * @param t Trend associated with the run.
 */
void guided_begin(struct guided *g, int run_number, const struct trend *t);
/**
 * @brief Start settling or measuring the current position.
 * @param g Guided measurement.
 * @param t Trend associated with the run.
 * @param now_us Current audio-clock time in microseconds.
 */
void guided_start_position(struct guided *g, const struct trend *t, gint64 now_us);
/**
 * @brief Pause the current position while it settles or is measured.
 * @param g Guided measurement.
 * @return Nonzero if the state changed.
 */
int guided_pause(struct guided *g);
/**
 * @brief Go on with the paused position: it settles again, then is measured.
 * @param g Guided measurement.
 * @param t Trend associated with the run.
 * @param now_us Current audio-clock time in microseconds.
 * @return Nonzero if the state changed.
 */
int guided_resume(struct guided *g, const struct trend *t, gint64 now_us);
/**
 * @brief Get the measured time for the current position.
 * @param g Guided measurement.
 * @param t Trend containing its readings.
 * @return Measured time in seconds.
 */
double guided_measured_s(const struct guided *g, const struct trend *t);
/**
 * @brief Get the target duration for a position.
 * @param g Guided measurement.
 * @return Target time in seconds.
 */
double guided_target_s(const struct guided *g);
/**
 * @brief Check whether the current measurement is waiting for signal.
 * @param g Guided measurement.
 * @param now_us Current audio-clock time in microseconds.
 * @return Nonzero if signal has been absent long enough.
 */
int guided_waiting_signal(const struct guided *g, gint64 now_us);
/* After readings or as time passes: 1 if the state changed */
/**
 * @brief Advance the guided sequence after readings or elapsed time.
 *
 * Tracks settling and measurement progress, moves between positions, and
 * cancels if the recording or its Trend no longer belongs to the run.
 * @param g Guided measurement.
 * @param t Current Trend.
 * @param now_us Current audio-clock time in microseconds.
 * @param recording Whether the run is recording.
 * @param run_number Current run number.
 * @return Nonzero if the state changed.
 */
int guided_update(
	struct guided *g, const struct trend *t, gint64 now_us, int recording, int run_number);
/**
 * @brief Stop a guided measurement.
 * @param g Guided measurement.
 * @param reason Reason for cancellation.
 */
void guided_stop(struct guided *g, enum guided_cancel reason);
/* The first line of the notes of the run; g_free() it */
/**
 * @brief Create the guided-measurement line for the run notes.
 * @param g Guided measurement.
 * @return Newly allocated note; free with g_free().
 */
gchar *guided_note(const struct guided *g);
/**
 * @brief Name the run of a guided measurement, as "Measurement 5 pos".
 * @param g Guided measurement.
 * @return Newly allocated, translated name; free with g_free().
 */
gchar *guided_run_name(const struct guided *g);

#endif
