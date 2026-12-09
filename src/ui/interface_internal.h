/*
    tg
    Copyright (C) 2015 Marcello Mamino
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

/* What the files of the window (interface*.c) share. Internal: it is not part of tg.h. */

#ifndef TG_EXPERT_INTERFACE_INTERNAL_H_INCLUDED
#define TG_EXPERT_INTERFACE_INTERNAL_H_INCLUDED

#include "tg.h"
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <libgen.h>
#include <ctype.h>

/* TRANSLATORS: entry of the saved watches list meaning that no watch is selected */
#define WATCH_NONE_LABEL N_("(none)")

/* interface.c */
/** @brief Create the application, with the callbacks that build the window, open files
 * and free everything on shutdown, and register the window's error dialog.
 * @return New application, to be run with g_application_run(); release with g_object_unref().
 */
GtkApplication *interface_application_new(void);
/** @brief Refresh the displayed analysis results.
 * @param w Main window.
 */
void refresh_results(struct main_window *w);
/** @brief Read the selected beat rate.
 * @param combo Beat-rate selector.
 * @return Selected beats per hour, zero for guessing, or -1 if nothing is selected.
 */
int bph_combo_value(GtkWidget *combo);
/** @brief Apply a beat-rate selection change.
 * @param b Changed combo box.
 * @param w Main window.
 */
void handle_bph_change(GtkComboBox *b, struct main_window *w);
/** @brief Apply a lift-angle change.
 * @param b Changed spin button.
 * @param w Main window.
 */
void handle_la_change(GtkSpinButton *b, struct main_window *w);
/** @brief Create the beat-rate selector.
 * @return New combo box.
 */
GtkWidget *bph_combo_new(void);
/** @brief Select a beat rate in a combo box.
 * @param combo Beat-rate selector.
 * @param bph Beats per hour, or zero for guessing.
 */
void bph_combo_show(GtkWidget *combo, int bph);
/** @brief Set the window's beat-rate selector.
 * @param w Main window.
 * @param bph Beats per hour, or zero for guessing.
 */
void set_bph_combo(struct main_window *w, int bph);
/** @brief Apply a calibration setting change.
 * @param b Changed spin button.
 * @param w Main window.
 */
void handle_cal_change(GtkSpinButton *b, struct main_window *w);
/** @brief Format the calibration spin button value.
 * @param spin Calibration spin button.
 * @param data Signal user data.
 * @return GTK signal result.
 */
gboolean output_cal(GtkSpinButton *spin, gpointer data);
/** @brief Parse input for the calibration spin button.
 * @param spin Calibration spin button.
 * @param val Receives the parsed value.
 * @param data Signal user data.
 * @return GTK signal result.
 */
gboolean input_cal(GtkSpinButton *spin, double *val, gpointer data);
/** @brief The main window is being closed: ask about unsaved changes first.
 * @param window The window.
 * @param w Main window.
 * @return TRUE: the window is closed by quit() once answered.
 */
gboolean delete_event(GtkWindow *window, gpointer w);
/** @brief Handle the quit menu action.
 * @param m Activated menu item.
 * @param w Main window.
 */
void handle_quit(GtkWidget *m, struct main_window *w);
/** @brief Refresh the selected watch position control.
 * @param w Main window.
 */
void update_position_combo(struct main_window *w);
/** @brief Toggle calibration from the menu.
 * @param b Activated menu item.
 * @param w Main window.
 */
void handle_calibrate(GtkWidget *b, struct main_window *w);
/** @brief Handle the listening toggle.
 * @param button Changed toggle.
 * @param w Main window.
 */
void handle_listen_toggled(GtkToggleButton *button, struct main_window *w);
/** @brief Set whether measurement controls are active.
 * @param w Main window.
 * @param active Nonzero to activate controls.
 */
void controls_active(struct main_window *w, int active);
/** @brief Consume analysis results and refresh the window.
 * @param w Main window.
 * @return FALSE to remove the GLib source.
 */
guint refresh(struct main_window *w);

/* interface_watch.c */
/** @brief Get the selected saved watch.
 * @param w Main window.
 * @return Borrowed watch name, or NULL if none is selected.
 */
const char *selected_watch(struct main_window *w);
/** @brief Update watch control availability.
 * @param w Main window.
 */
void watch_update_buttons(struct main_window *w);
/** @brief Select a saved watch without applying its settings.
 * @param w Main window.
 * @param name Watch name, or NULL for no selection.
 */
void watch_select(struct main_window *w, const char *name);
/** @brief Rebuild the saved-watch selector.
 * @param w Main window.
 * @param name Watch to select, or NULL.
 */
void watch_populate(struct main_window *w, const char *name);
/** @brief Restore a remembered watch if its settings still match.
 * @param w Main window.
 */
void watch_restore(struct main_window *w);
/** @brief Clear the selected watch if its settings no longer match.
 * @param w Main window.
 */
void watch_sync_selection(struct main_window *w);
/** @brief Apply a watch's measurement settings.
 * @param w Main window.
 * @param bph Beats per hour.
 * @param la Lift angle in degrees.
 */
void watch_apply(struct main_window *w, int bph, double la);
/** @brief Handle a saved-watch selection change.
 * @param b Changed combo box.
 * @param w Main window.
 */
void handle_watch_change(GtkComboBox *b, struct main_window *w);
/** @brief Handle the save-watch button.
 * @param b Activated button.
 * @param w Main window.
 */
void handle_watch_save(GtkButton *b, struct main_window *w);
/** @brief Handle the delete-watch button.
 * @param b Activated button.
 * @param w Main window.
 */
void handle_watch_delete(GtkButton *b, struct main_window *w);

/* interface_tabs.c */
/** @brief Get the Trend of the selected tab.
 * @param w Main window.
 * @param tab Optional output for the selected tab.
 * @return Selected Trend, or NULL if the tab has none.
 */
struct trend *current_trend(struct main_window *w, GtkWidget **tab);
/** @brief Update the notes panel for the selected measurement.
 * @param w Main window.
 */
void notes_refresh_snapshot(struct main_window *w);
/** @brief Handle a notebook tab selection change.
 * @param nbk Notebook.
 * @param panel Selected page.
 * @param x Page index.
 * @param w Main window.
 */
void handle_tab_changed(GtkNotebook *nbk, GtkWidget *panel, guint x, struct main_window *w);
/** @brief Handle a notebook tab being closed.
 * @param nbk Notebook.
 * @param panel Closed page.
 * @param x Page index.
 * @param w Main window.
 */
void handle_tab_closed(GtkNotebook *nbk, GtkWidget *panel, guint x, struct main_window *w);
/** @brief Rebuild a measurement tab's label.
 * @param panel Measurement page.
 */
void update_tab_label(GtkWidget *panel);
/** @brief Handle an edited measurement name.
 * @param e Name entry.
 * @param w Main window.
 */
void handle_name_change(GtkEntry *e, struct main_window *w);
/** @brief Handle a watch position selection change.
 * @param b Changed combo box.
 * @param w Main window.
 */
void handle_position_change(GtkComboBox *b, struct main_window *w);
/** @brief Show a position in the window's selector.
 * @param w Main window.
 * @param pos Watch position.
 */
void show_position(struct main_window *w, int pos);
/** @brief Create a measurement tab label and close control.
 * @param name Label text.
 * @param panel_to_close Associated output panel.
 * @return New label widget.
 */
GtkWidget *make_tab_label(char *name, struct output_panel *panel_to_close);
/** @brief Apply changed paperstrip settings.
 * @param data Main window as callback data.
 * @param tick_seconds Time between marks.
 * @param window_seconds Displayed time span.
 */
void handle_paperstrip_settings_changed(
	void *data, double tick_seconds, double window_seconds);
/** @brief Apply a changed settling duration.
 * @param data Main window as callback data.
 * @param seconds Settling duration in seconds.
 */
void handle_settling_setting_changed(void *data, int seconds);
/** @brief Update the session after a Trend edit.
 * @param data Main window as callback data.
 * @param op Panel whose Trend changed.
 */
void handle_trend_changed(void *data, struct output_panel *op);
/** @brief Add a measurement tab to the session.
 * @param s Snapshot to display.
 * @param name Measurement name.
 * @param w Main window.
 * @return New output panel.
 */
struct output_panel *add_new_tab(struct snapshot *s, char *name, struct main_window *w);
/** @brief Reorder measurement tabs by run and snapshot.
 * @param w Main window.
 */
void tabs_reorder(struct main_window *w);
/** @brief Capture a snapshot into a new tab.
 * @param b Activated button.
 * @param w Main window.
 */
void handle_snapshot(GtkButton *b, struct main_window *w);
/** @brief Ctrl+Space: take a snapshot, when the button can.
 * @param w Main window.
 */
void snapshot_shortcut(struct main_window *w);
/** @brief Mark a measurement tab to be kept.
 * @param op Output panel.
 */
void tab_keep(struct output_panel *op);
/** @brief Collect the session's measurement tabs and snapshots.
 * @param w Main window.
 * @param tabs Receives the allocated tab array; free with g_free().
 * @param snaps Receives the allocated snapshot array; free with g_free().
 * @return Number of entries collected.
 */
int session_tabs(struct main_window *w, GtkWidget ***tabs, const struct snapshot ***snaps);

/* interface_session.c */
/** @brief Update session export action availability.
 * @param w Main window.
 */
void update_export_item(struct main_window *w);
/** @brief Check whether the session has unsaved changes.
 * @param w Main window.
 * @return Nonzero if modified.
 */
int session_is_modified(struct main_window *w);
/** @brief Refresh the session window title.
 * @param w Main window.
 */
void session_update_title(struct main_window *w);
/** @brief Record the session's current state as saved.
 * @param w Main window.
 */
void session_mark_saved(struct main_window *w);
/** @brief Set the session's watch label.
 * @param w Main window.
 * @param name Watch name.
 */
void session_set_watch_label(struct main_window *w, const char *name);
/** @brief Show a session-related message.
 * @param w Main window.
 * @param type GTK message type.
 * @param text Main message.
 * @param detail Optional detail text.
 */
void session_message(
	struct main_window *w, GtkMessageType type, const char *text, const char *detail);
/** @brief Choose the next run number for the session.
 * @param w Main window.
 * @return Next run number.
 */
int next_run_number(struct main_window *w);
/**
 * @brief What to do when a step of the session (saving, discarding,
 * opening, changing the watch) is over.
 * @param w Main window.
 * @param ok Nonzero if it was done, 0 if cancelled or failed.
 * @param data Data given with the callback.
 */
typedef void (*session_done)(struct main_window *w, int ok, void *data);
/** @brief Before the session is replaced or the program closed: ask whether
 * to save the unsaved changes (and save them), without waiting.
 * @param w Main window.
 * @param done Called once: ok nonzero if the operation may go on. Called at
 * once when there is nothing to save.
 * @param data Passed to @p done.
 * @param free_data Frees @p data after @p done, or NULL.
 */
void session_confirm_discard(
	struct main_window *w, session_done done, void *data, GDestroyNotify free_data);
/** @brief Write the whole session to a file, safely, without making it the
 * session's file (the session stays as it is).
 * @param w Main window.
 * @param path File to write.
 * @return 0 on success.
 */
int session_write(struct main_window *w, const char *path);
/** @brief Replace the session with the one in a file, without asking about
 * unsaved changes.
 * @param w Main window.
 * @param path File to read.
 * @param session_file The session's file from now on: @p path, another file
 * (a recovered session keeps the file it had), or NULL for none. Only when it
 * is @p path does the file go to Open recent.
 * @return 1 if opened.
 */
int session_load(struct main_window *w, const char *path, const char *session_file);

/* Automatic saving and recovery (interface_recovery.c) */

/** @brief At the start, before anything marks the session saved: notes
 * whether a session of a run that did not end normally is waiting to be
 * recovered, so that it is kept until the user answers.
 * @param w Main window.
 */
void session_recovery_init(struct main_window *w);
/** @brief Once the window is up: start saving automatically and offer the
 * session waiting to be recovered, if any.
 * @param w Main window.
 */
void session_recovery_start(struct main_window *w);
/** @brief Save the session to the recovery file now, if it has unsaved
 * changes, or records a run with readings and has no file yet, and no
 * recovery is waiting for an answer.
 * @param w Main window.
 * @return 1 if written.
 */
int session_autosave(struct main_window *w);
/** @brief Offer the session waiting to be recovered, if any.
 * @param w Main window.
 */
void session_recovery_offer(struct main_window *w);
/** @brief Nothing is left to recover (the session was saved, replaced or
 * closed on purpose): the recovery file is deleted, unless one is waiting for
 * an answer.
 * @param w Main window.
 */
void session_recovery_forget(struct main_window *w);
/** @brief Stop saving automatically (the program ends).
 * @param w Main window.
 */
void session_recovery_stop(struct main_window *w);
/** @brief Handle the session information bar's response.
 * @param bar Information bar.
 * @param response Response identifier.
 * @param w Main window.
 */
void handle_session_bar_response(GtkInfoBar *bar, gint response, struct main_window *w);
/** @brief Rebuild the recent sessions menu.
 * @param w Main window.
 */
void recent_menu_update(struct main_window *w);
/* Where Open recent is in its part of the File menu */
#define RECENT_POSITION 2
/** @brief File > Open recent: open one of its sessions.
 * @param w Main window.
 * @param path Session path.
 */
void open_recent_session(struct main_window *w, const char *path);
/** @brief Open a session and replace the current session on success, after
 * asking about unsaved changes.
 * @param w Main window.
 * @param path Session path.
 * @param done Called once: ok nonzero if it was opened. May be NULL.
 * @param data Passed to @p done.
 * @param free_data Frees @p data after @p done, or NULL.
 */
void session_open(struct main_window *w, const char *path, session_done done, void *data,
	GDestroyNotify free_data);
/** @brief The user chose another watch (name NULL: none): with measurements
 * in the session, ask whether to start a new session or to associate this
 * one with it. If cancelled, the selection goes back to the watch of the
 * session.
 * @param w Main window.
 * @param name Watch name.
 * @param done Called once: ok nonzero if the change is allowed. May be NULL.
 * @param data Passed to @p done.
 * @param free_data Frees @p data after @p done, or NULL.
 */
void session_watch_change(struct main_window *w, const char *name, session_done done,
	void *data, GDestroyNotify free_data);
/** @brief Start a new session from the menu.
 * @param m Activated menu item.
 * @param w Main window.
 */
void handle_new_session(GtkWidget *m, struct main_window *w);
/** @brief Save the current session.
 * @param m Activated menu item.
 * @param w Main window.
 */
void handle_save(GtkWidget *m, struct main_window *w);
/** @brief Save the current session under a chosen path.
 * @param m Activated menu item.
 * @param w Main window.
 */
void handle_save_as(GtkWidget *m, struct main_window *w);
/** @brief Export the selected Trend as CSV.
 * @param m Activated menu item.
 * @param w Main window.
 */
void export_trend_csv(GtkWidget *m, struct main_window *w);
/** @brief Choose and open a session.
 * @param m Activated menu item.
 * @param w Main window.
 */
void handle_open_session(GtkWidget *m, struct main_window *w);

/* interface_runs.c */
/** @brief Update deletion controls for the selected measurement.
 * @param w Main window.
 */
void delete_update(struct main_window *w);
/** @brief Open the watch or lift-angle correction action.
 * @param m Activated menu item.
 * @param w Main window.
 */
void handle_lift_angle(GtkWidget *m, struct main_window *w);
/** @brief Confirm deletion of a run or snapshot tab.
 * @param w Main window.
 * @param tab Tab to delete.
 */
void delete_tab_ask(struct main_window *w, GtkWidget *tab);
/** @brief Handle the delete measurement action.
 * @param widget Activated control.
 * @param w Main window.
 */
void handle_delete(GtkWidget *widget, struct main_window *w);
/** @brief Refresh recording controls and labels.
 * @param w Main window.
 */
void record_update(struct main_window *w);
/** @brief Keep the computer from going to sleep, or let it again
 * (interface_power.c). Done by record_update() while a run is recorded.
 * @param w Main window.
 * @param awake Nonzero to keep it awake.
 */
void keep_awake(struct main_window *w, int awake);

/* interface_combine.c */
/**
 * @brief Offer Edit > Combine runs… with two closed runs or more.
 * @param w Main window.
 */
void combine_update(struct main_window *w);
/**
 * @brief Handle Edit > Combine runs…: ask which two runs, and join them.
 * @param widget Activating widget, unused.
 * @param w Main window.
 */
void handle_combine(GtkWidget *widget, struct main_window *w);

/* interface_marks.c */
/**
 * @brief Make the Mark button available while a run is open.
 * @param w Main window.
 */
void mark_update(struct main_window *w);
/**
 * @brief Handle the Mark button: ask for a mark of an event on the Trend.
 * @param b Activated button.
 * @param w Main window.
 */
void handle_mark(GtkButton *b, struct main_window *w);
/** @brief A change that the program makes, or puts back, after
 * run_confirm_trend_reset().
 * @param w Main window.
 * @param data Data given with it.
 */
typedef void (*trend_change_fn)(struct main_window *w, void *data);
/** @brief Make a change that starts the Trend of the run being recorded
 * over. When that Trend is long (10 minutes or more), ask first: close the
 * run in its tab before the change, delete the Trend, or cancel.
 * @param w Main window.
 * @param apply Makes the change; called at once when nothing is asked.
 * @param restore Puts back what the control shows, on Cancel; NULL when
 * the change cannot be cancelled (no Cancel button).
 * @param data Passed to @p apply and @p restore.
 * @param free_data Frees @p data at the end, or NULL.
 */
void run_confirm_trend_reset(struct main_window *w, trend_change_fn apply,
	trend_change_fn restore, void *data, GDestroyNotify free_data);
/** @brief Begin a new recording run.
 * @param w Main window.
 * @param number Run number.
 */
void run_start_new(struct main_window *w, int number);
/** @brief Close the current run and retain its measurements.
 * @param w Main window.
 */
void run_close(struct main_window *w);
/** @brief Pause the run being recorded: it stays open without readings.
 * @param w Main window.
 */
void run_pause(struct main_window *w);
/** @brief Go on with the paused run.
 * @param w Main window.
 * @param settle Nonzero to start the settling time again.
 */
void run_resume(struct main_window *w, int settle);
/** @brief Handle the Record/Pause button: start a run, pause it or go on with it.
 * @param b Activated button.
 * @param w Main window.
 */
void handle_record(GtkButton *b, struct main_window *w);
/** @brief Handle the Stop button: end the run.
 * @param b Activated button.
 * @param w Main window.
 */
void handle_stop(GtkButton *b, struct main_window *w);

/* interface_file_player.c */
/** @brief Request an analysis cycle for recording playback.
 * @param data Main window as callback data.
 * @param show Nonzero if results should be displayed.
 * @return Requested cycle number, or zero if no cycle could be requested.
 */
uint64_t file_cycle_trigger(void *data, int show);
/** @brief Handle the end of a recording.
 * @param w Main window.
 */
void file_check_end(struct main_window *w);
/** @brief Refresh recording player controls.
 * @param w Main window.
 */
void file_player_update(struct main_window *w);
/** @brief Create the recording player controls.
 * @param w Main window.
 */
void make_file_player(struct main_window *w);

/* interface_menu.c */
/** @brief Enable or disable an action of the menus (and its shortcut).
 * @param action The action, or NULL (nothing happens).
 * @param enabled Nonzero to enable it.
 */
void action_set_enabled(GSimpleAction *action, int enabled);
/** @brief Set the wanted availability of a menu action; calibration keeps
 * it disabled meanwhile.
 * @param w Main window.
 * @param action The action, or NULL.
 * @param enabled Nonzero to enable it.
 */
void set_menu_item_enabled(struct main_window *w, GSimpleAction *action, int enabled);
/** @brief Read the requested availability of a menu action.
 * @param action The action.
 * @return Nonzero if it is wanted enabled.
 */
int menu_item_wanted(GSimpleAction *action);
/** @brief Tools > Start calibration, or Stop calibration while calibrating.
 * @param w Main window.
 */
void calibration_menu_update(struct main_window *w);
/** @brief Build the main window's menus and controls.
 * @param w Main window to initialize.
 */
void init_main_window(struct main_window *w);
/** @brief Edit > Delete selected range follows the selection of the Trend
 * shown. Cheap when nothing changed.
 * @param w Main window.
 */
void delete_range_update(struct main_window *w);
/** @brief Update Edit > Delete selected range as soon as a range of the Trend
 * of @p op is chosen or forgotten.
 * @param w Main window.
 * @param op Output panel with a Trend.
 */
void follow_trend_selection(struct main_window *w, struct output_panel *op);

#endif
