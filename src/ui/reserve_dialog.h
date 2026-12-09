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

/* reserve_dialog.c: Tools > Power reserve test */

#ifndef TG_EXPERT_RESERVE_DIALOG_H_INCLUDED
#define TG_EXPERT_RESERVE_DIALOG_H_INCLUDED

struct main_window;

/**
 * @brief Open the window of the power reserve test, or bring it to the front.
 * @param w Main window.
 */
void reserve_window_open(struct main_window *w);
/**
 * @brief Follow the run: called with each reading and as time passes (refresh()).
 * @param w Main window.
 */
void reserve_window_update(struct main_window *w);
/**
 * @brief Whether the test controls the run (running, or with its results).
 * @param w Main window.
 * @return Nonzero while it does.
 */
int reserve_window_active(const struct main_window *w);
/**
 * @brief Whether a guided measurement or a power reserve test controls the run.
 *
 * Record/Pause/Stop, the live position and calibration are then locked (the guided
 * measurement lets Pause stop the time of a position: guided_window_can_pause()).
 * @param w Main window.
 * @return Nonzero while one does.
 */
int test_window_active(const struct main_window *w);

#endif
