/*
    tg-expert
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

/* compare_dialog.c: Tools > Compare runs */

#ifndef TG_EXPERT_COMPARE_DIALOG_H_INCLUDED
#define TG_EXPERT_COMPARE_DIALOG_H_INCLUDED

struct main_window;

/**
 * @brief Open the window that compares two runs, or bring it to the front.
 * @param w Main window.
 */
void compare_window_open(struct main_window *w);
/**
 * @brief Follow the runs of the session and the readings of those compared (refresh()).
 * @param w Main window.
 */
void compare_window_update(struct main_window *w);
/**
 * @brief The runs compared in the window, for the report to propose them.
 * @param w Main window.
 * @param before Receives the number of the run before.
 * @param after Receives the number of the run after.
 * @return Nonzero if the window is open with two runs chosen.
 */
int compare_window_choice(const struct main_window *w, int *before, int *after);

#endif
