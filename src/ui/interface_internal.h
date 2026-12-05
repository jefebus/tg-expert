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
void refresh_results(struct main_window *w);
int bph_combo_value(GtkWidget *combo);
void handle_bph_change(GtkComboBox *b, struct main_window *w);
void handle_la_change(GtkSpinButton *b, struct main_window *w);
GtkWidget *bph_combo_new(void);
void bph_combo_show(GtkWidget *combo, int bph);
void set_bph_combo(struct main_window *w, int bph);
void handle_cal_change(GtkSpinButton *b, struct main_window *w);
gboolean output_cal(GtkSpinButton *spin, gpointer data);
gboolean input_cal(GtkSpinButton *spin, double *val, gpointer data);
gboolean delete_event(GtkWidget *widget, GdkEvent *event, gpointer w);
void handle_quit(GtkMenuItem *m, struct main_window *w);
void update_position_combo(struct main_window *w);
void handle_calibrate(GtkMenuItem *b, struct main_window *w);
void handle_listen_toggled(GtkToggleButton *button, struct main_window *w);
void controls_active(struct main_window *w, int active);
guint refresh(struct main_window *w);

/* interface_watch.c */
const char *selected_watch(struct main_window *w);
void watch_update_buttons(struct main_window *w);
void watch_select(struct main_window *w, const char *name);
void watch_populate(struct main_window *w, const char *name);
void watch_restore(struct main_window *w);
void watch_sync_selection(struct main_window *w);
void watch_apply(struct main_window *w, int bph, double la);
void handle_watch_change(GtkComboBox *b, struct main_window *w);
void handle_watch_save(GtkButton *b, struct main_window *w);
void handle_watch_delete(GtkButton *b, struct main_window *w);

/* interface_tabs.c */
struct trend *current_trend(struct main_window *w, GtkWidget **tab);
void notes_refresh_snapshot(struct main_window *w);
void handle_tab_changed(GtkNotebook *nbk, GtkWidget *panel, guint x, struct main_window *w);
void handle_tab_closed(GtkNotebook *nbk, GtkWidget *panel, guint x, struct main_window *w);
void update_tab_label(GtkWidget *panel);
void handle_name_change(GtkEntry *e, struct main_window *w);
void handle_position_change(GtkComboBox *b, struct main_window *w);
void show_position(struct main_window *w, int pos);
GtkWidget *make_tab_label(char *name, struct output_panel *panel_to_close);
void handle_paperstrip_settings_changed(
	void *data, double tick_seconds, double window_seconds);
void handle_settling_setting_changed(void *data, int seconds);
void handle_trend_changed(void *data, struct output_panel *op);
struct output_panel *add_new_tab(struct snapshot *s, char *name, struct main_window *w);
void tabs_reorder(struct main_window *w);
void handle_snapshot(GtkButton *b, struct main_window *w);
gboolean handle_key_press(GtkWidget *widget, GdkEventKey *event, struct main_window *w);
void tab_keep(struct output_panel *op);
int session_tabs(struct main_window *w, GtkWidget ***tabs, const struct snapshot ***snaps);

/* interface_session.c */
void update_export_item(struct main_window *w);
int session_is_modified(struct main_window *w);
void session_update_title(struct main_window *w);
void session_mark_saved(struct main_window *w);
void session_set_watch_label(struct main_window *w, const char *name);
void session_message(
	struct main_window *w, GtkMessageType type, const char *text, const char *detail);
int next_run_number(struct main_window *w);
int session_confirm_discard(struct main_window *w);
void handle_session_bar_response(GtkInfoBar *bar, gint response, struct main_window *w);
void recent_menu_update(struct main_window *w);
int session_open(struct main_window *w, const char *path);
int session_watch_change_allowed(struct main_window *w, const char *name);
void handle_new_session(GtkMenuItem *m, struct main_window *w);
void handle_save(GtkMenuItem *m, struct main_window *w);
void handle_save_as(GtkMenuItem *m, struct main_window *w);
void export_trend_csv(GtkMenuItem *m, struct main_window *w);
void handle_open_session(GtkMenuItem *m, struct main_window *w);

/* interface_runs.c */
void delete_update(struct main_window *w);
void handle_lift_angle(GtkMenuItem *m, struct main_window *w);
void delete_tab_ask(struct main_window *w, GtkWidget *tab);
void handle_delete(GtkWidget *widget, struct main_window *w);
void record_update(struct main_window *w);
void run_start_new(struct main_window *w, int number);
void run_close(struct main_window *w);
void handle_record(GtkButton *b, struct main_window *w);

/* interface_file_player.c */
uint64_t file_cycle_trigger(void *data, int show);
void file_check_end(struct main_window *w);
void file_player_update(struct main_window *w);
void make_file_player(struct main_window *w);

/* interface_menu.c */
void set_menu_item_enabled(struct main_window *w, GtkWidget *item, int enabled);
int menu_item_wanted(GtkWidget *item);
void init_main_window(struct main_window *w);

#endif
