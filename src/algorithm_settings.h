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

/* algorithm_settings.c: the algorithm parameters, their storage in the
 * settings file and their dialog */

#ifndef TG_EXPERT_ALGORITHM_SETTINGS_H_INCLUDED
#define TG_EXPERT_ALGORITHM_SETTINGS_H_INCLUDED

#include <glib.h>

struct main_window;

void algorithm_settings_load(struct main_window *w);
void algorithm_settings_open(struct main_window *w);
int algorithm_settings_custom(int light);
void algorithm_settings_prune_defaults(GKeyFile *config);

#endif
