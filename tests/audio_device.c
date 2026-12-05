/* The PortAudio side of src/core/audio.c (devices, audio systems, the input stream,
 * listening), run on a fake PortAudio (tests/pa_fake.c): no sound card is needed.
 *
 * It is linked with audio.c, audio_input.c and audio_analysis.c, not including
 * them. Each case starts with restart(): PortAudio terminated, no device or audio
 * system chosen, and the fake back to its initial state. */
#include <assert.h>

#include "../src/tg.h"
#include "../src/core/audio_buffer.h"
#include "pa_fake.h"

#define CHECK(X)                                                        \
	do {                                                            \
		if(!(X)) {                                              \
			fprintf(stderr, "line %d: %s\n", __LINE__, #X); \
			abort();                                        \
		}                                                       \
	} while(0)

static void restart(void)
{
	terminate_portaudio();
	set_audio_input_device(-1);
	set_audio_input_device_name(NULL);
	set_audio_api(AUDIO_API_DEFAULT);
	set_audio_sample_rate((int)PA_SAMPLE_RATE);
	set_audio_output_device_name(NULL);
	pa_fake_reset();
}

static int start(void)
{
	int nominal = 0;
	double real = 0;
	return start_portaudio(&nominal, &real);
}

/* The first start: the default device, two channels, the rate asked for */
static void test_start(void)
{
	restart();
	int nominal = 0;
	double real = 0;
	CHECK(start_portaudio(&nominal, &real) == 0);
	CHECK(nominal == 44100 && real == 44100);
	CHECK(get_audio_input_device() == 0);
	CHECK(!strcmp(get_audio_input_device_name(), "Fake mic"));
	CHECK(pa_fake.input && pa_fake.input->active && pa_fake.input->channels == 2);
	CHECK(audio_input_info.channels == 2 && !audio_input_info.light);

	/* What the card gives goes to the analysis buffer, the two channels added */
	float in[8] = {1, 2, 3, 4, 5, 6, 7, 8};
	uint64_t before = timestamp;
	pa_fake_feed(in, 4);
	CHECK(timestamp == before + 4);
	CHECK(get_timestamp(0) == timestamp);
	CHECK(get_audio_level() > 0);

	CHECK(terminate_portaudio() == 0);
	CHECK(!pa_fake.initialized && pa_fake.input && !pa_fake.input->open);
	CHECK(get_audio_input_device_name() == NULL);
	CHECK(pa_fake.init_calls == 1 && pa_fake.terminate_calls >= 1);
}

static void test_sample_rate(void)
{
	/* Automatic: the first rate the device accepts if 44100 Hz is not one */
	restart();
	pa_fake.rates[0] = 22050;
	pa_fake.rates[1] = 48000;
	pa_fake.rates[2] = 0;
	set_audio_sample_rate(AUDIO_SAMPLE_RATE_AUTOMATIC);
	int nominal = 0;
	double real = 0;
	CHECK(start_portaudio(&nominal, &real) == 0);
	CHECK(nominal == 22050 && get_audio_sample_rate() == 22050);

	/* Automatic, and 44100 Hz accepted: that one */
	restart();
	set_audio_sample_rate(AUDIO_SAMPLE_RATE_AUTOMATIC);
	CHECK(start_portaudio(&nominal, &real) == 0 && nominal == 44100);

	/* No rate accepted */
	restart();
	pa_fake.rates[0] = 0;
	set_audio_sample_rate(AUDIO_SAMPLE_RATE_AUTOMATIC);
	CHECK(start() == 1);
	CHECK(get_audio_input_device_name() == NULL);
	CHECK(terminate_portaudio() == 0);
}

static void test_failures(void)
{
	/* PortAudio does not start */
	restart();
	pa_fake.init_fails = 1;
	CHECK(start() == 1);
	CHECK(get_audio_input_device_name() == NULL);
	CHECK(terminate_portaudio() == 0);

	/* The device does not open: the one of JACK is tried */
	restart();
	pa_fake.open_failures = 1;
	CHECK(start() == 0);
	CHECK(get_audio_input_device() == 3 && pa_fake.input->device == 3);

	/* Not that one either */
	restart();
	pa_fake.open_failures = 2;
	CHECK(start() == 1);
	CHECK(get_audio_input_device_name() == NULL);
	CHECK(terminate_portaudio() == 0);

	/* An audio system was chosen: no fallback to another */
	restart();
	set_audio_api(paALSA);
	pa_fake.open_failures = 1;
	CHECK(start() == 1);
	CHECK(terminate_portaudio() == 0);
}

static void test_choosing_the_device(void)
{
	/* By name, when none is chosen: the device numbers change between sessions */
	restart();
	set_audio_input_device_name("Fake mono mic");
	CHECK(start() == 0);
	CHECK(get_audio_input_device() == 2 && audio_input_info.channels == 1);
	CHECK(pa_fake.input->channels == 1);

	/* A name that is not there: the default input */
	restart();
	set_audio_input_device_name("Not a device");
	CHECK(start() == 0 && get_audio_input_device() == 0);

	/* A chosen device that cannot record: the default input */
	restart();
	set_audio_input_device(1);
	CHECK(start() == 0 && get_audio_input_device() == 0);

	/* A chosen device that can */
	restart();
	set_audio_input_device(2);
	CHECK(start() == 0 && get_audio_input_device() == 2);
	CHECK(terminate_portaudio() == 0);
}

static void test_lists(void)
{
	int *devices, *types, count, preferred;
	char **names;

	/* Nothing to list before PortAudio starts */
	restart();
	CHECK(list_audio_input_devices(&devices, &names, &count, &preferred) == 1);
	CHECK(list_audio_input_devices(NULL, &names, &count, &preferred) == 1);
	CHECK(list_audio_apis(&types, &names, &count, &preferred) == 1);
	CHECK(get_audio_api() == AUDIO_API_DEFAULT && get_audio_api_name() == NULL);
	CHECK(get_default_audio_input_device() == AUDIO_DEVICE_DEFAULT);
	CHECK(get_audio_output_device() == AUDIO_DEVICE_DEFAULT);

	CHECK(start() == 0);
	CHECK(list_audio_input_devices(&devices, &names, &count, &preferred) == 0);
	CHECK(count == 2 && preferred == 0);
	CHECK(devices[0] == 0 && !strcmp(names[0], "Fake mic"));
	CHECK(devices[1] == 2 && !strcmp(names[1], "Fake mono mic"));
	free_audio_input_devices(devices, names, count);

	CHECK(list_audio_output_devices(&devices, &names, &count, &preferred) == 0);
	CHECK(count == 1 && preferred == 1 && devices[0] == 1);
	CHECK(!strcmp(names[0], "Fake speakers"));
	free_audio_output_devices(devices, names, count);

	CHECK(list_audio_apis(&types, &names, &count, &preferred) == 0);
	CHECK(count == 2 && types[0] == paALSA && types[1] == paJACK && preferred == paALSA);
	CHECK(!strcmp(names[0], "ALSA") && !strcmp(names[1], "JACK"));
	free_audio_apis(types, names, count);
	CHECK(get_audio_api() == paALSA && !strcmp(get_audio_api_name(), "ALSA"));
	CHECK(get_default_audio_input_device() == 0);

	/* Another audio system: its own devices; JACK here has no output */
	set_audio_api(paJACK);
	CHECK(get_audio_api() == paJACK && !strcmp(get_audio_api_name(), "JACK"));
	CHECK(list_audio_input_devices(&devices, &names, &count, &preferred) == 0);
	CHECK(count == 1 && devices[0] == 3 && preferred == 3);
	free_audio_input_devices(devices, names, count);
	CHECK(list_audio_output_devices(&devices, &names, &count, &preferred) == 1);
	CHECK(get_default_audio_input_device() == 3);
	/* One that does not exist: the default */
	set_audio_api(paOSS);
	CHECK(get_audio_api() == paALSA);
	CHECK(terminate_portaudio() == 0);
}

static void test_sample_rates(void)
{
	int rates[16];
	restart();
	CHECK(list_supported_sample_rates(0, rates, 16) == 0); // not started
	CHECK(start() == 0);
	CHECK(list_supported_sample_rates(0, rates, 16) == 4);
	CHECK(rates[0] == 22050 && rates[1] == 32000 && rates[2] == 44100 && rates[3] == 48000);
	CHECK(list_supported_sample_rates(0, rates, 2) == 2);
	CHECK(list_supported_sample_rates(1, rates, 16) == 0);	// an output
	CHECK(list_supported_sample_rates(99, rates, 16) == 0); // not a device
	CHECK(list_supported_sample_rates(-1, rates, 16) == 0);

	/* The device in use may refuse the check, but its rate works */
	pa_fake.rates[0] = 48000;
	pa_fake.rates[1] = 0;
	CHECK(list_supported_sample_rates(0, rates, 16) == 2);
	CHECK(rates[0] == 44100 && rates[1] == 48000);
	CHECK(list_supported_sample_rates(2, rates, 16) == 1 && rates[0] == 48000);
	CHECK(terminate_portaudio() == 0);

	CHECK(sample_rate_valid(44100) && sample_rate_valid(22050));
	CHECK(!sample_rate_valid(96000) && !sample_rate_valid(12345));
}

/* What is heard: the output device, the stream, and what it plays */
static void test_listening(void)
{
	restart();
	char *message = NULL;
	CHECK(start_audio_monitor(1, 0.2, &message) == 1 && message);
	g_free(message);
	CHECK(start() == 0);

	/* Choosing the output: by name, among the outputs of the audio system */
	set_audio_output_device(0); // an input
	set_audio_output_device(99);
	CHECK(get_audio_output_device_name() == NULL);
	set_audio_output_device(1);
	CHECK(!strcmp(get_audio_output_device_name(), "ALSA | Fake speakers"));
	CHECK(get_audio_output_device() == 1);
	set_audio_output_device_name("ALSA | Not there");
	CHECK(get_audio_output_device() == 1); // the default output
	set_audio_output_device_name("");
	CHECK(get_audio_output_device_name() == NULL);

	CHECK(start_audio_monitor(0, 0.2, &message) == 1 && message); // not an output
	g_free(message);
	message = NULL;
	CHECK(start_audio_monitor(-1, 0.2, NULL) == 1);

	CHECK(audio_monitor_status() == 0);
	CHECK(start_audio_monitor(1, 0.2, &message) == 0 && !message);
	CHECK(pa_fake.output && pa_fake.output->channels == 2 && pa_fake.output->rate == 44100);
	CHECK(audio_monitor_status() == 1);

	/* The input is heard: 0.25 on both channels, at volume 0.2 */
	float in[2 * 1000];
	for(int i = 0; i < 2 * 1000; i++)
		in[i] = 0.25f;
	for(int i = 0; i < 44; i++)
		pa_fake_feed(in, 1000);
	CHECK(g_atomic_int_get(&monitor_head) >= 44000);
	float out[2 * 2000];
	pa_fake_pull(out, 2000);
	CHECK(fabs(out[2 * 1999] - 0.05) < 0.005 && out[2 * 1999] == out[2 * 1999 + 1]);

	/* Paused: it fades out, the stream stays */
	pause_audio_monitor();
	pa_fake_pull(out, 2000);
	CHECK(fabs(out[2 * 1999]) < 1e-6);
	CHECK(audio_monitor_status() == 1);

	/* Listening again reuses the stream */
	int opened = pa_fake.opened;
	CHECK(start_audio_monitor(1, 0.3, NULL) == 0);
	CHECK(pa_fake.opened == opened);
	set_audio_monitor_volume(0.4);
	set_audio_monitor_volume(NAN);

	stop_audio_monitor();
	CHECK(audio_monitor_status() == 0 && !pa_fake.output->open);

	/* The output does not open, or accepts no rate */
	pa_fake.open_failures = 1;
	CHECK(start_audio_monitor(1, 0.2, &message) == 1 && message);
	CHECK(strstr(message, "Invalid device"));
	g_free(message);
	CHECK(audio_monitor_status() == 0);
	int rates[4] = {0};
	memcpy(pa_fake.rates, rates, sizeof(rates));
	CHECK(start_audio_monitor(1, 0.2, &message) == 1 && message);
	g_free(message);

	CHECK(terminate_portaudio() == 0);
	CHECK(start_audio_monitor(1, 0.2, NULL) == 1);
}

/* A recording as the input: the input stream is closed, and it can be heard */
static void test_recording(void)
{
	restart();
	CHECK(start() == 0);
	struct pa_fake_stream *stream = pa_fake.input;
	CHECK(start_audio_file_input(48000) == 0);
	CHECK(!stream->open && audio_file_input_active());
	CHECK(get_audio_input_device_name() == NULL);

	char *message = NULL;
	CHECK(start_audio_monitor(1, 0.2, &message) == 0 && !message);
	float x[100];
	for(int i = 0; i < 100; i++)
		x[i] = 0.5f;
	audio_push_frames(x, 100, 1);
	CHECK(g_atomic_int_get(&monitor_head) == 100);
	stop_audio_monitor();

	/* A device input again ends it */
	CHECK(terminate_portaudio() == 0);
	CHECK(!audio_file_input_active());
	CHECK(start() == 0 && pa_fake.input->open && !audio_file_input_active());
	CHECK(terminate_portaudio() == 0);
}

int main(void)
{
	test_start();
	test_sample_rate();
	test_failures();
	test_choosing_the_device();
	test_lists();
	test_sample_rates();
	test_listening();
	test_recording();
	restart();
	return 0;
}
