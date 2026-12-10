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
struct reserve_ui;
struct compare_ui;
struct notes_panel;

enum csv_format {
	CSV_FORMAT_PORTABLE,
	CSV_FORMAT_LOCALIZED
};

struct main_window {
	GtkApplication *app;

	GtkWidget *window;
	GtkWidget *discard_dialog; // the question about unsaved changes, while open
	GtkWidget *bar_flow;	   // the bars, side by side or in rows when narrow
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
	int position_updating;	   // set while the position combo is changed programmatically
	int live_position;	   // position for the next snapshot (real-time tab)
	GSimpleAction *cal_action; // Tools > Start / Stop calibration
	GMenu *cal_section;	   // its menu entry, whose label follows the state
	GtkWidget *notebook;
	GSimpleAction *new_session_action;
	GSimpleAction *open_action;
	GSimpleAction *algorithm_action;
	GtkWidget *algorithm_dialog;
	GSimpleAction *guided_action;	      // Tools > Guided measurement…
	GSimpleAction *reserve_action;	      // Tools > Power reserve test…
	GtkWidget *positional_window;	      // Tools > Positional evaluation, NULL when closed
	GtkWidget *positional_box;	      // its contents, rebuilt when the Trend changes
	const struct trend *positional_trend; // the Trend it shows, and its readings then
	int positional_count;
	struct guided_ui *guided_ui;   // Tools > Guided measurement, NULL when closed
	struct reserve_ui *reserve_ui; // Tools > Power reserve test, NULL when closed
	struct compare_ui *compare_ui; // Tools > Compare runs, NULL when closed
	int reserve_position;	       // its last choices, for the next test
	double reserve_nominal_h;
	int guided_hold;   // the run in progress is on hold: its Trend gets no readings
	int guided_preset; // the last choices of the guided measurement (ini)
	int guided_minutes;
	GSimpleAction *save_action;
	GSimpleAction *save_as_action;
	GSimpleAction *export_action;
	GSimpleAction *report_action; // File > Export report (PDF)
	GtkWidget *session_bar;	      // notice about the watch of an opened session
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

	/* Runs (TG-34): the session is recorded in runs, from Record to Stop.
	 * Pause keeps the run open without readings, and Record goes on with it.
	 * While paused or stopped the live display still analyses the audio, but
	 * nothing is recorded and no snapshot can be taken. A stopped run becomes
	 * a tab; the current one is written as a run entry when the session is saved. */
	GtkWidget *record_button;	    // "Record" / "Pause"
	GtkWidget *stop_button;		    // "Stop": ends the run
	GtkWidget *mark_button;		    // "Mark": an event on the Trend (interface_marks.c)
	int mark_kind;			    // the kind of mark chosen last, proposed next
	GtkWidget *live_tab_label;	    // title of the real-time tab, shows the state
	int recording;			    // a run is open, also while paused
	int run_paused;			    // the open run is paused: its Trend gets no readings
	int run_number;			    // the current run, while recording
	int64_t run_start;		    // when it started, seconds since 1970 UTC
	struct snapshot *last_live;	    // last usable live state of the current run, or NULL
	gint64 last_live_us;		    // audio_clock_us() time it was copied
	char *run_notes;		    // notes of the run being recorded (UTF-8, owned), or NULL
	char *run_name;			    // name of the run being recorded (UTF-8, owned, the recording's file), or NULL
	int run_last_snap;		    // the highest snapshot number given in the run being recorded
	int run_number_used;		    // the highest run number given in the session, also of deleted runs
	GSimpleAction *delete_range_action; // Edit > Delete selected range
	GSimpleAction *mark_action;	    // Edit > Mark an event…
	GSimpleAction *combine_action;	    // Edit > Combine runs…
	GSimpleAction *delete_action;	    // Edit > Delete run or snapshot… (TG-35)
	GSimpleAction *lift_angle_action;   // Edit > Correct watch or lift angle…
	GtkWidget *delete_button;	    // the same, next to the name field of a run or snapshot tab
	GSimpleAction *recent_action;	    // File > Open recent (TG-36), with the path
	GMenu *recent_model;		    // its submenu, one entry per recent session
	GMenu *recent_parent;		    // the part of File that has Open recent, at RECENT_POSITION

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
	GSimpleAction *open_recording_action; // File > Import recording…
	GtkWidget *file_player;		      // the recording player window, shown while a recording is the input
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
	guint autosave_timeout;
	int recovery_pending; // a session of a run that did not end normally waits for an answer
	guint inhibit_cookie; // the desktop keeps the computer awake (interface_power.c)
	int keeping_awake;
	int settings_restoring; // a setting put back after a question: not a change
};

extern int preset_bph[];

/**
 * @brief Request an algorithm restart with the selected mode.
 * @param w Main window.
 * @param light Nonzero for the light algorithm.
 */
void request_algorithm_restart(struct main_window *w, int light);
/**
 * @brief Update diagnostics and control availability when the algorithm dialog changes.
 * @param w Main window.
 */
void algorithm_dialog_state_changed(struct main_window *w);
/**
 * @brief Request a restart with new audio input settings.
 * @param w Main window.
 * @param api Host API identifier.
 * @param device Input device identifier.
 * @param rate Sample rate in Hz.
 */
void request_audio_restart(struct main_window *w, int api, int device, int rate);
/**
 * @brief Request a recording as the next audio input.
 * @param w Main window.
 * @param path Recording path.
 * @param channel Input channel, or AUDIO_FILE_MIX.
 * @param cal Calibration in tenths of a second per day.
 * @return Zero if the request was accepted, nonzero if it was rejected.
 */
int request_audio_file(struct main_window *w, const char *path, int channel, int cal);
/**
 * @brief Open the recording import chooser.
 * @param w Main window.
 */
void open_recording_dialog(struct main_window *w);
/* The Trend of the selected tab (NULL for a snapshot), its kind (0 real time, 1 run,
 * 2 snapshot) and name (NULL if none) */
/**
 * @brief Get the selected tab's Trend and identify the tab.
 * @param w Main window.
 * @param kind Optional output: 0 for live, 1 for a run or 2 for a snapshot.
 * @param name Optional output for the tab name, or NULL if none.
 * @return Selected Trend, or NULL for a snapshot.
 */
struct trend *interface_selected_trend(struct main_window *w, int *kind, const char **name);

/* What the guided measurement asks of the main window */
/* Record into the run in progress if it is empty, otherwise into a new one;
 * note becomes the first line of its notes and name its name. Returns the run number. */
/**
 * @brief Prepare an empty run for a guided measurement or a power reserve test.
 * @param w Main window.
 * @param note First line to add to the run notes.
 * @param name Name of the run (UTF-8, copied), or NULL to keep its own.
 * @return Run number.
 */
int interface_guided_prepare_run(struct main_window *w, const char *note, const char *name);
/**
 * @brief Set the position for the live measurement.
 * @param w Main window.
 * @param position Watch position.
 */
void interface_set_live_position(struct main_window *w, int position);
/**
 * @brief Close the run currently being recorded.
 * @param w Main window.
 */
void interface_close_run(struct main_window *w);
/**
 * @brief Pause the run, or go on with it if paused, as Record/Pause does.
 * @param w Main window.
 */
void interface_toggle_pause(struct main_window *w);
/**
 * @brief Select the real-time tab.
 * @param w Main window.
 */
void interface_select_live_tab(struct main_window *w);
/**
 * @brief Update control availability for the current state.
 * @param w Main window.
 */
void interface_update_sensitivity(struct main_window *w);

/* The session changed (marks it modified, unless it is being replaced) */
/**
 * @brief Mark the session modified unless it is being replaced.
 * @param w Main window.
 */
void session_mark_changed(struct main_window *w);

/* The run being recorded as a run entry (a copy with its notes),
 * NULL if not recording or there is nothing to keep */
/**
 * @brief Copy the current run as a session entry.
 * @param w Main window.
 * @return Owned snapshot, or NULL if there is no run to keep; use snapshot_destroy().
 */
struct snapshot *session_current_run(struct main_window *w);
/* The program icon (ICON_NAME) at size x size, NULL if it cannot
 * be found. Free with g_object_unref(). */
/**
 * @brief Load the program icon at a requested size.
 * @param size Icon width and height in pixels.
 * @return Icon, or NULL if unavailable; release with g_object_unref().
 */
GdkPixbuf *program_icon(int size);

/**
 * @brief What to do with the path chosen in a save dialog.
 * @param w Main window.
 * @param path UTF-8 path, with the extension; NULL if cancelled. Owned by
 * the caller of the callback: copy it to keep it.
 * @param choice The choice of the extra widget of the dialog (an index), or -1.
 * @param data Data given with the callback.
 */
typedef void (*save_path_done)(struct main_window *w, const char *path, int choice, void *data);

/**
 * @brief Choose a save path, asking before replacing a file, without
 * waiting: @p done is called exactly once with the answer (and frees
 * @p data if it has to).
 * @param w Main window owning the chooser.
 * @param title Dialog title.
 * @param suggestion Suggested filename.
 * @param extension Extension to append when needed.
 * @param done Called with the path, or NULL.
 * @param data Passed to @p done.
 */
void choose_path_for_save(struct main_window *w, const char *title, const char *suggestion,
	const char *extension, save_path_done done, void *data);

/**
 * @brief Remove all children of a widget, to rebuild its contents.
 * @param container The widget.
 */
void container_clear(GtkWidget *container);

#endif
