/*
    tg-expert
    Copyright (C) 2026 jefebus

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 2 as
    published by the Free Software Foundation.
*/
#include "tg.h"

const struct algorithm_parameter_info algorithm_parameter_info[ALG_COUNT] = {
	{"filter", N_("Audio and envelope cutoff (Hz)"), 0, GROUP_FILTER, 0, 3000, 500, 5000, 100},
	{"noise_window", N_("Noise energy window (ms)"), 1, GROUP_NOISE, 0, 20, 10, 30, 1},
	{"noise_segment", N_("Noise reference segment length (ms)"), 1, GROUP_NOISE, 0, 500, 300,
		700, 10},
	{"noise_threshold", N_("Noise rejection threshold (× reference)"), 0, GROUP_NOISE, 1, 2, 1,
		3, 0.1},
	{"taper", N_("FFT edge taper (ms)"), 1, GROUP_FILTER, 0, 100, 50, 150, 5},
	{"lobes", N_("Maximum peak lobes"), 1, GROUP_PERIOD, 0, 20, 10, 30, 1},
	{"guess_search", N_("Period search half-width (± ms)"), 0, GROUP_PERIOD, 0, 20, 10, 30, 1},
	{"harmonic", N_("Minimum shorter-period peak (%)"), 1, GROUP_AUTO, 0, 90, 80, 100, 1},
	{"double_trigger", N_("Double-trigger check threshold (%)"), 1, GROUP_AUTO, 0, 20, 10, 30,
		1},
	{"period_refine", N_("Period refinement half-width (± ms)"), 1, GROUP_PERIOD, 0, 20, 10, 30,
		1},
	{"be_search", N_("Opposite-beat search half-width (± ms)"), 0, GROUP_BEAT, 0, 20, 10, 30,
		1},
	{"tic_smoothing", N_("Tic/toc alignment smoothing (ms)"), 1, GROUP_BEAT, 1, 0.5, 0.1, 1,
		0.1},
	{"event_search", N_("Trace event search half-width (± ms)"), 1, GROUP_TRACE, 0, 20, 10, 30,
		1},
	{"trim", N_("High samples discarded per phase bin (%)"), 1, GROUP_FOLD, 0, 20, 10, 30, 1},
	{"amp_smoothing", N_("Amplitude smoothing window (ms)"), 1, GROUP_AMPLITUDE, 1, 1, 0.5, 2,
		0.1},
	{"amp_smooth_strength", N_("Amplitude smoothing strength (%)"), 0, GROUP_AMPLITUDE, 0, 85,
		0, 100, 5},
	/* xgettext:no-c-format */
	{"amp_fall_threshold", N_("Final pulse group threshold (% of peak)"), 1, GROUP_AMPLITUDE, 0,
		75, 5, 90, 1},
	/* xgettext:no-c-format */
	{"amp_initial", N_("Starting lift-pulse threshold (% of peak)"), 1, GROUP_AMPLITUDE, 1, 1,
		0.1, 5, 0.1},
	{"amp_noise", N_("Lift-pulse background multiplier (×)"), 1, GROUP_AMPLITUDE, 1, 1.4, 1.2,
		2, 0.1},
	/* xgettext:no-c-format */
	{"amp_limit", N_("Lift-pulse threshold ceiling (% of peak)"), 1, GROUP_AMPLITUDE, 0, 20, 10,
		30, 1},
	{"amp_step", N_("Amplitude threshold multiplier"), 1, GROUP_AMPLITUDE, 1, 1.4, 1.2, 2, 0.1},
	{"amp_min", N_("Minimum accepted balance amplitude (°)"), 0, GROUP_AMPLITUDE, 0, 135, 90,
		135, 1},
	{"amp_difference", N_("Maximum tic/toc amplitude difference (°)"), 1, GROUP_AMPLITUDE, 0,
		60, 60, 100, 1},
	{"amp_onset_gap", N_("Silence after an isolated onset sound (ms)"), 1, GROUP_AMPLITUDE, 1,
		1, 0.2, 5, 0.1},
	/* xgettext:no-c-format */
	{"amp_onset_burst", N_("Shortest lift-pulse onset sound (% of shortest lift)"), 1,
		GROUP_AMPLITUDE, 0, 40, 0, 80, 5},
	{"period_limit", N_("Maximum period multiplier"), 0, GROUP_PERIOD, 2, 1.2, 1.1, 1.3, 0.01},
	{"period_sigma", N_("Period instability fraction"), 0, GROUP_PERIOD, 5, 0.0001, 0.00005,
		0.00015, 0.00001},
	{"cal_count", N_("Observation count"), 0, GROUP_CALIBRATION, 0, 900, 300, 3600, 10},
	{"cal_edge", N_("Calibration edge threshold (%)"), 0, GROUP_CALIBRATION, 0, 5, 3, 10, 1},
	{"cal_interval", N_("Minimum observation interval (s)"), 0, GROUP_CALIBRATION, 1, 0.9, 0.5,
		2, 0.1},
	{"cal_precision", N_("Fit acceptance precision (s/day)"), 0, GROUP_CALIBRATION, 1, 0.1, 0.1,
		0.5, 0.1},
	{"cal_lock_low", N_("Lower position in folded second (%)"), 1, GROUP_CALIBRATION, 0, 40, 35,
		45, 1},
	{"cal_lock_high", N_("Upper position in folded second (%)"), 1, GROUP_CALIBRATION, 0, 60,
		55, 65, 1}};

double algorithm_parameters[ALG_COUNT];

int algorithm_parameter_editable(int i)
{
	return i != ALG_TAPER && i != ALG_LOBES && i != ALG_AMP_STEP && i != ALG_PERIOD_LIMIT &&
		i != ALG_PERIOD_SIGMA;
}

int algorithm_parameter_noise(int i)
{
	return i == ALG_NOISE_WINDOW || i == ALG_NOISE_SEGMENT || i == ALG_NOISE_THRESHOLD;
}

int algorithm_windows_valid(const double *values)
{
	static const int rates[] = SAMPLE_RATES;
	for(int i = 0; rates[i]; i++) {
		int rate = rates[i];
		int window = (int)(rate * values[ALG_NOISE_WINDOW] / 1000);
		int segment = (int)(rate * values[ALG_NOISE_SEGMENT] / 1000);
		int shortest_block = rate * (1 << FIRST_STEP);
		if(window < 1 || segment < 1 || window + segment > shortest_block + 1) return 0;
		/* Light mode has half the sample rate; use the shortest nominal cycle. */
		rate /= 2;
		int period = (int)floor(7200.0 * rate / MAX_BPH);
		int beat_search = (int)(rate * values[ALG_BE_SEARCH] / 1000);
		int tic_window = MAX(1, (int)(rate * values[ALG_TIC_SMOOTH] / 1000));
		int amp_window = MAX(1, (int)(rate * values[ALG_AMP_SMOOTH] / 1000));
		int cal_low = (int)(rate * values[ALG_CAL_LOCK_LOW] / 100);
		int cal_high = (int)(rate * values[ALG_CAL_LOCK_HIGH] / 100);
		if(period / 2 - beat_search <= 0 ||
			period - (period / 2 + beat_search) <= tic_window || amp_window >= period ||
			cal_low <= rate / 4 || cal_high >= rate * 3 / 4 || cal_low >= cal_high)
			return 0;
	}
	return 1;
}

int algorithm_settings_custom(int light)
{
	for(int i = 0; i < ALG_COUNT; i++) {
		if(algorithm_parameter_info[i].group == GROUP_CALIBRATION ||
			(light && algorithm_parameter_noise(i)))
			continue;
		if(algorithm_parameters[i] != algorithm_parameter_info[i].initial) return 1;
	}
	return 0;
}

void algorithm_settings_load(struct main_window *w)
{
	for(int i = 0; i < ALG_COUNT; i++) {
		const struct algorithm_parameter_info *p = &algorithm_parameter_info[i];
		algorithm_parameters[i] = p->initial;
		if(!g_key_file_has_key(w->config_file, "algorithm", p->key, NULL)) continue;
		GError *err = NULL;
		double value = g_key_file_get_double(w->config_file, "algorithm", p->key, &err);
		if(err || !isfinite(value) || value < p->min || value > p->max ||
			(p->digits == 0 && value != floor(value))) {
			error(_("Invalid algorithm setting: %s. Using its default."), p->key);
			g_clear_error(&err);
		} else
			algorithm_parameters[i] = value;
	}
	if(!algorithm_windows_valid(algorithm_parameters)) {
		error(_("Algorithm window settings are incompatible with supported sample rates. Using defaults for the affected windows."));
		int indices[] = {ALG_NOISE_WINDOW, ALG_NOISE_SEGMENT, ALG_BE_SEARCH, ALG_TIC_SMOOTH,
			ALG_AMP_SMOOTH, ALG_AMP_SMOOTH_STRENGTH, ALG_CAL_LOCK_LOW,
			ALG_CAL_LOCK_HIGH};
		for(unsigned i = 0; i < G_N_ELEMENTS(indices); i++)
			algorithm_parameters[indices[i]] = algorithm_parameter_info[indices[i]].initial;
	}
}

void algorithm_settings_prune_defaults(GKeyFile *config)
{
	for(int i = 0; i < ALG_COUNT; i++) {
		GError *err = NULL;
		double value = g_key_file_get_double(
			config, "algorithm", algorithm_parameter_info[i].key, &err);
		if(!err && isfinite(value) && value == algorithm_parameter_info[i].initial)
			g_key_file_remove_key(
				config, "algorithm", algorithm_parameter_info[i].key, NULL);
		g_clear_error(&err);
	}
}

void algorithm_settings_set_values(
	GKeyFile *config, const double *values, const gboolean *calibration_edits)
{
	for(int i = 0; i < ALG_COUNT; i++) {
		if(!algorithm_parameter_editable(i) ||
			(i >= ALG_CAL_COUNT && !calibration_edits[i]))
			continue;
		if(values[i] == algorithm_parameter_info[i].initial)
			g_key_file_remove_key(
				config, "algorithm", algorithm_parameter_info[i].key, NULL);
		else
			g_key_file_set_double(
				config, "algorithm", algorithm_parameter_info[i].key, values[i]);
	}
	algorithm_settings_prune_defaults(config);
}

int algorithm_settings_save(struct main_window *w, const double *values,
	const gboolean *calibration_edits, int light, int *changed)
{
	*changed = light != w->is_light;
	if(!algorithm_windows_valid(values)) {
		error(_("Algorithm window settings are incompatible with supported sample rates."));
		return 0;
	}
	for(int i = 0; i < ALG_COUNT; i++) {
		if(values[i] != algorithm_parameters[i]) *changed = 1;
	}
	gsize length;
	char *data = g_key_file_to_data(w->config_file, &length, NULL);
	GError *err = NULL;
	GKeyFile *staged = g_key_file_new();
	gboolean ok = g_key_file_load_from_data(staged, data, length,
		G_KEY_FILE_KEEP_COMMENTS | G_KEY_FILE_KEEP_TRANSLATIONS, &err);
	g_free(data);
	if(!ok) {
		error(_("Could not save algorithm settings: %s"), err->message);
		g_error_free(err);
		g_key_file_free(staged);
		return 0;
	}
	algorithm_settings_set_values(staged, values, calibration_edits);
	g_key_file_set_integer(staged, "tg", "light_algorithm", light);
	data = g_key_file_to_data(staged, &length, NULL);
	ok = g_file_set_contents(w->config_file_name, data, length, &err);
	g_free(data);
	if(!ok) {
		error(_("Could not save algorithm settings: %s"), err->message);
		g_error_free(err);
		g_key_file_free(staged);
	} else {
		g_key_file_free(w->config_file);
		w->config_file = staged;
	}
	return ok;
}
