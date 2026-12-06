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

/* audio_settings.c: the audio settings dialog */

#ifndef TG_EXPERT_AUDIO_SETTINGS_H_INCLUDED
#define TG_EXPERT_AUDIO_SETTINGS_H_INCLUDED

struct main_window;

/**
 * @brief Open the audio settings dialog.
 * @param w Main window owning the dialog.
 */
void audio_settings_open(struct main_window *w);
/**
 * @brief Refresh the audio settings dialog from the current state.
 * @param w Main window owning the dialog.
 */
void audio_settings_update(struct main_window *w);
/**
 * @brief Check whether the audio settings dialog is open.
 * @param w Main window to inspect.
 * @return Nonzero if the dialog is open.
 */
int audio_settings_is_open(struct main_window *w);

#endif
