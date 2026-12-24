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
	struct processing_buffers tracker; // the latest audio, between two analyses (track_pa_data)
	uint64_t last_tic;		   // last tic of the latest cycle that found one
	uint64_t last_toc;
	double last_period;
	uint64_t reading_last_tic; // the same, of the Trend readings only (computer.c)
	uint64_t reading_last_toc;
	double reading_last_period;
	int is_light;
};

/**
 * @brief Initialize PortAudio and open the selected input stream.
 * @param nominal_sample_rate Receives the nominal sample rate in Hz.
 * @param real_sample_rate Receives the stream sample rate in Hz.
 * @return Zero on success, nonzero on failure.
 */
int start_portaudio(int *nominal_sample_rate, double *real_sample_rate);
/**
 * @brief Stop audio streams and terminate PortAudio.
 * @return Zero on success, nonzero on failure.
 */
int terminate_portaudio();
/**
 * @brief Control reporting of audio errors.
 * @param quiet Nonzero to suppress audio error messages.
 */
void set_audio_errors_quiet(int quiet);
/**
 * @brief Enumerate input devices for the current host API.
 * @param devices Receives allocated device identifiers.
 * @param names Receives allocated device names.
 * @param count Receives the number of devices.
 * @param default_device Receives the default device identifier.
 * @return Zero on success, nonzero on failure; free arrays with free_audio_input_devices().
 */
int list_audio_input_devices(int **devices, char ***names, int *count, int *default_device);
/**
 * @brief Release an input device list.
 * @param devices Device identifiers.
 * @param names Device names.
 * @param count Number of entries.
 */
void free_audio_input_devices(int *devices, char **names, int count);
/**
 * @brief Enumerate available PortAudio host APIs.
 * @param types Receives allocated API type identifiers.
 * @param names Receives allocated API names.
 * @param count Receives the number of APIs.
 * @param current_type Receives the current API type.
 * @return Zero on success, nonzero on failure; free arrays with free_audio_apis().
 */
int list_audio_apis(int **types, char ***names, int *count, int *current_type);
/**
 * @brief Release a host API list.
 * @param types API type identifiers.
 * @param names API names.
 * @param count Number of entries.
 */
void free_audio_apis(int *types, char **names, int count);
/**
 * @brief Select the host API for the next audio start.
 * @param type PortAudio host API type, or AUDIO_API_DEFAULT.
 */
void set_audio_api(int type);
/**
 * @brief Get the active host API.
 * @return PortAudio host API type, or AUDIO_API_DEFAULT if unknown.
 */
int get_audio_api(void);
/**
 * @brief Get the active host API's name.
 * @return Borrowed name, or NULL if unavailable.
 */
const char *get_audio_api_name(void);
/**
 * @brief Get the current host API's default input device.
 * @return Device identifier, or AUDIO_DEVICE_DEFAULT if unavailable.
 */
int get_default_audio_input_device(void);
/**
 * @brief Enumerate output devices for the current host API.
 * @param devices Receives allocated device identifiers.
 * @param names Receives allocated device names.
 * @param count Receives the number of devices.
 * @param default_device Receives the default device identifier.
 * @return Zero on success, nonzero on failure; free arrays with free_audio_output_devices().
 */
int list_audio_output_devices(int **devices, char ***names, int *count, int *default_device);
/**
 * @brief Release an output device list.
 * @param devices Device identifiers.
 * @param names Device names.
 * @param count Number of entries.
 */
void free_audio_output_devices(int *devices, char **names, int count);
/**
 * @brief Remember an output device by name.
 * @param name Device name, or NULL to clear the preference.
 */
void set_audio_output_device_name(const char *name);
/**
 * @brief Get the preferred output device name.
 * @return Borrowed name, or NULL if none is set.
 */
const char *get_audio_output_device_name(void);
/**
 * @brief Resolve the preferred output device or the default.
 * @return Device identifier, or AUDIO_DEVICE_DEFAULT if unavailable.
 */
int get_audio_output_device(void);
/**
 * @brief Select an output device for monitoring.
 * @param device PortAudio device identifier.
 */
void set_audio_output_device(int device);
/**
 * @brief Start monitoring the audio input on an output device.
 * @param device PortAudio output device identifier.
 * @param volume Monitor volume.
 * @param error_message Optional output for an allocated error; free with g_free().
 * @return Zero on success, nonzero on failure.
 */
int start_audio_monitor(int device, double volume, char **error_message);
/**
 * @brief Fade monitoring to silence while keeping its stream open.
 */
void pause_audio_monitor(void);
/**
 * @brief Stop and close the monitoring stream.
 */
void stop_audio_monitor(void);
/**
 * @brief Check the monitoring stream.
 * @return 1 if active, 0 if inactive, or -1 on failure.
 */
int audio_monitor_status(void);
/**
 * @brief Set the monitoring volume.
 * @param volume Desired volume, clamped to the supported range.
 */
void set_audio_monitor_volume(double volume);
/**
 * @brief Remember an input device name for the next start.
 * @param name Device name, or NULL to clear the preference.
 */
void set_audio_input_device_name(const char *name);
/**
 * @brief Get the name of the open input device.
 * @return Borrowed name, or NULL if no stream is open.
 */
const char *get_audio_input_device_name(void);
/**
 * @brief List supported candidate sample rates for an input device.
 * @param device PortAudio device identifier.
 * @param rates Buffer for supported rates in Hz.
 * @param max Capacity of rates.
 * @return Number of rates written.
 */
int list_supported_sample_rates(int device, int *rates, int max);
/**
 * @brief Check whether a rate is among the supported candidates.
 * @param rate Sample rate in Hz.
 * @return Nonzero if valid.
 */
int sample_rate_valid(int rate);
/**
 * @brief Select an input device for the next audio start.
 * @param device PortAudio device identifier, or AUDIO_DEVICE_DEFAULT.
 */
void set_audio_input_device(int device);
/**
 * @brief Get the selected input device.
 * @return Device identifier, or AUDIO_DEVICE_DEFAULT.
 */
int get_audio_input_device(void);
/**
 * @brief Set the requested input sample rate.
 * @param sample_rate Rate in Hz, or AUDIO_SAMPLE_RATE_AUTOMATIC.
 */
void set_audio_sample_rate(int sample_rate);
/**
 * @brief Get the requested input sample rate.
 * @return Rate in Hz, or AUDIO_SAMPLE_RATE_AUTOMATIC.
 */
int get_audio_sample_rate(void);
/**
 * @brief Get the latest input level.
 * @return Input level.
 */
float get_audio_level(void);

/* A sample at or above this, in absolute value, is taken as clipped: the converter
 * gives no more than full scale, and some stop just under it */
#define AUDIO_CLIP_LEVEL 0.999f

/**
 * @brief The largest sample and the clipped samples since the last call. Both are
 *        set back to 0, so that each call sees what came since the one before.
 * @param peak Receives the largest absolute sample, 1.0 being full scale (0 dBFS).
 * @param clips Receives how many samples reached AUDIO_CLIP_LEVEL.
 */
void get_audio_peak(float *peak, unsigned *clips);
/**
 * @brief Get the analysis sample timestamp.
 * @param light Nonzero for the half-rate light algorithm.
 * @return Number of analysis samples written.
 */
uint64_t get_timestamp(int light);
/**
 * @brief Get the sample timestamp and signal clock together.
 * @param light Nonzero for the half-rate light algorithm.
 * @param clock_us Receives the audio-clock time in microseconds.
 * @return Number of analysis samples written.
 */
uint64_t get_timestamp_clock(int light, gint64 *clock_us);
/* end: analysis timestamp at which the analysed audio ends, 0 for the latest */
/**
 * @brief Analyse buffered audio and update the processing results.
 * @param pd Processing state.
 * @param bph Expected beats per hour, or zero to guess.
 * @param la Lift angle in degrees.
 * @param events_from Earliest event timestamp to retain.
 * @param end Analysis timestamp at which audio ends, or zero for the latest.
 * @return Number of consecutive analysis steps that found a period.
 */
int analyze_pa_data(
	struct processing_data *pd, int bph, double la, uint64_t events_from, uint64_t end);
/**
 * @brief Locate the beats of the latest audio with the results of the last analysis.
 *
 * The beats are left in the tracker of pd.
 * @param pd Processing state, analysed a moment before.
 * @param step Analysis step whose results are used; it must be ready.
 * @param events_from Earliest event timestamp to retain.
 */
void track_pa_data(struct processing_data *pd, int step, uint64_t events_from);
/**
 * @brief Analyse buffered audio as a calibration signal.
 * @param pd Processing state.
 * @param cd Calibration state to update.
 * @return NSTEPS on success, otherwise the step at which the signal failed.
 */
int analyze_pa_data_cal(struct processing_data *pd, struct calibration_data *cd);
/**
 * @brief Switch between full-rate and light audio buffering.
 * @param light Whether to use light mode.
 */
void set_audio_light(bool light);
/**
 * @brief Prepare the audio input buffer for a recording.
 * @param sample_rate Recording sample rate in Hz.
 * @return Zero on success, nonzero on failure.
 */
int start_audio_file_input(int sample_rate);
/**
 * @brief Check whether audio comes from a recording.
 * @return Nonzero if recording input is active.
 */
int audio_file_input_active(void);
/**
 * @brief Select console mode: no PortAudio or progress messages.
 */
void audio_set_console_mode(void); // tg-expert-cli: no PortAudio, no progress messages
/**
 * @brief Check whether console mode is enabled.
 * @return Nonzero in console mode.
 */
int audio_console_mode(void);
/**
 * @brief Feed mono recording frames to the analysis input.
 * @param samples Input samples, or NULL for silence.
 * @param frames Number of frames.
 * @param listen Nonzero to feed the listening ring.
 */
void audio_push_frames(const float *samples, unsigned long frames, int listen);

enum audio_input_status {
	AUDIO_STATUS_UNAVAILABLE = -1,
	AUDIO_STATUS_NO_INPUT,
	AUDIO_STATUS_BPH_UNKNOWN,
	AUDIO_STATUS_BPH_UNCONFIRMED,
	AUDIO_STATUS_OK
};

#endif
