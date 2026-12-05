/*
    tg
    Copyright (C) 2015 Marcello Mamino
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

#include "tg.h"
#include "audio_buffer.h"
#include <portaudio.h>

/* The buffer of audio, the recording input and the listening ring are in
 * audio_input.c (audio_buffer.h); this file is what talks to PortAudio. */
static PaDeviceIndex selected_input_device = paNoDevice;
static int selected_api_type = AUDIO_API_DEFAULT; // PaHostApiTypeId, or AUDIO_API_DEFAULT
static int selected_sample_rate = PA_SAMPLE_RATE;
static int audio_errors_quiet = 0;
static int pa_init_count = 0;
static int stream_open = 0; // an input stream is running on selected_input_device
static PaStream *input_stream;
static char *preferred_device_name = NULL; // device to look up by name when none is selected
static PaHostApiIndex current_host_api(void);

static int supported_sample_rate(PaDeviceIndex device, int preferred)
{
	int rates[16];
	int count = list_supported_sample_rates((int)device, rates, 16);
	for(int i = 0; i < count; i++)
		if(rates[i] == preferred) return preferred;
	return count ? rates[0] : AUDIO_SAMPLE_RATE_AUTOMATIC;
}

static volatile gint monitor_shutdown;
static volatile gint monitor_failed;
static volatile gint monitor_volume;
static PaStream *monitor_stream; // retained between live-listening toggles
static PaDeviceIndex monitor_device = paNoDevice;
static char *preferred_monitor_name;
static double monitor_source_rate;
static double monitor_output_rate;
static double monitor_phase;
static double monitor_gain;
static int monitor_primed;
static int monitor_channels;

static gchar *audio_output_key(PaDeviceIndex device)
{
	const PaDeviceInfo *di = Pa_GetDeviceInfo(device);
	const PaHostApiInfo *hi = di ? Pa_GetHostApiInfo(di->hostApi) : NULL;
	if(!di || !hi) return NULL;
	return g_strdup_printf("%s | %s", hi->name ? hi->name : "", di->name ? di->name : "");
}

static PaDeviceIndex find_audio_output(const char *name)
{
	if(!name || pa_init_count <= 0) return paNoDevice;
	PaHostApiIndex api = current_host_api();
	if(api < 0) return paNoDevice;
	for(PaDeviceIndex i = 0; i < Pa_GetDeviceCount(); i++) {
		const PaDeviceInfo *di = Pa_GetDeviceInfo(i);
		if(!di || di->hostApi != api || di->maxOutputChannels <= 0) continue;
		gchar *key = audio_output_key(i);
		int matches = key && !strcmp(key, name);
		g_free(key);
		if(matches) return i;
	}
	return paNoDevice;
}

static int monitor_callback(const void *input_buffer, void *output_buffer,
	unsigned long frame_count, const PaStreamCallbackTimeInfo *time_info,
	PaStreamCallbackFlags status_flags, void *data)
{
	UNUSED(input_buffer);
	UNUSED(time_info);
	UNUSED(status_flags);
	UNUSED(data);
	float *output = output_buffer;
	if(!output) {
		g_atomic_int_set(&monitor_failed, 1);
		return paAbort;
	}

	static gint seen_generation = -1;
	static gboolean was_active;
	gint generation = g_atomic_int_get(&monitor_generation);
	gboolean active = g_atomic_int_get(&monitor_active);
	unsigned head = (unsigned)g_atomic_int_get(&monitor_head);
	unsigned tail = (unsigned)g_atomic_int_get(&monitor_tail);
	if(generation != seen_generation) {
		tail = 0;
		g_atomic_int_set(&monitor_tail, 0);
		monitor_phase = 0;
		if(active) {
			monitor_gain = 0;
			monitor_primed = 0;
		}
		seen_generation = generation;
	}
	if(active && !was_active) {
		monitor_phase = 0;
		monitor_gain = 0;
		monitor_primed = 0;
	}
	was_active = active;
	unsigned available = head - tail;
	unsigned target = (unsigned)(monitor_source_rate / 20.0);
	if(target < 2) target = 2;
	if(active && available >= target) monitor_primed = 1;

	if(!active && monitor_gain <= 0.0001) {
		memset(output, 0, frame_count * monitor_channels * sizeof(*output));
		g_atomic_int_set(&monitor_tail, (gint)tail);
		if(g_atomic_int_get(&monitor_shutdown)) {
			g_atomic_int_set(&monitor_failed, 0);
			return paComplete;
		}
		return paContinue;
	}

	/* Occupancy feedback compensates clock drift between independent devices. */
	double correction = monitor_primed ? ((double)available - target) / target * 0.0005 : 0;
	if(correction > 0.005) correction = 0.005;
	if(correction < -0.005) correction = -0.005;
	double step = monitor_output_rate > 0
		? monitor_source_rate / monitor_output_rate * (1 + correction)
		: 1;
	double volume = (double)g_atomic_int_get(&monitor_volume) / 10000;
	double ramp = monitor_output_rate > 0 ? 1 / (monitor_output_rate * 0.02) : 1;

	for(unsigned long i = 0; i < frame_count; i++) {
		float sample = 0;
		head = (unsigned)g_atomic_int_get(&monitor_head);
		available = head - tail;
		if(active && monitor_primed && available >= 2) {
			float a = monitor_ring[tail % MONITOR_RING_CAPACITY];
			float b = monitor_ring[(tail + 1) % MONITOR_RING_CAPACITY];
			if(a > 1) a = 1;
			if(a < -1) a = -1;
			if(b > 1) b = 1;
			if(b < -1) b = -1;
			sample = (float)(a + (b - a) * monitor_phase);
			monitor_phase += step;
			unsigned consumed = (unsigned)monitor_phase;
			if(consumed >= available) {
				consumed = available - 1;
				monitor_phase = 0;
			}
			if(consumed) {
				tail += consumed;
				monitor_phase -= consumed;
			}
		} else if(active) {
			monitor_primed = 0;
			monitor_phase = 0;
		}

		double target_gain = active && monitor_primed ? volume : 0;
		if(monitor_gain < target_gain) {
			monitor_gain += ramp;
			if(monitor_gain > target_gain) monitor_gain = target_gain;
		} else if(monitor_gain > target_gain) {
			monitor_gain -= ramp;
			if(monitor_gain < target_gain) monitor_gain = target_gain;
		}
		float value = (float)(sample * monitor_gain);
		for(int channel = 0; channel < monitor_channels; channel++)
			output[i * monitor_channels + channel] = value;
	}
	g_atomic_int_set(&monitor_tail, (gint)tail);

	if(!active && monitor_gain <= 0.0001 && g_atomic_int_get(&monitor_shutdown)) {
		g_atomic_int_set(&monitor_failed, 0);
		return paComplete;
	}
	return paContinue;
}

/* Report an audio error, unless the caller collects errors and reports one itself */
static void audio_error(const char *format, ...)
{
	char s[200];
	va_list args;
	va_start(args, format);
	vsnprintf(s, sizeof(s), format, args);
	va_end(args);
	if(audio_errors_quiet)
		fprintf(stderr, "%s\n", s);
	else
		error("%s", s);
}

void set_audio_errors_quiet(int quiet)
{
	audio_errors_quiet = quiet;
}

/* The host API in use: the selected one if this PortAudio build has it,
 * otherwise PortAudio's default. Requires PortAudio to be initialized. */
static PaHostApiIndex current_host_api(void)
{
	if(selected_api_type != AUDIO_API_DEFAULT) {
		PaHostApiIndex api =
			Pa_HostApiTypeIdToHostApiIndex((PaHostApiTypeId)selected_api_type);
		if(api >= 0) return api;
	}
	return Pa_GetDefaultHostApi();
}

static PaDeviceIndex default_audio_output_device(void)
{
	PaHostApiIndex api = current_host_api();
	const PaHostApiInfo *info = api >= 0 ? Pa_GetHostApiInfo(api) : NULL;
	return info ? info->defaultOutputDevice : paNoDevice;
}

static int paudio_callback(const void *input_buffer, void *output_buffer, unsigned long frame_count,
	const PaStreamCallbackTimeInfo *time_info, PaStreamCallbackFlags status_flags, void *data)
{
	UNUSED(output_buffer);
	UNUSED(time_info);
	UNUSED(status_flags);
	const struct callback_info *info = data;
	audio_input_push_frames((const float *)input_buffer, frame_count, info->channels, info->light, true);
	return 0;
}

/* Use a recording as the input: the input device is closed and the
 * analysis buffer emptied. PortAudio stays initialized, for listening and so
 * that devices can still be listed. The samples are then given by
 * audio_push_frames(). Starting a device input again with start_portaudio()
 * (after terminate_portaudio()) ends this. */
int start_audio_file_input(int sample_rate)
{
	if(sample_rate <= 0 || sample_rate > (int)MAX_SAMPLE_RATE) return 1;
	if(audio_input_init()) {
		audio_error(_("Failed to setup audio mutex"));
		return 1;
	}
	if(input_stream) {
		PaError err = Pa_StopStream(input_stream);
		if(err != paNoError && err != paStreamIsStopped)
			debug("Audio input: stop failed: %s\n", Pa_GetErrorText(err));
		err = Pa_CloseStream(input_stream);
		if(err != paNoError) debug("Audio input: close failed: %s\n", Pa_GetErrorText(err));
		input_stream = NULL;
	}
	stream_open = 0;
	if(pa_init_count <= 0 && !portaudio_disabled) {
		PaError err = Pa_Initialize();
		if(err == paNoError)
			pa_init_count++;
		else
			fprintf(stderr,
				"Audio: PortAudio not available, recordings cannot be heard: %s\n",
				Pa_GetErrorText(err));
	}

	monitor_source_rate = sample_rate;
	audio_input_use_recording();
	if(!portaudio_disabled) fprintf(stderr, "Audio input: recording, %d Hz\n", sample_rate);
	return 0;
}

int start_portaudio(int *nominal_sample_rate, double *real_sample_rate)
{
	PaStream *stream = NULL;
	int automatic_rate = selected_sample_rate == AUDIO_SAMPLE_RATE_AUTOMATIC;
	int stream_rate = selected_sample_rate;

	if(audio_input_init()) {
		audio_error(_("Failed to setup audio mutex"));
		return 1;
	}

	PaError err = Pa_Initialize();
	if(err != paNoError) goto error;
	pa_init_count++;

#ifdef DEBUG
	if(testing) {
		if(automatic_rate) {
			stream_rate = (int)PA_SAMPLE_RATE;
			selected_sample_rate = stream_rate;
		}
		*nominal_sample_rate = stream_rate;
		*real_sample_rate = stream_rate;
		goto end;
	}
#endif

	PaHostApiIndex api = current_host_api();
	const PaHostApiInfo *api_info = api >= 0 ? Pa_GetHostApiInfo(api) : NULL;
	if(!api_info) {
		audio_error(_("No audio system available"));
		return 1;
	}
	if(selected_api_type != AUDIO_API_DEFAULT &&
		api_info->type != (PaHostApiTypeId)selected_api_type)
		fprintf(stderr, "Audio: selected audio system %d is not available, using %s\n",
			selected_api_type, api_info->name);

	/* Only devices of the current audio system are used. A device chosen
	 * explicitly does not need a default input. */
	PaDeviceIndex input_device = paNoDevice;
	if(selected_input_device != paNoDevice) {
		const PaDeviceInfo *selected_info = Pa_GetDeviceInfo(selected_input_device);
		if(selected_info && selected_info->maxInputChannels > 0 &&
			selected_info->hostApi == api)
			input_device = selected_input_device;
		else
			fprintf(stderr,
				"Audio: selected device %d is not usable with %s, falling back to default\n",
				(int)selected_input_device, api_info->name);
	}
	/* A device saved by name (at startup): device numbers change between sessions */
	if(input_device == paNoDevice && selected_input_device == paNoDevice &&
		preferred_device_name) {
		for(PaDeviceIndex i = 0; i < Pa_GetDeviceCount(); i++) {
			const PaDeviceInfo *di = Pa_GetDeviceInfo(i);
			if(di && di->hostApi == api && di->maxInputChannels > 0 && di->name &&
				!strcmp(di->name, preferred_device_name)) {
				input_device = i;
				break;
			}
		}
		if(input_device == paNoDevice)
			fprintf(stderr,
				"Audio: saved input '%s' not found in %s, using the default input\n",
				preferred_device_name, api_info->name);
	}
	if(input_device == paNoDevice) {
		input_device = api_info->defaultInputDevice;
		if(input_device == paNoDevice) {
			audio_error(
				_("No default audio input device found for %s"), api_info->name);
			return 1;
		}
	}

	const PaDeviceInfo *input_info = Pa_GetDeviceInfo(input_device);
	if(!input_info) {
		audio_error(_("Unable to query selected audio input device"));
		return 1;
	}
	if(automatic_rate) {
		stream_rate = supported_sample_rate(input_device, (int)PA_SAMPLE_RATE);
		if(stream_rate == AUDIO_SAMPLE_RATE_AUTOMATIC) {
			audio_error(_("Selected audio input has no supported sample rate"));
			return 1;
		}
	}

	long channels = input_info->maxInputChannels;
	if(channels == 0) {
		audio_error(_("Selected audio device has no input channels"));
		return 1;
	}
	if(channels > 2) channels = 2;
	audio_input_info.channels = channels;
	audio_input_info.light = false;

	PaStreamParameters input_parameters;
	input_parameters.device = input_device;
	input_parameters.channelCount = (int)channels;
	input_parameters.sampleFormat = paFloat32;
	input_parameters.suggestedLatency = input_info->defaultLowInputLatency;
	input_parameters.hostApiSpecificStreamInfo = NULL;

	err = Pa_OpenStream(&stream, &input_parameters, NULL, stream_rate,
		paFramesPerBufferUnspecified, paNoFlag, paudio_callback, &audio_input_info);
	if(err != paNoError) {
		if(stream) {
			PaError close_err = Pa_CloseStream(stream);
			if(close_err != paNoError)
				debug("Audio input: close failed: %s\n",
					Pa_GetErrorText(close_err));
			stream = NULL;
		}
		/* If opening the chosen device failed, try to find a fallback:
		 * - On Linux with JACK running, the ALSA device may be locked;
		 *   scan for a JACK host API device and retry.
		 * - On macOS, CoreAudio may fail if permissions aren't granted;
		 *   surface a specific diagnostic and fall through to the error. */
		const PaDeviceInfo *failed_info = Pa_GetDeviceInfo(input_device);
		PaHostApiIndex failed_host = failed_info ? failed_info->hostApi : -1;
		const PaHostApiInfo *failed_api =
			(failed_host >= 0) ? Pa_GetHostApiInfo(failed_host) : NULL;
		const char *failed_api_name = failed_api ? failed_api->name : "unknown";

		fprintf(stderr, "Audio: could not open '%s' [%s] at %d Hz: %s\n",
			failed_info && failed_info->name ? failed_info->name : "unknown device",
			failed_api_name, stream_rate, Pa_GetErrorText(err));

		/* Try JACK fallback if ALSA device failed */
		PaHostApiIndex jack_api = Pa_HostApiTypeIdToHostApiIndex(paJACK);
		/* Only when no audio system was chosen explicitly: the device list
		 * shows a single audio system, and JACK would be outside it. */
		if(jack_api >= 0 && failed_api && failed_api->type == paALSA &&
			selected_api_type == AUDIO_API_DEFAULT) {
			const PaHostApiInfo *jack_info = Pa_GetHostApiInfo(jack_api);
			if(jack_info && jack_info->defaultInputDevice != paNoDevice) {
				PaDeviceIndex jack_device = jack_info->defaultInputDevice;
				const PaDeviceInfo *jdi = Pa_GetDeviceInfo(jack_device);
				if(jdi && jdi->maxInputChannels > 0) {
					int jack_rate = automatic_rate
						? supported_sample_rate(
							  jack_device, (int)PA_SAMPLE_RATE)
						: stream_rate;
					if(jack_rate == AUDIO_SAMPLE_RATE_AUTOMATIC) {
						fprintf(stderr,
							"Audio: JACK fallback has no supported sample rate\n");
					} else {
						debug("ALSA device failed; retrying with JACK device %d\n",
							(int)jack_device);
						long jchannels = jdi->maxInputChannels > 2
							? 2
							: jdi->maxInputChannels;
						audio_input_info.channels = (int)jchannels;
						PaStreamParameters jp;
						jp.device = jack_device;
						jp.channelCount = (int)jchannels;
						jp.sampleFormat = paFloat32;
						jp.suggestedLatency = jdi->defaultLowInputLatency;
						jp.hostApiSpecificStreamInfo = NULL;
						PaError jerr = Pa_OpenStream(&stream, &jp, NULL,
							jack_rate, paFramesPerBufferUnspecified,
							paNoFlag, paudio_callback, &audio_input_info);
						if(jerr == paNoError) {
							input_device = jack_device;
							stream_rate = jack_rate;
							err = paNoError;
						} else {
							fprintf(stderr,
								"Audio: JACK fallback also failed: %s\n",
								Pa_GetErrorText(jerr));
							/* Restore audio_input_info.channels for the primary error path */
							audio_input_info.channels = (int)channels;
						}
					}
				}
			}
		}

		if(err != paNoError) {
			/* Emit platform-specific hint before the generic error */
			if(failed_api && failed_api->type == paALSA)
				audio_error(_(
					"Audio device is busy. If JACK (jackd/PipeWire-JACK) is running, "
					"try selecting JACK in the audio settings or stop JACK first."));
#ifdef __APPLE__
			if(failed_api && failed_api->type == paCoreAudio)
				audio_error(_(
					"Could not open audio input on macOS. Check System Settings > "
					"Privacy & Security > Microphone and allow access for this application."));
#endif
			goto error;
		}
	}

	err = Pa_StartStream(stream);
	if(err != paNoError) goto error;

	const int used_channels = audio_input_info.channels;
	const PaStreamInfo *info = Pa_GetStreamInfo(stream);
	selected_sample_rate = stream_rate;
	*nominal_sample_rate = stream_rate;
	*real_sample_rate = info->sampleRate;
	monitor_source_rate = info->sampleRate;
	selected_input_device = input_device;
	input_stream = stream;
	stream_open = 1;
	{
		const PaDeviceInfo *di = Pa_GetDeviceInfo(input_device);
		const PaHostApiInfo *hi = di ? Pa_GetHostApiInfo(di->hostApi) : NULL;
		fprintf(stderr, "Audio input: %s [%s], %d Hz, %d channel%s\n",
			di && di->name ? di->name : "unknown device",
			hi && hi->name ? hi->name : "unknown API", stream_rate, used_channels,
			used_channels > 1 ? "s" : "");
	}
#ifdef DEBUG
end:
#endif
	debug("sample rate: nominal = %d real = %f\n", *nominal_sample_rate, *real_sample_rate);

	return 0;

error:
	if(stream) {
		PaError close_err = Pa_CloseStream(stream);
		if(close_err != paNoError)
			debug("Audio input: close failed: %s\n", Pa_GetErrorText(close_err));
	}
	audio_error(_("Error opening audio input: %s"), Pa_GetErrorText(err));
	return 1;
}

int list_audio_input_devices(int **devices, char ***names, int *count, int *default_device)
{
	if(!devices || !names || !count || !default_device) return 1;

	*devices = NULL;
	*names = NULL;
	*count = 0;
	PaHostApiIndex api = current_host_api();
	const PaHostApiInfo *api_info = api >= 0 ? Pa_GetHostApiInfo(api) : NULL;
	if(!api_info) return 1;
	*default_device = (int)api_info->defaultInputDevice;

	int ndevices = Pa_GetDeviceCount();
	if(ndevices < 0) return 1;

	int *devs = malloc(ndevices * sizeof(*devs));
	char **dev_names = malloc(ndevices * sizeof(*dev_names));
	if(!devs || !dev_names) {
		free(devs);
		free(dev_names);
		return 1;
	}

	int used = 0;
	for(int i = 0; i < ndevices; i++) {
		const PaDeviceInfo *di = Pa_GetDeviceInfo((PaDeviceIndex)i);
		if(!di || di->maxInputChannels <= 0 || di->hostApi != api) continue;

		devs[used] = i;
		dev_names[used] = strdup(di->name ? di->name : _("Unknown device"));
		if(!dev_names[used]) {
			for(int j = 0; j < used; j++)
				free(dev_names[j]);
			free(devs);
			free(dev_names);
			return 1;
		}
		used++;
	}

	if(!used) {
		free(devs);
		free(dev_names);
		return 1;
	}

	*devices = devs;
	*names = dev_names;
	*count = used;
	return 0;
}

void free_audio_input_devices(int *devices, char **names, int count)
{
	for(int i = 0; i < count; i++)
		free(names[i]);
	free(names);
	free(devices);
}

int list_audio_output_devices(int **devices, char ***names, int *count, int *default_device)
{
	if(!devices || !names || !count || !default_device) return 1;
	*devices = NULL;
	*names = NULL;
	*count = 0;
	*default_device = paNoDevice;
	int ndevices = pa_init_count > 0 ? Pa_GetDeviceCount() : 0;
	if(ndevices < 0) return 1;
	/* Keep output choices on the same host API as the selected input system. */
	PaHostApiIndex api = current_host_api();
	const PaHostApiInfo *api_info = api >= 0 ? Pa_GetHostApiInfo(api) : NULL;
	if(!api_info) return 1;
	*default_device = (int)api_info->defaultOutputDevice;
	int *devs = malloc(ndevices * sizeof(*devs));
	char **dev_names = malloc(ndevices * sizeof(*dev_names));
	if(!devs || !dev_names) {
		free(devs);
		free(dev_names);
		return 1;
	}

	int used = 0;
	for(PaDeviceIndex i = 0; i < ndevices; i++) {
		const PaDeviceInfo *di = Pa_GetDeviceInfo(i);
		if(!di || di->hostApi != api || di->maxOutputChannels <= 0) continue;
		devs[used] = i;
		dev_names[used] = g_strdup(di->name ? di->name : _("Unknown device"));
		if(!dev_names[used]) {
			for(int j = 0; j < used; j++)
				g_free(dev_names[j]);
			free(devs);
			free(dev_names);
			return 1;
		}
		used++;
	}
	if(!used) {
		free(devs);
		free(dev_names);
		return 1;
	}
	*devices = devs;
	*names = dev_names;
	*count = used;
	return 0;
}

void free_audio_output_devices(int *devices, char **names, int count)
{
	for(int i = 0; i < count; i++)
		g_free(names[i]);
	free(names);
	free(devices);
}

void set_audio_output_device_name(const char *name)
{
	g_free(preferred_monitor_name);
	preferred_monitor_name = name && *name ? g_strdup(name) : NULL;
}

const char *get_audio_output_device_name(void)
{
	return preferred_monitor_name;
}

int get_audio_output_device(void)
{
	if(pa_init_count <= 0) return AUDIO_DEVICE_DEFAULT;
	PaDeviceIndex device =
		preferred_monitor_name ? find_audio_output(preferred_monitor_name) : paNoDevice;
	if(device != paNoDevice) return (int)device;
	device = default_audio_output_device();
	return device == paNoDevice ? AUDIO_DEVICE_DEFAULT : (int)device;
}

static void reset_audio_monitor(double volume)
{
	g_atomic_int_set(&monitor_active, 0);
	g_atomic_int_set(&monitor_shutdown, 0);
	g_atomic_int_inc(&monitor_generation);
	pthread_mutex_lock(&audio_mutex);
	g_atomic_int_set(&monitor_head, 0);
	g_atomic_int_set(&monitor_tail, 0);
	pthread_mutex_unlock(&audio_mutex);
	g_atomic_int_set(&monitor_volume, (gint)(fmax(0, fmin(volume, 0.5)) * 10000));
	g_atomic_int_set(&monitor_failed, 0);
	g_atomic_int_set(&monitor_active, 1);
}

void set_audio_output_device(int device)
{
	if(pa_init_count <= 0 || device < 0 || device >= Pa_GetDeviceCount()) return;
	const PaDeviceInfo *di = Pa_GetDeviceInfo((PaDeviceIndex)device);
	if(!di || di->hostApi != current_host_api() || di->maxOutputChannels <= 0) return;
	gchar *name = audio_output_key((PaDeviceIndex)device);
	set_audio_output_device_name(name);
	g_free(name);
}

int start_audio_monitor(int device, double volume, char **error_message)
{
	if(error_message) *error_message = NULL;
	if(pa_init_count <= 0 || (!stream_open && !file_input) || device < 0 ||
		device >= Pa_GetDeviceCount()) {
		if(error_message)
			*error_message = g_strdup(_(
				"Live listening requires an active input and a selected output device."));
		return 1;
	}
	const PaDeviceInfo *di = Pa_GetDeviceInfo((PaDeviceIndex)device);
	if(!di || di->hostApi != current_host_api() || di->maxOutputChannels <= 0) {
		if(error_message)
			*error_message = g_strdup(_("The selected audio output is unavailable."));
		return 1;
	}

	/* Keep the output stream active and silent between listening toggles. */
	if(monitor_stream && monitor_device == device && !g_atomic_int_get(&monitor_failed)) {
		int active = Pa_IsStreamActive(monitor_stream);
		if(active == 1) {
			reset_audio_monitor(volume);
			return 0;
		}
	}
	if(monitor_stream) stop_audio_monitor();

	PaStreamParameters output;
	output.device = (PaDeviceIndex)device;
	monitor_channels = di->maxOutputChannels > 2 ? 2 : di->maxOutputChannels;
	output.channelCount = monitor_channels;
	output.sampleFormat = paFloat32;
	output.suggestedLatency = di->defaultHighOutputLatency;
	output.hostApiSpecificStreamInfo = NULL;

	double rates[] = {di->defaultSampleRate, 48000, 44100, 32000, 22050};
	double output_rate = 0;
	for(unsigned i = 0; i < sizeof(rates) / sizeof(rates[0]); i++) {
		double rate = rates[i];
		if(rate <= 0 || (i && rate == rates[0])) continue;
		if(Pa_IsFormatSupported(NULL, &output, rate) == paFormatIsSupported) {
			output_rate = rate;
			break;
		}
	}
	if(output_rate <= 0) {
		if(error_message)
			*error_message = g_strdup(_(
				"The selected audio output does not support a usable sample rate."));
		return 1;
	}

	PaStream *stream = NULL;
	PaError err = Pa_OpenStream(&stream, NULL, &output, output_rate,
		paFramesPerBufferUnspecified, paNoFlag, monitor_callback, NULL);
	if(err == paNoError) {
		monitor_output_rate = output_rate;
		monitor_phase = 0;
		monitor_gain = 0;
		monitor_primed = 0;
		reset_audio_monitor(volume);
		err = Pa_StartStream(stream);
	}
	if(err != paNoError) {
		g_atomic_int_set(&monitor_active, 0);
		if(stream) Pa_CloseStream(stream);
		if(error_message)
			*error_message = g_strdup_printf(
				_("Could not start live listening: %s"), Pa_GetErrorText(err));
		return 1;
	}
	monitor_stream = stream;
	monitor_device = (PaDeviceIndex)device;
	return 0;
}

void pause_audio_monitor(void)
{
	/* Fade to silence but keep the stream active for the next toggle. */
	g_atomic_int_set(&monitor_active, 0);
	g_atomic_int_inc(&monitor_generation);
}

void stop_audio_monitor(void)
{
	g_atomic_int_set(&monitor_active, 0);
	g_atomic_int_set(&monitor_shutdown, 1);
	g_atomic_int_inc(&monitor_generation);
	if(monitor_stream) {
		PaError err = Pa_StopStream(monitor_stream);
		if(err != paNoError && err != paStreamIsStopped)
			debug("Audio monitor: stop failed: %s\n", Pa_GetErrorText(err));
		err = Pa_CloseStream(monitor_stream);
		if(err != paNoError)
			debug("Audio monitor: close failed: %s\n", Pa_GetErrorText(err));
		monitor_stream = NULL;
		monitor_device = paNoDevice;
	}
	if(audio_mutex_initialized) {
		pthread_mutex_lock(&audio_mutex);
		unsigned head = (unsigned)g_atomic_int_get(&monitor_head);
		g_atomic_int_set(&monitor_tail, (gint)head);
		pthread_mutex_unlock(&audio_mutex);
	}
	g_atomic_int_set(&monitor_failed, 0);
	monitor_primed = 0;
	monitor_phase = 0;
	monitor_gain = 0;
	g_atomic_int_set(&monitor_shutdown, 0);
}

int audio_monitor_status(void)
{
	if(!monitor_stream) return 0;
	if(g_atomic_int_get(&monitor_failed)) return -1;
	PaError active = Pa_IsStreamActive(monitor_stream);
	if(active == 1) return 1;
	return active < 0 ? -1 : 0;
}

void set_audio_monitor_volume(double volume)
{
	if(!isfinite(volume)) volume = 0.15;
	g_atomic_int_set(&monitor_volume, (gint)(fmax(0, fmin(volume, 0.5)) * 10000));
}

int list_audio_apis(int **types, char ***names, int *count, int *current_type)
{
	if(!types || !names || !count || !current_type) return 1;

	*types = NULL;
	*names = NULL;
	*count = 0;

	int napis = Pa_GetHostApiCount();
	PaHostApiIndex current = current_host_api();
	if(napis <= 0 || current < 0) return 1;

	int *t = malloc(napis * sizeof(*t));
	char **n = malloc(napis * sizeof(*n));
	if(!t || !n) {
		free(t);
		free(n);
		return 1;
	}

	int used = 0;
	for(int i = 0; i < napis; i++) {
		const PaHostApiInfo *hi = Pa_GetHostApiInfo((PaHostApiIndex)i);
		if(!hi) continue;
		t[used] = (int)hi->type;
		n[used] = strdup(hi->name ? hi->name : _("Unknown audio system"));
		if(!n[used]) {
			for(int j = 0; j < used; j++)
				free(n[j]);
			free(t);
			free(n);
			return 1;
		}
		if(i == current) *current_type = (int)hi->type;
		used++;
	}

	*types = t;
	*names = n;
	*count = used;
	return 0;
}

void free_audio_apis(int *types, char **names, int count)
{
	free_audio_input_devices(types, names, count);
}

void set_audio_api(int type)
{
	selected_api_type = type;
}

/* The audio system in use (PaHostApiTypeId), or AUDIO_API_DEFAULT if unknown */
int get_audio_api(void)
{
	if(pa_init_count <= 0) return AUDIO_API_DEFAULT;
	const PaHostApiInfo *hi = Pa_GetHostApiInfo(current_host_api());
	return hi ? (int)hi->type : AUDIO_API_DEFAULT;
}

const char *get_audio_api_name(void)
{
	if(pa_init_count <= 0) return NULL;
	const PaHostApiInfo *hi = Pa_GetHostApiInfo(current_host_api());
	return hi ? hi->name : NULL;
}

/* The default input of the audio system in use, or AUDIO_DEVICE_DEFAULT if it has none */
int get_default_audio_input_device(void)
{
	if(pa_init_count <= 0) return AUDIO_DEVICE_DEFAULT;
	const PaHostApiInfo *hi = Pa_GetHostApiInfo(current_host_api());
	return hi && hi->defaultInputDevice != paNoDevice ? (int)hi->defaultInputDevice
							  : AUDIO_DEVICE_DEFAULT;
}

/* Look up this device by name on the next start, when no device is selected */
void set_audio_input_device_name(const char *name)
{
	free(preferred_device_name);
	preferred_device_name = name && *name ? strdup(name) : NULL;
}

/* Name of the open input device, or NULL if no stream is open */
const char *get_audio_input_device_name(void)
{
	if(!stream_open) return NULL;
	const PaDeviceInfo *di = Pa_GetDeviceInfo(selected_input_device);
	return di ? di->name : NULL;
}

/* Whether rate is one tg offers. Faster rates do not fit the analysis buffers. */
int sample_rate_valid(int rate)
{
	static const int rates[] = SAMPLE_RATES;
	for(int i = 0; rates[i]; i++)
		if(rates[i] == rate && rate <= (int)MAX_SAMPLE_RATE) return 1;
	return 0;
}

/* Rates from SAMPLE_RATES that the device accepts, in increasing order.
 * PortAudio cannot list them, so each one is checked with Pa_IsFormatSupported. */
int list_supported_sample_rates(int device, int *rates, int max)
{
	static const int candidates[] = SAMPLE_RATES;
	if(pa_init_count <= 0 || device < 0 || device >= Pa_GetDeviceCount()) return 0;
	const PaDeviceInfo *di = Pa_GetDeviceInfo((PaDeviceIndex)device);
	if(!di || di->maxInputChannels <= 0) return 0;

	PaStreamParameters p;
	p.device = (PaDeviceIndex)device;
	p.channelCount = di->maxInputChannels > 2 ? 2 : di->maxInputChannels;
	p.sampleFormat = paFloat32;
	p.suggestedLatency = di->defaultLowInputLatency;
	p.hostApiSpecificStreamInfo = NULL;

	int n = 0;
	for(int i = 0; candidates[i] && n < max; i++) {
		int rate = candidates[i];
		if(rate > (int)MAX_SAMPLE_RATE) continue;
		int ok = Pa_IsFormatSupported(&p, NULL, rate) == paFormatIsSupported;
		/* A device in use may refuse the check (exclusive access), but its rate works */
		if(!ok && stream_open && device == selected_input_device &&
			rate == selected_sample_rate)
			ok = 1;
		if(ok) rates[n++] = rate;
	}
	return n;
}

void set_audio_input_device(int device)
{
	selected_input_device = device >= 0 ? (PaDeviceIndex)device : paNoDevice;
}

int get_audio_input_device(void)
{
	return selected_input_device == paNoDevice ? AUDIO_DEVICE_DEFAULT
						   : (int)selected_input_device;
}

void set_audio_sample_rate(int sample_rate)
{
	if(sample_rate >= AUDIO_SAMPLE_RATE_AUTOMATIC) selected_sample_rate = sample_rate;
}

int get_audio_sample_rate(void)
{
	return selected_sample_rate;
}

int terminate_portaudio()
{
	debug("Closing portaudio\n");
	stop_audio_monitor();
	if(input_stream) {
		PaError err = Pa_StopStream(input_stream);
		if(err != paNoError && err != paStreamIsStopped)
			debug("Audio input: stop failed: %s\n", Pa_GetErrorText(err));
		err = Pa_CloseStream(input_stream);
		if(err != paNoError) debug("Audio input: close failed: %s\n", Pa_GetErrorText(err));
		input_stream = NULL;
	}
	stream_open = 0;
	file_input = 0;
	if(pa_init_count <= 0) return 0;
	pa_init_count--;
	PaError err = Pa_Terminate();
	if(err != paNoError) {
		audio_error(_("Error closing audio: %s"), Pa_GetErrorText(err));
		return 1;
	}
	return 0;
}
