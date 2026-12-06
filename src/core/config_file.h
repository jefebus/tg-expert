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

/* config.c: the settings file (INI) and the watches stored in it */

#ifndef TG_EXPERT_CONFIG_H_INCLUDED
#define TG_EXPERT_CONFIG_H_INCLUDED

#include <glib.h>

struct main_window;

#define CONFIG_FIELDS(OP)                                            \
	OP(bph, bph, int)                                            \
	OP(lift_angle, la, double)                                   \
	OP(calibration, cal, int)                                    \
	OP(light_algorithm, is_light, int)                           \
	OP(audio_device, audio_device, int)                          \
	OP(audio_api, audio_api, int)                                \
	OP(listen_volume, listen_volume, double)                     \
	OP(csv_format, csv_format, int)                              \
	OP(settling_seconds, settling_seconds, int)                  \
	OP(guided_preset, guided_preset, int)                        \
	OP(guided_minutes, guided_minutes, int)                      \
	OP(audio_rate, nominal_sr, int)                              \
	OP(paperstrip_tick_seconds, paperstrip_tick_seconds, double) \
	OP(paperstrip_window_seconds, paperstrip_window_seconds, double)

#define AUDIO_DEVICE_NAME_KEY "audio_device_name"
#define AUDIO_OUTPUT_DEVICE_NAME_KEY "audio_output_device_name"

struct conf_data {
#define DEF(NAME, PLACE, TYPE) TYPE PLACE;
	CONFIG_FIELDS(DEF)
};

/**
 * @brief Load settings and initialize the window's configuration state.
 * @param w Window whose settings are loaded.
 */
void load_config(struct main_window *w);
/**
 * @brief Save settings, logging a warning if writing fails.
 * @param w Window holding the settings.
 */
void save_config(struct main_window *w);
/**
 * @brief Save settings and report any write error.
 * @param w Window holding the settings.
 * @param error Optional GLib error output.
 * @return TRUE on success, FALSE on failure.
 */
gboolean save_config_checked(struct main_window *w, GError **error);
/**
 * @brief Save the configuration if tracked settings have changed.
 * @param w Window holding the settings.
 */
void save_on_change(struct main_window *w);
/**
 * @brief Release the window's configuration state.
 * @param w Window whose configuration is closed.
 */
void close_config(struct main_window *w);

#define WATCH_NAME_MAX 64 // characters
/**
 * @brief Validate a saved-watch name for use in the settings file.
 * @param name UTF-8 name to validate.
 * @return Nonzero if valid.
 */
int watch_name_valid(const char *name);
/**
 * @brief Check whether a named watch exists in settings.
 * @param w Window holding the configuration.
 * @param name Watch name.
 * @return Nonzero if the watch exists.
 */
int watch_exists(struct main_window *w, const char *name);
/**
 * @brief Read the settings of a saved watch.
 * @param w Window holding the configuration.
 * @param name Watch name.
 * @param bph Receives beats per hour.
 * @param la Receives lift angle in degrees.
 * @return Zero on success, nonzero if the watch is invalid or unavailable.
 */
int get_watch(struct main_window *w, const char *name, int *bph, double *la);
/**
 * @brief List valid saved watches.
 * @param w Window holding the configuration.
 * @return Newly allocated NULL-terminated names; free with g_strfreev().
 */
gchar **list_watches(struct main_window *w); // free with g_strfreev
/**
 * @brief Save a named watch and write the settings file.
 * @param w Window holding the configuration.
 * @param name Watch name.
 * @param bph Beats per hour.
 * @param la Lift angle in degrees.
 */
void set_watch(struct main_window *w, const char *name, int bph, double la);
/**
 * @brief Delete a saved watch and write the settings file.
 * @param w Window holding the configuration.
 * @param name Watch name.
 */
void delete_watch(struct main_window *w, const char *name);

/* The last watch the user picked, kept in [tg] so it survives restarts: NULL if none
 * (g_free() it); remember it (NULL forgets it) */
/**
 * @brief Read the last selected watch name.
 * @param w Window holding the configuration.
 * @return Allocated name, or NULL if none; free with g_free().
 */
gchar *watch_remembered(struct main_window *w);
/**
 * @brief Remember or forget the selected watch in settings.
 * @param w Window holding the configuration.
 * @param name Watch name, or NULL to forget it.
 */
void watch_remember(struct main_window *w, const char *name);
/* The watch name exists and has this bph and, within 0.05 degrees, this lift angle */
/**
 * @brief Compare a saved watch's settings with a measurement.
 * @param w Window holding the configuration.
 * @param name Watch name.
 * @param bph Beats per hour.
 * @param la Lift angle in degrees.
 * @return Nonzero if the watch exists and its settings match.
 */
int watch_matches(struct main_window *w, const char *name, int bph, double la);

#endif
