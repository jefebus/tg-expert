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

/* notes_panel.c: the project and notes panel below the tabs (TG-29) */

#ifndef TG_EXPERT_NOTES_PANEL_H_INCLUDED
#define TG_EXPERT_NOTES_PANEL_H_INCLUDED

#include <gtk/gtk.h>

struct main_window;

struct notes_panel;
struct notes_panel *notes_panel_new(struct main_window *w);
GtkWidget *notes_panel_widget(struct notes_panel *np);
void notes_panel_free(struct notes_panel *np);
void notes_panel_show_project(struct notes_panel *np); // all project fields, from w->project
void notes_panel_show_watch(struct notes_panel *np);
/* The Measurement page edits *target (the notes of a run or snapshot), shown
 * as "Notes of: <title>"; target NULL shows the message none instead (NULL:
 * the default hint) */
void notes_panel_show_measurement(
	struct notes_panel *np, char **target, const char *title, const char *none);
void notes_panel_forget(struct notes_panel *np, char **target); // the notes are being freed
void notes_panel_attach_toggle(struct notes_panel *np, GtkWidget *check_item);
int notes_panel_remembered_visible(struct main_window *w);
void notes_panel_set_visible(struct notes_panel *np, int visible);

#endif
