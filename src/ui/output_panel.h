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

/* output_panel.c: the panel of a measurement (results, paperstrip,
 * waveforms, Trend and Correlations pages) */

#ifndef TG_EXPERT_OUTPUT_PANEL_H_INCLUDED
#define TG_EXPERT_OUTPUT_PANEL_H_INCLUDED

#include <stddef.h>
#include <gtk/gtk.h>

#include "algo.h"
#include "computer.h"
#include "trend.h"

struct output_panel {
	GtkWidget *panel;

	GtkWidget *output_drawing_area;
	GtkWidget *tic_drawing_area;
	GtkWidget *toc_drawing_area;
	GtkWidget *period_drawing_area;
	GtkWidget *paperstrip_drawing_area;
	GtkWidget *clear_button;
	GtkWidget *paperstrip_tick_spin;
	GtkWidget *paperstrip_window_spin;
	GtkWidget *right_stack; // "panels" (tic/toc/period) or "calibration" (instructions)
	GtkWidget *calibration_estimate_label;
	GtkWidget *calibration_stop_button;
	GtkWidget *output_frame; // titled frames whose title depends on calibration
	GtkWidget *paperstrip_frame;
	double paperstrip_tick_seconds;
	double paperstrip_window_seconds;
	int updating_paperstrip_settings;
	void (*paperstrip_settings_changed)(void *, double, double);
	void *paperstrip_settings_data;
	double guide_rate;	   // filtered rate (s/d) for the paperstrip rate guide
	gint64 guide_time;	   // monotonic time of the last filter update, 0 = restart
	int trace_centered;	   // the live trace was centred since it appeared
	GtkWidget *right_switcher; // chooses "panels" (waveforms) or "trend" in right_stack
	GtkWidget *trend_drawing_area;
	GtkWidget *trend_span_combo;
	GtkWidget *correlation_span_combo;
	GtkWidget *trend_be_combo;
	GtkWidget *correlation_be_combo;
	GtkWidget *correlation_areas[3];
	int correlation_position; // -1 = all positions
	GtkWidget *settling_spin;
	GtkWidget *settling_status;
	GtkWidget *detection_status_label;
	enum detection_status shown_detection_status;
	gint64 detection_status_until;
	void (*settling_setting_changed)(void *, int);
	void *settling_setting_data;
	struct trend *trend;	      // owned; NULL for snapshots (only runs have one)
	GtkWidget *trend_page;	      // the Trend and Correlations pages of right_stack,
	GtkWidget *correlations_page; // hidden on tabs without a trend
	int paused;		      // live panel: OP_PAUSED or OP_STOPPED (the Trend page says so)
	int trend_rate_range;	      // s/d shown either side of 0, 0 = automatic
	int trend_be_range;	      // maximum beat error in ms, 0 = automatic
	int trend_span_s;	      // time shown, 0 = everything since the start
	/* A range of the Trend chosen by dragging over its graphs, to delete its readings
	 * (TG-45). The times are those of the readings (s since the start), so the range
	 * stays on the same readings when the time shown changes or readings come. */
	int trend_dragging;		     // the button is down
	int trend_selection;		     // a range is chosen (the pointer moved)
	double trend_sel_from, trend_sel_to; // where the drag started and where it is
	double trend_press_x;
	double trend_drag_x0;		  // where the gesture began, in pixels of the area
	gint64 trend_sel_origin;	  // op->trend->start_us of the range: another Trend clears it
	int trend_editing;		  // deleting is allowed (op_set_trend_editing)
	GtkWidget *trend_selection_label; // the range and its readings, or how to choose one
	GtkWidget *trend_delete_button;
	void (*trend_changed)(void *, struct output_panel *); // readings were deleted
	void *trend_changed_data;
	void (*trend_reset_request)(void *, struct output_panel *); // Reset was clicked
	void *trend_reset_data;
	GtkWidget *trend_mark_button;				   // "Mark an event…", on the live Trend page only
	void (*trend_mark_request)(void *, struct output_panel *); // it was clicked
	void *trend_mark_data;
	float audio_meter_level;
	gint64 audio_meter_time;
	int audio_meter_active;
	int audio_meter_transition_count;
	int audio_status;
	GtkWidget *debug_drawing_area;
	GtkWidget *debug_signal_area;
	GtkWidget *debug_fold_area[2];
	GtkWidget *debug_layers[TRACE_STAGE_COUNT + 5];
	GtkWidget *debug_span;
	GtkWidget *debug_position;
	int algorithm_diagnostics;
	char *previous_right_page;
	struct computer *computer;
	struct snapshot *snst;
};

/**
 * @brief Initialize the colours used by the output panel.
 */
void initialize_palette();
/**
 * @brief Create a measurement output panel.
 * @param comp Analysis computer associated with the panel.
 * @param snst Snapshot to display; released by op_destroy().
 * @param border Border width.
 * @return New output panel.
 */
struct output_panel *init_output_panel(struct computer *comp, struct snapshot *snst, int border);
/**
 * @brief Update the paperstrip time scale.
 * @param op Output panel.
 * @param tick_seconds Time between vertical marks.
 * @param window_seconds Displayed time span.
 */
void op_set_paperstrip_settings(
	struct output_panel *op, double tick_seconds, double window_seconds);
/**
 * @brief Register a callback for paperstrip setting changes.
 * @param op Output panel.
 * @param callback Callback receiving data, tick interval and window span.
 * @param data User data passed to the callback.
 */
void op_set_paperstrip_settings_callback(
	struct output_panel *op, void (*callback)(void *, double, double), void *data);
/**
 * @brief Set the settling control and its change callback.
 * @param op Output panel.
 * @param seconds Settling duration in seconds.
 * @param callback Callback receiving data and the new duration.
 * @param data User data passed to the callback.
 */
void op_set_settling_setting(
	struct output_panel *op, int seconds, void (*callback)(void *, int), void *data);
/**
 * @brief Refresh the settling status displayed by the panel.
 * @param op Output panel.
 */
void op_update_settling_status(struct output_panel *op);
/**
 * @brief Queue the output panel's displays for redraw.
 * @param op Output panel.
 */
void redraw_op(struct output_panel *op);
/**
 * @brief Change the snapshot displayed by the panel.
 * @param op Output panel.
 * @param snst Snapshot to display.
 */
void op_set_snapshot(struct output_panel *op, struct snapshot *snst);
/**
 * @brief Change the panel border.
 * @param op Output panel.
 * @param i Border width.
 */
void op_set_border(struct output_panel *op, int i);
/**
 * @brief Release an output panel.
 * @param op Panel to release.
 */
void op_destroy(struct output_panel *op);
/* Show the Trend and Correlations pages only where there is a trend: the
 * live panel and runs; snapshots have none. Call after setting op->trend. */
/**
 * @brief Update Trend and Correlations page visibility.
 * @param op Output panel; its Trend must already be set.
 */
void op_update_trend_pages(struct output_panel *op);
/**
 * @brief Show or hide algorithm diagnostic displays.
 * @param op Output panel.
 * @param enabled Nonzero to show diagnostics.
 */
void op_set_algorithm_diagnostics(struct output_panel *op, int enabled);
/* Called after readings of op->trend were deleted (TG-45), to mark the session changed */
/**
 * @brief Register a callback for Trend edits.
 * @param op Output panel.
 * @param callback Callback receiving data and the edited panel.
 * @param data User data passed to the callback.
 */
/** @brief What the Reset button of the Trend does: @p request decides, and
 * calls op_reset_trend() if the Trend starts over. Without one, it starts
 * over at once.
 * @param op Output panel.
 * @param request Called when Reset is clicked.
 * @param data Passed to @p request.
 */
void op_set_trend_reset_callback(
	struct output_panel *op, void (*request)(void *, struct output_panel *), void *data);
/** @brief What the "Mark an event…" button of the live Trend page does.
 * @param op Output panel.
 * @param request Called when the button is clicked.
 * @param data Passed to @p request.
 */
void op_set_trend_mark_callback(
	struct output_panel *op, void (*request)(void *, struct output_panel *), void *data);
/** @brief Start the Trend of the panel over (its Reset button).
 * @param op Output panel.
 */
void op_reset_trend(struct output_panel *op);
void op_set_trend_changed_callback(
	struct output_panel *op, void (*callback)(void *, struct output_panel *), void *data);
/* Whether a range of the Trend can be deleted (not while calibrating or during a guided
 * measurement); the selection stays */
/**
 * @brief Enable or disable deletion of a selected Trend range.
 * @param op Output panel.
 * @param enabled Nonzero to permit editing.
 */
void op_set_trend_editing(struct output_panel *op, int enabled);
/* Forget the range chosen on the Trend */
/**
 * @brief Clear the selected Trend range.
 * @param op Output panel.
 */
void op_clear_trend_selection(struct output_panel *op);

/**
 * @brief Create a Trend time-span selector.
 * @param op Output panel.
 * @return New combo box widget.
 */
GtkWidget *op_create_trend_span_combo(struct output_panel *op);
/**
 * @brief Create a Trend beat-error range selector.
 * @param op Output panel.
 * @return New combo box widget.
 */
GtkWidget *op_create_trend_be_combo(struct output_panel *op);
/* correlations.c: the Correlations page of the panel */
/**
 * @brief Create the panel's Correlations page.
 * @param op Output panel.
 * @return New page widget.
 */
GtkWidget *correlations_create_page(struct output_panel *op);
/**
 * @brief Queue the Correlations graphs for redraw.
 * @param op Output panel.
 */
void correlations_queue_draw(struct output_panel *op);

#endif
