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

/* The algorithm parameters and their storage in the settings file
 * (algorithm_settings.c, core), and their dialog (algorithm_dialog.c, UI) */

#ifndef TG_EXPERT_ALGORITHM_SETTINGS_H_INCLUDED
#define TG_EXPERT_ALGORITHM_SETTINGS_H_INCLUDED

#include <glib.h>

#include "algo.h"

struct main_window;

/* Groups of parameters in the dialog */
enum {
	GROUP_FILTER,
	GROUP_NOISE,
	GROUP_PERIOD,
	GROUP_AUTO,
	GROUP_BEAT,
	GROUP_FOLD,
	GROUP_TRACE,
	GROUP_AMPLITUDE,
	GROUP_CALIBRATION,
	GROUP_COUNT
};

struct algorithm_parameter_info {
	const char *key, *label;
	int expert, group, digits;
	double initial, min, max, step;
};

/* Key, label, group and range of every parameter, by enum algorithm_parameter */
extern const struct algorithm_parameter_info algorithm_parameter_info[ALG_COUNT];

/* algorithm_settings.c */
/**
 * @brief Load algorithm parameters from the window's settings.
 * @param w Window holding the configuration.
 */
void algorithm_settings_load(struct main_window *w);
/**
 * @brief Check whether relevant algorithm parameters differ from defaults.
 * @param light Nonzero to ignore parameters unused by light mode.
 * @return Nonzero if relevant settings are customized.
 */
int algorithm_settings_custom(int light);
/**
 * @brief Remove default-valued algorithm entries from a configuration.
 * @param config Settings to update.
 */
void algorithm_settings_prune_defaults(GKeyFile *config);
/* The parameters the user can change (not the fixed ones) */
/**
 * @brief Check whether a parameter is user-editable.
 * @param i Parameter index.
 * @return Nonzero if editable.
 */
int algorithm_parameter_editable(int i);
/* The parameters that light mode does not use */
/**
 * @brief Check whether a parameter belongs to noise processing.
 * @param i Parameter index.
 * @return Nonzero for parameters unused in light mode.
 */
int algorithm_parameter_noise(int i);
/* The windows of the values fit in every supported sample rate */
/**
 * @brief Validate noise window sizes at all supported sample rates.
 * @param values Parameter values indexed by enum algorithm_parameter.
 * @return Nonzero if the windows fit.
 */
int algorithm_windows_valid(const double *values);
/* Write the values that differ from the defaults into config; the calibration
 * ones only if calibration_edits says they were edited */
/**
 * @brief Store nondefault editable parameter values in a configuration.
 * @param config Settings to update.
 * @param values Parameter values indexed by enum algorithm_parameter.
 * @param calibration_edits Flags indicating edited calibration parameters.
 */
void algorithm_settings_set_values(
	GKeyFile *config, const double *values, const gboolean *calibration_edits);
/* Save the values and the light mode in the settings file of w. Returns 0,
 * leaving everything as it was, if they are invalid or the file cannot be
 * written. *changed tells whether the algorithm has to restart. */
/**
 * @brief Validate and save the algorithm settings.
 * @param w Window holding the configuration.
 * @param values Parameter values indexed by enum algorithm_parameter.
 * @param calibration_edits Flags indicating edited calibration parameters.
 * @param light Requested light mode.
 * @param changed Receives whether the algorithm must restart.
 * @return Nonzero on success, zero if invalid or the file cannot be written.
 */
int algorithm_settings_save(struct main_window *w, const double *values,
	const gboolean *calibration_edits, int light, int *changed);

/* algorithm_dialog.c */
/**
 * @brief Open the algorithm settings dialog.
 * @param w Main window owning the dialog.
 */
void algorithm_settings_open(struct main_window *w);

#endif
