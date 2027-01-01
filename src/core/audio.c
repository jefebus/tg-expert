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

/* The position in the ring of the sound that is heard, as the callback reads it: tail is
 * only published at the end of each call */
struct monitor_reader {
	unsigned tail;
	gboolean active;
};

/* Starts over what was being read if listening was started, paused or stopped since the
 * last call */
static void monitor_follow_changes(struct monitor_reader *r)
{
	static gint seen_generation = -1;
	static gboolean was_active;
	gint generation = g_atomic_int_get(&monitor_generation);
	if(generation != seen_generation) {
		r->tail = 0;
		g_atomic_int_set(&monitor_tail, 0);
		monitor_phase = 0;
	}
	if(r->active && (generation != seen_generation || !was_active)) {
		monitor_phase = 0;
		monitor_gain = 0;
		monitor_primed = 0;
	}
	seen_generation = generation;
	was_active = r->active;
}

/* Samples of the source for each one of the output. Occupancy feedback compensates clock
 * drift between independent devices. */
static double monitor_step(unsigned available, unsigned target)
{
	double correction = monitor_primed ? ((double)available - target) / target * 0.0005 : 0;
	if(correction > 0.005) correction = 0.005;
	if(correction < -0.005) correction = -0.005;
	if(monitor_output_rate <= 0) return 1;
	return monitor_source_rate / monitor_output_rate * (1 + correction);
}

static float monitor_ring_sample(unsigned position)
{
	float x = monitor_ring[position % MONITOR_RING_CAPACITY];
	if(x > 1) return 1;
	if(x < -1) return -1;
	return x;
}

/* The next sample of the ring, between two of the source; silence, until there is enough
 * again, if it has run out */
static float monitor_next_sample(struct monitor_reader *r, double step)
{
	unsigned available = (unsigned)g_atomic_int_get(&monitor_head) - r->tail;
	if(!r->active) return 0;
	if(!monitor_primed || available < 2) {
		monitor_primed = 0;
		monitor_phase = 0;
		return 0;
	}
	float a = monitor_ring_sample(r->tail);
	float b = monitor_ring_sample(r->tail + 1);
	float sample = (float)(a + (b - a) * monitor_phase);
	monitor_phase += step;
	unsigned consumed = (unsigned)monitor_phase;
	if(consumed >= available) {
		consumed = available - 1;
		monitor_phase = 0;
	}
	if(consumed) {
		r->tail += consumed;
		monitor_phase -= consumed;
	}
	return sample;
}

/* Moves the gain towards its target, at most by ramp: no clicks */
static void monitor_ramp_gain(double target, double ramp)
{
	if(monitor_gain < target) {
		monitor_gain += ramp;
		if(monitor_gain > target) monitor_gain = target;
	} else if(monitor_gain > target) {
		monitor_gain -= ramp;
		if(monitor_gain < target) monitor_gain = target;
	}
}

/* Publishes what was read. The stream ends if it was stopped and is already silent. */
static int monitor_finish(const struct monitor_reader *r)
{
	g_atomic_int_set(&monitor_tail, (gint)r->tail);
	if(!r->active && monitor_gain <= 0.0001 && g_atomic_int_get(&monitor_shutdown)) {
		g_atomic_int_set(&monitor_failed, 0);
		return paComplete;
	}
	return paContinue;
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

	struct monitor_reader r = {.active = g_atomic_int_get(&monitor_active)};
	const unsigned head = (unsigned)g_atomic_int_get(&monitor_head);
	r.tail = (unsigned)g_atomic_int_get(&monitor_tail);
	monitor_follow_changes(&r);
	const unsigned available = head - r.tail;
	unsigned target = (unsigned)(monitor_source_rate / 20.0);
	if(target < 2) target = 2;
	if(r.active && available >= target) monitor_primed = 1;

	if(!r.active && monitor_gain <= 0.0001) {
		memset(output, 0, frame_count * monitor_channels * sizeof(*output));
		return monitor_finish(&r);
	}

	const double step = monitor_step(available, target);
	const double volume = (double)g_atomic_int_get(&monitor_volume) / 10000;
	const double ramp = monitor_output_rate > 0 ? 1 / (monitor_output_rate * 0.02) : 1;
	for(unsigned long i = 0; i < frame_count; i++) {
		float sample = monitor_next_sample(&r, step);
		monitor_ramp_gain(r.active && monitor_primed ? volume : 0, ramp);
		float value = (float)(sample * monitor_gain);
		for(int channel = 0; channel < monitor_channels; channel++)
			output[i * monitor_channels + channel] = value;
	}
	return monitor_finish(&r);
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

static void close_input_stream(PaStream *stream)
{
	PaError err = Pa_CloseStream(stream);
	if(err != paNoError) debug("Audio input: close failed: %s\n", Pa_GetErrorText(err));
}

static int input_usable(const PaDeviceInfo *di, PaHostApiIndex api)
{
	return di && di->hostApi == api && di->maxInputChannels > 0;
}

/* A device saved by name (at startup): device numbers change between sessions */
static PaDeviceIndex find_preferred_input(PaHostApiIndex api, const PaHostApiInfo *api_info)
{
	for(PaDeviceIndex i = 0; i < Pa_GetDeviceCount(); i++) {
		const PaDeviceInfo *di = Pa_GetDeviceInfo(i);
		if(input_usable(di, api) && di->name && !strcmp(di->name, preferred_device_name))
			return i;
	}
	fprintf(stderr, "Audio: saved input '%s' not found in %s, using the default input\n",
		preferred_device_name, api_info->name);
	return paNoDevice;
}

/* The input chosen by the user, or the default one. Only devices of the current audio
 * system are used. A device chosen explicitly does not need a default input. */
static PaDeviceIndex choose_input_device(PaHostApiIndex api, const PaHostApiInfo *api_info)
{
	PaDeviceIndex device = paNoDevice;
	if(selected_input_device != paNoDevice) {
		if(input_usable(Pa_GetDeviceInfo(selected_input_device), api))
			return selected_input_device;
		fprintf(stderr,
			"Audio: selected device %d is not usable with %s, falling back to default\n",
			(int)selected_input_device, api_info->name);
	} else if(preferred_device_name)
		device = find_preferred_input(api, api_info);
	return device == paNoDevice ? api_info->defaultInputDevice : device;
}

/* An input and how it is opened */
struct input_stream_choice {
	PaDeviceIndex device;
	const PaDeviceInfo *info;
	int rate;
};

/* Opens (without starting) the stream of an input, in mono or stereo. *stream is NULL if
 * it fails. */
static PaError open_input_stream(PaStream **stream, const struct input_stream_choice *input)
{
	const int channels = input->info->maxInputChannels > 2 ? 2 : input->info->maxInputChannels;
	const PaStreamParameters parameters = {.device = input->device,
		.channelCount = channels,
		.sampleFormat = paFloat32,
		.suggestedLatency = input->info->defaultLowInputLatency};
	audio_input_info.channels = channels;
	PaError err = Pa_OpenStream(stream, &parameters, NULL, input->rate,
		paFramesPerBufferUnspecified, paNoFlag, paudio_callback, &audio_input_info);
	if(err != paNoError && *stream) {
		close_input_stream(*stream);
		*stream = NULL;
	}
	return err;
}

/* On Linux with JACK running, the ALSA device may be locked: the default input of JACK is
 * tried instead. Returns 1, with *input as it was, if that is not possible either. */
static int open_jack_fallback(
	PaStream **stream, struct input_stream_choice *input, int automatic_rate)
{
	PaHostApiIndex api = Pa_HostApiTypeIdToHostApiIndex(paJACK);
	const PaHostApiInfo *api_info = api >= 0 ? Pa_GetHostApiInfo(api) : NULL;
	if(!api_info || api_info->defaultInputDevice == paNoDevice) return 1;
	struct input_stream_choice jack = {.device = api_info->defaultInputDevice, .rate = input->rate};
	jack.info = Pa_GetDeviceInfo(jack.device);
	if(!jack.info || jack.info->maxInputChannels <= 0) return 1;
	if(automatic_rate) jack.rate = supported_sample_rate(jack.device, (int)PA_SAMPLE_RATE);
	if(jack.rate == AUDIO_SAMPLE_RATE_AUTOMATIC) {
		fprintf(stderr, "Audio: JACK fallback has no supported sample rate\n");
		return 1;
	}
	debug("ALSA device failed; retrying with JACK device %d\n", (int)jack.device);
	const int channels = audio_input_info.channels;
	PaError err = open_input_stream(stream, &jack);
	if(err != paNoError) {
		fprintf(stderr, "Audio: JACK fallback also failed: %s\n", Pa_GetErrorText(err));
		audio_input_info.channels = channels;
		return 1;
	}
	*input = jack;
	return 0;
}

/* Platform-specific hint before the generic error */
static void explain_open_failure(const PaHostApiInfo *api)
{
	if(api && api->type == paALSA)
		audio_error(_("Audio device is busy. If JACK (jackd/PipeWire-JACK) is running, "
			      "try selecting JACK in the audio settings or stop JACK first."));
#ifdef __APPLE__
	if(api && api->type == paCoreAudio)
		audio_error(
			_("Could not open audio input on macOS. Check System Settings > "
			  "Privacy & Security > Microphone and allow access for this application."));
#endif
}

/* Opens the input chosen or, if it fails, a fallback, which is then left in *input */
static PaError open_input_or_fallback(
	PaStream **stream, struct input_stream_choice *input, int automatic_rate)
{
	PaError err = open_input_stream(stream, input);
	if(err == paNoError) return err;
	const PaHostApiInfo *api = Pa_GetHostApiInfo(input->info->hostApi);
	fprintf(stderr, "Audio: could not open '%s' [%s] at %d Hz: %s\n",
		input->info->name ? input->info->name : "unknown device",
		api ? api->name : "unknown", input->rate, Pa_GetErrorText(err));
	/* Only when no audio system was chosen explicitly: the device list
	 * shows a single audio system, and JACK would be outside it. */
	if(api && api->type == paALSA && selected_api_type == AUDIO_API_DEFAULT &&
		!open_jack_fallback(stream, input, automatic_rate))
		return paNoError;
	explain_open_failure(api);
	return err;
}

/* The audio system in use; NULL, after an error, if there is none */
static const PaHostApiInfo *input_api_info(PaHostApiIndex api)
{
	const PaHostApiInfo *api_info = api >= 0 ? Pa_GetHostApiInfo(api) : NULL;
	if(!api_info) {
		audio_error(_("No audio system available"));
		return NULL;
	}
	if(selected_api_type != AUDIO_API_DEFAULT &&
		api_info->type != (PaHostApiTypeId)selected_api_type)
		fprintf(stderr, "Audio: selected audio system %d is not available, using %s\n",
			selected_api_type, api_info->name);
	return api_info;
}

/* Chooses the input and its sample rate; 1, after an error, if there is none to use */
static int choose_input(struct input_stream_choice *input, int automatic_rate)
{
	PaHostApiIndex api = current_host_api();
	const PaHostApiInfo *api_info = input_api_info(api);
	if(!api_info) return 1;
	input->device = choose_input_device(api, api_info);
	if(input->device == paNoDevice) {
		audio_error(_("No default audio input device found for %s"), api_info->name);
		return 1;
	}
	input->info = Pa_GetDeviceInfo(input->device);
	if(!input->info) {
		audio_error(_("Unable to query selected audio input device"));
		return 1;
	}
	input->rate = selected_sample_rate;
	if(automatic_rate) input->rate = supported_sample_rate(input->device, (int)PA_SAMPLE_RATE);
	if(input->rate == AUDIO_SAMPLE_RATE_AUTOMATIC) {
		audio_error(_("Selected audio input has no supported sample rate"));
		return 1;
	}
	if(input->info->maxInputChannels == 0) {
		audio_error(_("Selected audio device has no input channels"));
		return 1;
	}
	return 0;
}

/* The stream is running: it is the input from now on */
static void use_input_stream(
	PaStream *stream, const struct input_stream_choice *input, double real_rate)
{
	const int channels = audio_input_info.channels;
	const PaHostApiInfo *api = Pa_GetHostApiInfo(input->info->hostApi);
	selected_sample_rate = input->rate;
	monitor_source_rate = real_rate;
	selected_input_device = input->device;
	input_stream = stream;
	stream_open = 1;
	fprintf(stderr, "Audio input: %s [%s], %d Hz, %d channel%s\n",
		input->info->name ? input->info->name : "unknown device",
		api && api->name ? api->name : "unknown API", input->rate, channels,
		channels > 1 ? "s" : "");
}

int start_portaudio(int *nominal_sample_rate, double *real_sample_rate)
{
	PaStream *stream = NULL;
	struct input_stream_choice input;
	const int automatic_rate = selected_sample_rate == AUDIO_SAMPLE_RATE_AUTOMATIC;

	if(audio_input_init()) {
		audio_error(_("Failed to setup audio mutex"));
		return 1;
	}

	PaError err = Pa_Initialize();
	if(err != paNoError) goto error;
	pa_init_count++;

#ifdef DEBUG
	if(testing) {
		if(automatic_rate) selected_sample_rate = (int)PA_SAMPLE_RATE;
		*nominal_sample_rate = selected_sample_rate;
		*real_sample_rate = selected_sample_rate;
		return 0;
	}
#endif

	if(choose_input(&input, automatic_rate)) return 1;
	audio_input_info.light = false;
	err = open_input_or_fallback(&stream, &input, automatic_rate);
	if(err != paNoError) goto error;
	err = Pa_StartStream(stream);
	if(err != paNoError) goto error;

	*nominal_sample_rate = input.rate;
	*real_sample_rate = Pa_GetStreamInfo(stream)->sampleRate;
	use_input_stream(stream, &input, *real_sample_rate);
	debug("sample rate: nominal = %d real = %f\n", *nominal_sample_rate, *real_sample_rate);
	return 0;

error:
	if(stream) close_input_stream(stream);
	audio_error(_("Error opening audio input: %s"), Pa_GetErrorText(err));
	return 1;
}

static void free_device_list(int *devices, char **names, int count)
{
	for(int i = 0; i < count; i++)
		free(names[i]);
	free(names);
	free(devices);
}

enum audio_direction {
	AUDIO_INPUT,
	AUDIO_OUTPUT
};

static int device_channels(const PaDeviceInfo *di, enum audio_direction direction)
{
	return direction == AUDIO_INPUT ? di->maxInputChannels : di->maxOutputChannels;
}

/* The devices of an audio system that have inputs (or outputs), among the first ndevices.
 * Returns 1, without a list, if there are none. */
static int list_devices(PaHostApiIndex api, int ndevices, enum audio_direction direction,
	int **devices, char ***names, int *count)
{
	int used = 0;
	int failed = 0;
	int *devs = malloc(ndevices * sizeof(*devs));
	char **dev_names = malloc(ndevices * sizeof(*dev_names));
	if(!devs || !dev_names) failed = 1;
	for(int i = 0; i < ndevices && !failed; i++) {
		const PaDeviceInfo *di = Pa_GetDeviceInfo((PaDeviceIndex)i);
		if(!di || di->hostApi != api || device_channels(di, direction) <= 0) continue;
		devs[used] = i;
		dev_names[used] = strdup(di->name ? di->name : _("Unknown device"));
		if(dev_names[used])
			used++;
		else
			failed = 1;
	}
	if(failed || !used) {
		free_device_list(devs, dev_names, used);
		return 1;
	}
	*devices = devs;
	*names = dev_names;
	*count = used;
	return 0;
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
	return ndevices < 0 || list_devices(api, ndevices, AUDIO_INPUT, devices, names, count);
}

void free_audio_input_devices(int *devices, char **names, int count)
{
	free_device_list(devices, names, count);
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
	return list_devices(api, ndevices, AUDIO_OUTPUT, devices, names, count);
}

void free_audio_output_devices(int *devices, char **names, int count)
{
	free_device_list(devices, names, count);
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

static void monitor_error(char **error_message, const char *message)
{
	if(error_message) *error_message = g_strdup(message);
}

/* The device to listen through; NULL, with the reason, if it cannot be used now */
static const PaDeviceInfo *monitor_output_info(int device, char **error_message)
{
	if(pa_init_count <= 0 || (!stream_open && !file_input) || device < 0 ||
		device >= Pa_GetDeviceCount()) {
		monitor_error(error_message,
			_("Live listening requires an active input and a selected output device."));
		return NULL;
	}
	const PaDeviceInfo *di = Pa_GetDeviceInfo((PaDeviceIndex)device);
	if(!di || di->hostApi != current_host_api() || di->maxOutputChannels <= 0) {
		monitor_error(error_message, _("The selected audio output is unavailable."));
		return NULL;
	}
	return di;
}

/* The output stream is kept active and silent between listening toggles */
static int monitor_still_running(int device)
{
	return monitor_stream && monitor_device == device && !g_atomic_int_get(&monitor_failed) &&
		Pa_IsStreamActive(monitor_stream) == 1;
}

/* A rate the output supports, its own one first; 0 if none */
static double choose_monitor_rate(const PaStreamParameters *output, double device_rate)
{
	const double rates[] = {device_rate, 48000, 44100, 32000, 22050};
	for(size_t i = 0; i < G_N_ELEMENTS(rates); i++) {
		if(rates[i] <= 0 || (i && rates[i] == device_rate)) continue;
		if(Pa_IsFormatSupported(NULL, output, rates[i]) == paFormatIsSupported)
			return rates[i];
	}
	return 0;
}

int start_audio_monitor(int device, double volume, char **error_message)
{
	if(error_message) *error_message = NULL;
	const PaDeviceInfo *di = monitor_output_info(device, error_message);
	if(!di) return 1;
	if(monitor_still_running(device)) {
		reset_audio_monitor(volume);
		return 0;
	}
	if(monitor_stream) stop_audio_monitor();

	monitor_channels = di->maxOutputChannels > 2 ? 2 : di->maxOutputChannels;
	const PaStreamParameters output = {.device = (PaDeviceIndex)device,
		.channelCount = monitor_channels,
		.sampleFormat = paFloat32,
		.suggestedLatency = di->defaultHighOutputLatency};
	const double output_rate = choose_monitor_rate(&output, di->defaultSampleRate);
	if(output_rate <= 0) {
		monitor_error(error_message,
			_("The selected audio output does not support a usable sample rate."));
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
