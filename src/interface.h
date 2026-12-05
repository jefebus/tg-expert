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

/* interface.c: the main window and the state of the session */

#ifndef TG_EXPERT_INTERFACE_H_INCLUDED
#define TG_EXPERT_INTERFACE_H_INCLUDED

#include <stddef.h>
#include <stdint.h>
#include <gtk/gtk.h>

#include "computer.h"
#include "output_panel.h"
#include "serializer.h"
#include "trend.h"

struct audio_settings;
struct conf_data;
struct guided_ui;
struct notes_panel;

enum csv_format {
	CSV_FORMAT_PORTABLE,
	CSV_FORMAT_LOCALIZED
};

struct main_window {
	GtkApplication *app;

	GtkWidget *window;
	GtkWidget *bar_flow; // the bars, side by side or in rows when narrow
	GtkWidget *watch_combo_box;
	GtkWidget *watch_save_button;
	GtkWidget *watch_delete_button;
	int watch_updating; // set while the UI is being changed programmatically
	GtkWidget *bph_combo_box;
	GtkWidget *audio_button; // shows the input in use, opens the audio settings
	GtkWidget *audio_button_label;
	GtkWidget *listen_button;
	int listen_active;
	int listen_updating;
	int listen_warning_shown;
	struct audio_settings *audio_settings; // the audio settings dialog, NULL when closed
	GtkWidget *la_spin_button;
	GtkWidget *cal_spin_button;
	GtkWidget *snapshot_button;
	GtkWidget *snapshot_name;
	GtkWidget *snapshot_name_entry;
	GtkWidget *snapshot_position_combo;
	int position_updating; // set while the position combo is changed programmatically
	int live_position;     // position for the next snapshot (real-time tab)
	GtkWidget *cal_button; // "Start calibration" / "Stop calibration" menu item
	GtkWidget *notebook;
	GtkWidget *new_session_item;
	GtkWidget *open_item;
	GtkWidget *algorithm_item;
	GtkWidget *algorithm_dialog;
	GtkWidget *guided_item;		      // Tools > Guided measurement…
	GtkWidget *positional_window;	      // Tools > Positional evaluation, NULL when closed
	GtkWidget *positional_box;	      // its contents, rebuilt when the Trend changes
	const struct trend *positional_trend; // the Trend it shows, and its readings then
	int positional_count;
	struct guided_ui *guided_ui; // Tools > Guided measurement, NULL when closed
	int guided_hold;	     // the run in progress is on hold: its Trend gets no readings
	int guided_preset;	     // the last choices of the guided measurement (ini)
	int guided_minutes;
	GtkWidget *save_item;
	GtkWidget *save_as_item;
	GtkWidget *export_item;
	GtkWidget *report_item; // File > Export report (PDF)
	GtkWidget *session_bar; // notice about the watch of an opened session
	GtkWidget *session_bar_label;
	GtkWidget *session_bar_use; // "Use <watch> to continue measuring"
	struct output_panel *active_panel;

	/* The session: one document with the project metadata, the run and
	 * snapshot tabs and, when saved, the run in progress (TG-34).
	 * Loaded measurements and closed runs are kept as they are (tab data
	 * "from-file"). */
	struct project_metadata project;
	gchar *session_path;   // UTF-8, NULL until saved or opened
	int session_dirty;     // changed since the last save, open or new session
	int session_updating;  // tabs are being replaced: no change tracking
	int saved_trend_count; // live trend when last saved, to see new readings
	gint64 saved_trend_start_us;
	int title_dirty_shown;	   // -1 = title not set yet
	struct notes_panel *notes; // project and notes panel (TG-29), below the tabs

	/* Runs (TG-34): the session is recorded in runs, from Record to Pause.
	 * While paused the live display still analyses the audio, but nothing
	 * is recorded and no snapshot can be taken. A closed run becomes a tab;
	 * the current one is written as a run entry when the session is saved. */
	GtkWidget *record_button;  // "Record" / "Pause"
	GtkWidget *live_tab_label; // title of the real-time tab, shows the state
	int recording;
	int run_number;		    // the current run, while recording
	int64_t run_start;	    // when it started, seconds since 1970 UTC
	struct snapshot *last_live; // last usable live state of the current run, or NULL
	gint64 last_live_us;	    // audio_clock_us() time it was copied
	char *run_notes;	    // notes of the run being recorded (UTF-8, owned), or NULL
	char *run_name;		    // name of the run being recorded (UTF-8, owned, the recording's file), or NULL
	int run_last_snap;	    // the highest snapshot number given in the run being recorded
	int run_number_used;	    // the highest run number given in the session, also of deleted runs
	GtkWidget *delete_item;	    // File > Delete run or snapshot… (TG-35)
	GtkWidget *lift_angle_item; // File > Correct lift angle…
	GtkWidget *delete_button;   // the same, next to the name field of a run or snapshot tab
	GtkWidget *recent_item;	    // File > Open recent (TG-36)
	GtkWidget *recent_menu;	    // its submenu, one entry per recent session

	struct computer *computer;
	struct snapshot *active_snapshot;
	int computer_timeout;

	int is_light;
	int zombie;
	int controls_active;
	int calibrate;
	int calibration_stop_pending;
	int bph;
	int audio_device;
	int audio_api; // PaHostApiTypeId, or AUDIO_API_DEFAULT
	gchar *audio_output_device_name;
	double listen_volume;
	double la; // deg
	int cal;   // 0.1 s/d
	double paperstrip_tick_seconds;
	double paperstrip_window_seconds;
	int settling_seconds;
	int csv_format;
	int nominal_sr;
	int restart_audio;
	int restart_algorithm;
	int pending_audio_device;
	int pending_audio_rate;
	int pending_audio_api;
	gchar *audio_device_name;	// input device to reopen at startup (saved by name)
	int audio_ok;			// an input stream is open, or a recording is the input
	const char *audio_message;	// result of the last audio change, or NULL
	gchar *pending_audio_file;	// recording to use as the input on the next audio restart
	int pending_audio_file_channel; // its channel, or AUDIO_FILE_MIX
	int pending_audio_file_cal;	// its calibration, 0.1 s/d
	int device_cal;			// the input device's cal, kept while a recording is the input

	/* Recording controls (TG-07), shown only while a recording is the input */
	GtkWidget *open_recording_item; // File > Import recording…
	GtkWidget *file_player;		// the recording player window, shown while a recording is the input
	GtkWidget *file_name_label;
	GtkWidget *file_play_button;
	GtkWidget *file_restart_button;
	GtkWidget *file_progress;
	GtkWidget *file_speed_button;
	GtkWidget *file_close_button;
	int file_updating;    // the speed button is set programmatically
	int file_end_pending; // the end was reached: one more analysis, then the run closes
	int file_end_handled;

	GKeyFile *config_file;
	gchar *config_file_name;
	struct conf_data *conf_data;

	guint kick_timeout;
	guint save_timeout;
};

extern int preset_bph[];

void error(char *format, ...);
void request_algorithm_restart(struct main_window *w, int light);
void algorithm_dialog_state_changed(struct main_window *w);
void request_audio_restart(struct main_window *w, int api, int device, int rate);
int request_audio_file(struct main_window *w, const char *path, int channel, int cal);
void open_recording_dialog(struct main_window *w);
/* The Trend of the selected tab (NULL for a snapshot), its kind (0 real time, 1 run,
 * 2 snapshot) and name (NULL if none) */
struct trend *interface_selected_trend(struct main_window *w, int *kind, const char **name);

/* What the guided measurement asks of the main window */
/* Record into the run in progress if it is empty, otherwise into a new one;
 * note becomes the first line of its notes. Returns the run number. */
int interface_guided_prepare_run(struct main_window *w, const char *note);
void interface_set_live_position(struct main_window *w, int position);
void interface_close_run(struct main_window *w);
void interface_select_live_tab(struct main_window *w);
void interface_update_sensitivity(struct main_window *w);

/* The session changed (marks it modified, unless it is being replaced) */
void session_mark_changed(struct main_window *w);

/* The run being recorded as a run entry (a copy with its notes),
 * NULL if not recording or there is nothing to keep */
struct snapshot *session_current_run(struct main_window *w);
/* The title of a run or snapshot as its tab shows it ("Run 2",
 * "2.3 name (DU)"; a run has no position in it); name is the one given by the
 * user, or NULL. g_free(). */
gchar *measurement_title(const struct snapshot *s, const char *name);

/* The program icon (ICON_NAME) at size x size, NULL if it cannot
 * be found. Free with g_object_unref(). */
GdkPixbuf *program_icon(int size);

/* A save dialog returning the chosen path (UTF-8, with the
 * extension), after asking before replacing a file; NULL if cancelled */
char *choose_path_for_save(
	struct main_window *w, const char *title, const char *suggestion, const char *extension);

/* Destroys every child of container (to rebuild its contents) */
void container_clear(GtkContainer *container);

#endif
