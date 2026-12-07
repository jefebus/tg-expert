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
/**
 * @brief Create the project and measurement notes panel.
 * @param w Main window owning the panel.
 * @return New panel.
 */
struct notes_panel *notes_panel_new(struct main_window *w);
/**
 * @brief Get the notes panel's widget.
 * @param np Notes panel.
 * @return Panel widget.
 */
GtkWidget *notes_panel_widget(struct notes_panel *np);
/**
 * @brief Release the notes panel.
 * @param np Panel to release.
 */
void notes_panel_free(struct notes_panel *np);
/**
 * @brief Show the project's fields from the main window.
 * @param np Notes panel.
 */
void notes_panel_show_project(struct notes_panel *np); // all project fields, from w->project
/**
 * @brief Refresh the watch information shown in the panel.
 * @param np Notes panel.
 */
void notes_panel_show_watch(struct notes_panel *np);
/* The Measurement page edits *target (the notes of a run or snapshot), shown
 * as "Notes of: <title>"; target NULL shows the message none instead (NULL:
 * the default hint) */
/**
 * @brief Show an editable measurement note or an empty-selection message.
 * @param np Notes panel.
 * @param target Address of the run or snapshot notes, or NULL for no selection.
 * @param title Measurement title.
 * @param none Message for no selection, or NULL for the default hint.
 */
void notes_panel_show_measurement(
	struct notes_panel *np, char **target, const char *title, const char *none);
/**
 * @brief Detach notes that are about to be freed.
 * @param np Notes panel.
 * @param target Address of the notes being freed.
 */
void notes_panel_forget(struct notes_panel *np, char **target); // the notes are being freed
/**
 * @brief Connect the check entry of the menu to panel visibility.
 * @param np Notes panel.
 * @param action Its action, with a boolean state.
 */
void notes_panel_attach_toggle(struct notes_panel *np, GSimpleAction *action);
/**
 * @brief Read the saved panel visibility preference.
 * @param w Main window containing the settings.
 * @return Nonzero if the panel should be visible.
 */
int notes_panel_remembered_visible(struct main_window *w);
/**
 * @brief Show or hide the notes panel.
 * @param np Notes panel.
 * @param visible Nonzero to show it.
 */
void notes_panel_set_visible(struct notes_panel *np, int visible);

#endif
