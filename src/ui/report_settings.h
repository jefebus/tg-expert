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

/* report_settings.c: Settings > Report letterhead, the workshop's details for
 * the PDF report, kept in the [report] group of the configuration file and
 * the logo in a PNG next to it */

#ifndef TG_EXPERT_REPORT_SETTINGS_H_INCLUDED
#define TG_EXPERT_REPORT_SETTINGS_H_INCLUDED

struct main_window;
struct report_letterhead;

/**
 * @brief Open the dialog of the workshop's letterhead.
 * @param w Main window owning the dialog.
 */
void report_settings_open(struct main_window *w);

/**
 * @brief Read the saved letterhead: the texts from the configuration and the
 * logo from its file.
 * @param w Main window holding the configuration.
 * @param l Filled with owned copies; empty if nothing is saved. Free with
 * report_letterhead_clear().
 */
void report_letterhead_load(struct main_window *w, struct report_letterhead *l);

/**
 * @brief Whether the letterhead is to be used ("Use my workshop's letterhead"
 * in the dialog). Its details are kept when it is not.
 * @param w Main window holding the configuration.
 * @return 1 if it is used, 0 if the report has the program's header.
 */
int report_letterhead_enabled(struct main_window *w);

#endif
