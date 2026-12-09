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

/* guided_dialog.c: Tools > Guided measurement (TG-11) */

#ifndef TG_EXPERT_GUIDED_DIALOG_H_INCLUDED
#define TG_EXPERT_GUIDED_DIALOG_H_INCLUDED

struct main_window;

/**
 * @brief Open the guided measurement window.
 * @param w Main window owning the measurement.
 */
void guided_window_open(struct main_window *w);
/* Called with each Trend reading of the run (refresh()), and as time passes */
/**
 * @brief Update the guided window after a reading or elapsed time.
 * @param w Main window owning the measurement.
 */
void guided_window_update(struct main_window *w);
/* The measurement controls the run: Record/Pause/Stop, the live position and
 * calibration are locked. Only Pause, and Record after it, stay available
 * while a position settles or is measured */
/**
 * @brief Check whether guided measurement controls the run.
 * @param w Main window to inspect.
 * @return Nonzero while the measurement controls the run.
 */
int guided_window_active(const struct main_window *w);
/**
 * @brief Check whether Record/Pause may pause the run or go on with it.
 * @param w Main window to inspect.
 * @return Nonzero while a position settles, is measured or is paused.
 */
int guided_window_can_pause(const struct main_window *w);

#endif
