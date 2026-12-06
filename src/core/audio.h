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

/* audio.c: audio input (PortAudio or a recording) and the analysis cycles */

#ifndef TG_EXPERT_AUDIO_H_INCLUDED
#define TG_EXPERT_AUDIO_H_INCLUDED

#include <stdbool.h>
#include <stdint.h>
#include <glib.h>

#include "algo.h"

struct processing_data {
	struct processing_buffers *buffers;
	uint64_t last_tic; // last tic of the latest cycle that found one
	uint64_t last_toc;
	double last_period;
	uint64_t reading_last_tic; // the same, of the Trend readings only (computer.c)
	uint64_t reading_last_toc;
	double reading_last_period;
	int is_light;
};

int start_portaudio(int *nominal_sample_rate, double *real_sample_rate);
int terminate_portaudio();
void set_audio_errors_quiet(int quiet);
int list_audio_input_devices(int **devices, char ***names, int *count, int *default_device);
void free_audio_input_devices(int *devices, char **names, int count);
int list_audio_apis(int **types, char ***names, int *count, int *current_type);
void free_audio_apis(int *types, char **names, int count);
void set_audio_api(int type);
int get_audio_api(void);
const char *get_audio_api_name(void);
int get_default_audio_input_device(void);
int list_audio_output_devices(int **devices, char ***names, int *count, int *default_device);
void free_audio_output_devices(int *devices, char **names, int count);
void set_audio_output_device_name(const char *name);
const char *get_audio_output_device_name(void);
int get_audio_output_device(void);
void set_audio_output_device(int device);
int start_audio_monitor(int device, double volume, char **error_message);
void pause_audio_monitor(void);
void stop_audio_monitor(void);
int audio_monitor_status(void);
void set_audio_monitor_volume(double volume);
void set_audio_input_device_name(const char *name);
const char *get_audio_input_device_name(void);
int list_supported_sample_rates(int device, int *rates, int max);
int sample_rate_valid(int rate);
void set_audio_input_device(int device);
int get_audio_input_device(void);
void set_audio_sample_rate(int sample_rate);
int get_audio_sample_rate(void);
float get_audio_level(void);
uint64_t get_timestamp(int light);
uint64_t get_timestamp_clock(int light, gint64 *clock_us);
/* end: analysis timestamp at which the analysed audio ends, 0 for the latest */
int analyze_pa_data(
	struct processing_data *pd, int bph, double la, uint64_t events_from, uint64_t end);
int analyze_pa_data_cal(struct processing_data *pd, struct calibration_data *cd);
void set_audio_light(bool light);
int start_audio_file_input(int sample_rate);
int audio_file_input_active(void);
void audio_set_console_mode(void); // tg-expert-cli: no PortAudio, no progress messages
int audio_console_mode(void);
void audio_push_frames(const float *samples, unsigned long frames, int listen);

enum audio_input_status {
	AUDIO_STATUS_UNAVAILABLE = -1,
	AUDIO_STATUS_NO_INPUT,
	AUDIO_STATUS_BPH_UNKNOWN,
	AUDIO_STATUS_BPH_UNCONFIRMED,
	AUDIO_STATUS_OK
};

#endif
