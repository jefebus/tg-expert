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

/* report_dialog.c: File > Export report */

#ifndef TG_EXPERT_REPORT_DIALOG_H_INCLUDED
#define TG_EXPERT_REPORT_DIALOG_H_INCLUDED

struct main_window;

/**
 * @brief Open the PDF report export dialog.
 * @param w Main window owning the dialog.
 */
void report_dialog_open(struct main_window *w);

#endif
