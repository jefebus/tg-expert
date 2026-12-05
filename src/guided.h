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
 * no readings) until the user starts the next one. */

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
	GUIDED_DONE,	  // all the positions measured, on hold
	GUIDED_CANCELLED  // stopped: see guided.cancel
};
enum guided_cancel {
	GUIDED_CANCEL_NONE,
	GUIDED_CANCEL_USER,  // stopped by the user
	GUIDED_CANCEL_RESET, // the Trend started over (a setting changed, Reset)
	GUIDED_CANCEL_RUN    // the run ended (another session, Pause)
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
int guided_preset_positions(int preset, const int **positions);
const char *guided_preset_name(int preset);
/* The run being recorded can take the measurement: no readings, snapshots or notes */
int guided_run_is_empty(int trend_count, int snapshots, const char *notes);
void guided_init(struct guided *g, int preset, int minutes, int settling_s);
int guided_steps(const struct guided *g);
int guided_position(const struct guided *g); // of the current step, POS_NONE if none
int guided_active(const struct guided *g);   // from the first placement to the result
int guided_hold(const struct guided *g);     // the Trend must get no readings
void guided_begin(struct guided *g, int run_number, const struct trend *t);
void guided_start_position(struct guided *g, const struct trend *t, gint64 now_us);
double guided_measured_s(const struct guided *g, const struct trend *t);
double guided_target_s(const struct guided *g);
int guided_waiting_signal(const struct guided *g, gint64 now_us);
/* After readings or as time passes: 1 if the state changed */
int guided_update(
	struct guided *g, const struct trend *t, gint64 now_us, int recording, int run_number);
void guided_stop(struct guided *g, enum guided_cancel reason);
/* The first line of the notes of the run; g_free() it */
gchar *guided_note(const struct guided *g);

#endif
