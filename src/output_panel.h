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

/* output_panel.c: the panel of a measurement (results, paper strip,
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
	GtkWidget *output_frame; // titled frames whose title depends on calibration
	GtkWidget *paperstrip_frame;
	double paperstrip_tick_seconds;
	double paperstrip_window_seconds;
	int updating_paperstrip_settings;
	void (*paperstrip_settings_changed)(void *, double, double);
	void *paperstrip_settings_data;
	double guide_rate;	   // filtered rate (s/d) for the paper strip rate guide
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
	int paused;		      // live panel: not recording (the Trend page says so)
	int trend_rate_range;	      // s/d shown either side of 0, 0 = automatic
	int trend_be_range;	      // maximum beat error in ms, 0 = automatic
	int trend_span_s;	      // time shown, 0 = everything since the start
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

void initialize_palette();
struct output_panel *init_output_panel(struct computer *comp, struct snapshot *snst, int border);
void op_set_paperstrip_settings(
	struct output_panel *op, double tick_seconds, double window_seconds);
void op_set_paperstrip_settings_callback(
	struct output_panel *op, void (*callback)(void *, double, double), void *data);
void op_set_settling_setting(
	struct output_panel *op, int seconds, void (*callback)(void *, int), void *data);
void op_update_settling_status(struct output_panel *op);
void redraw_op(struct output_panel *op);
void op_set_snapshot(struct output_panel *op, struct snapshot *snst);
void op_set_border(struct output_panel *op, int i);
void op_destroy(struct output_panel *op);
/* Show the Trend and Correlations pages only where there is a trend: the
 * live panel and runs; snapshots have none. Call after setting op->trend. */
void op_update_trend_pages(struct output_panel *op);
void op_set_algorithm_diagnostics(struct output_panel *op, int enabled);

GtkWidget *op_create_trend_span_combo(struct output_panel *op);
GtkWidget *op_create_trend_be_combo(struct output_panel *op);
void format_duration(char *s, size_t n, double seconds);

/* correlations.c: the Correlations page of the panel */
GtkWidget *correlations_create_page(struct output_panel *op);
void correlations_queue_draw(struct output_panel *op);

#endif
