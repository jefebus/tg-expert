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

/* positional_dialog.c: Tools > Positional evaluation (TG-43) */

#ifndef TG_EXPERT_POSITIONAL_DIALOG_H_INCLUDED
#define TG_EXPERT_POSITIONAL_DIALOG_H_INCLUDED

#include <gtk/gtk.h>

#include "positional.h"

struct main_window;

/**
 * @brief Open the positional evaluation window.
 * @param w Main window owning the dialog.
 */
void positional_window_open(struct main_window *w);
/* Show the evaluation again if the selected Trend changed, or always with force */
/**
 * @brief Refresh the positional evaluation when its Trend changes.
 * @param w Main window owning the dialog.
 * @param force Nonzero to rebuild even if the Trend did not change.
 */
void positional_window_update(struct main_window *w, int force);
/* The tables and warnings of an evaluation, packed into a vertical box */
/**
 * @brief Build the evaluation tables and warnings in a container.
 * @param box Vertical box to populate.
 * @param e Positional evaluation to display.
 */
void positional_build_evaluation(GtkWidget *box, const struct positional_eval *e);

#endif
