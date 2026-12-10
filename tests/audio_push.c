/* The audio input of the analysis (audio.c), without a sound card: how push_frames() puts
 * frames in the analysis buffer in each mode (mono, stereo, light, silence, the end of the
 * buffer), the copy that is heard (listening), the level, the two callbacks of the audio
 * devices (the input one, and the output one that plays what is heard), and the functions
 * that only keep a setting.
 *
 * It includes audio.c to reach what is static, and is linked like
 * tests/calibration_fallback.c, without audio.c but with audio_input.c and
 * audio_analysis.c. PortAudio is never initialized:
 * audio_set_console_mode() keeps it off. */
#include <assert.h>

#include "../src/core/audio.c"

/* The frames go in through the input (audio_input.c), which is linked apart */
#define push_frames audio_input_push_frames

#define CHECK(X)                                                        \
	do {                                                            \
		if(!(X)) {                                              \
			fprintf(stderr, "line %d: %s\n", __LINE__, #X); \
			abort();                                        \
		}                                                       \
	} while(0)

/* An empty analysis buffer, as when a recording is opened */
static void reset_input(void)
{
	pthread_mutex_lock(&audio_mutex);
	memset(pa_buffers, 0, sizeof(pa_buffers));
	write_pointer = 0;
	timestamp = 0;
	input_level = 0;
	input_peak = 0;
	input_clips = 0;
	pthread_mutex_unlock(&audio_mutex);
}

static void fill_buffer(float value)
{
	for(size_t i = 0; i < PA_BUFF_SIZE; i++)
		pa_buffers[i] = value;
}

static void test_recording_input(void)
{
	CHECK(start_audio_file_input(0) == 1);
	CHECK(start_audio_file_input((int)MAX_SAMPLE_RATE + 1) == 1);
	CHECK(start_audio_file_input(48000) == 0);
	CHECK(audio_file_input_active());

	/* The frames of a recording go in as mono; none, or no recording open, change nothing */
	reset_input();
	float x[10];
	for(int i = 0; i < 10; i++)
		x[i] = i + 1;
	audio_push_frames(x, 0, 0);
	CHECK(timestamp == 0 && write_pointer == 0);
	audio_push_frames(x, 10, 0);
	CHECK(timestamp == 10 && write_pointer == 10);
	CHECK(!memcmp(pa_buffers, x, sizeof(x)));
	CHECK(get_timestamp(0) == 10);
	CHECK(get_timestamp(1) == 5); // the light algorithm counts half the frames
	gint64 clock_us = 0;
	CHECK(get_timestamp_clock(0, &clock_us) == 10 && clock_us > 0);
}

static void test_mono_and_stereo(void)
{
	/* Mono, one after another */
	reset_input();
	float x[100];
	for(int i = 0; i < 100; i++)
		x[i] = i / 100.0f;
	push_frames(x, 100, 1, false, false);
	CHECK(write_pointer == 100 && timestamp == 100);
	CHECK(!memcmp(pa_buffers, x, sizeof(x)));

	/* Mono, past the end of the buffer: the rest goes to its start */
	reset_input();
	write_pointer = PA_BUFF_SIZE - 10;
	for(int i = 0; i < 30; i++)
		x[i] = i + 1;
	push_frames(x, 30, 1, false, false);
	for(int i = 0; i < 10; i++)
		CHECK(pa_buffers[PA_BUFF_SIZE - 10 + i] == i + 1);
	for(int i = 10; i < 30; i++)
		CHECK(pa_buffers[i - 10] == i + 1);
	CHECK(write_pointer == 20 && timestamp == 30);

	/* Stereo: the two channels are added, also past the end */
	reset_input();
	write_pointer = PA_BUFF_SIZE - 10;
	float s[60];
	for(int i = 0; i < 30; i++) {
		s[2 * i] = i;
		s[2 * i + 1] = 100 + i;
	}
	push_frames(s, 30, 2, false, false);
	for(int i = 0; i < 10; i++)
		CHECK(pa_buffers[PA_BUFF_SIZE - 10 + i] == 100 + 2 * i);
	for(int i = 10; i < 30; i++)
		CHECK(pa_buffers[i - 10] == 100 + 2 * i);
	CHECK(write_pointer == 20 && timestamp == 30);

	/* Silence (no samples) clears what was there, also past the end */
	fill_buffer(1);
	write_pointer = PA_BUFF_SIZE - 10;
	push_frames(NULL, 30, 1, false, false);
	for(int i = 0; i < 10; i++)
		CHECK(pa_buffers[PA_BUFF_SIZE - 10 + i] == 0);
	for(int i = 0; i < 20; i++)
		CHECK(pa_buffers[i] == 0);
	CHECK(pa_buffers[20] == 1 && pa_buffers[PA_BUFF_SIZE - 11] == 1);
}

/* The light algorithm takes every other frame, and remembers which one it left off at */
static void test_light(void)
{
	float x[10];
	for(int i = 0; i < 10; i++)
		x[i] = i + 1;

	/* An even number of frames: frames 1, 3, 5, 7 and 9 */
	reset_input();
	push_frames(x, 10, 1, true, false);
	CHECK(write_pointer == 5 && timestamp == 10);
	CHECK(pa_buffers[0] == 1 && pa_buffers[1] == 3 && pa_buffers[2] == 5 && pa_buffers[3] == 7 &&
		pa_buffers[4] == 9);

	/* An odd number: 1, 3, 5 and 7, and the next call starts on the second frame */
	reset_input();
	push_frames(x, 7, 1, true, false);
	CHECK(write_pointer == 4 && timestamp == 7);
	CHECK(pa_buffers[0] == 1 && pa_buffers[1] == 3 && pa_buffers[2] == 5 && pa_buffers[3] == 7);
	reset_input();
	push_frames(x, 6, 1, true, false);
	CHECK(write_pointer == 3);
	CHECK(pa_buffers[0] == 2 && pa_buffers[1] == 4 && pa_buffers[2] == 6);

	/* Stereo, from the second frame: its two channels added */
	float s[8] = {1, 10, 2, 20, 3, 30, 4, 40};
	reset_input();
	push_frames(s, 4, 2, true, false);
	CHECK(write_pointer == 2);
	CHECK(pa_buffers[0] == 22 && pa_buffers[1] == 44);

	/* Silence, from the second frame: an odd number puts it back to the first */
	fill_buffer(1);
	write_pointer = 0;
	push_frames(NULL, 5, 1, true, false);
	CHECK(write_pointer == 2);
	CHECK(pa_buffers[0] == 0 && pa_buffers[1] == 0 && pa_buffers[2] == 1);

	/* Stereo, from the first frame */
	reset_input();
	push_frames(s, 4, 2, true, false);
	CHECK(write_pointer == 2);
	CHECK(pa_buffers[0] == 11 && pa_buffers[1] == 33);

	/* Changing the mode empties the buffer; the same mode leaves it */
	reset_input();
	push_frames(x, 10, 1, false, false);
	set_audio_light(false);
	CHECK(write_pointer == 10);
	set_audio_light(true);
	CHECK(write_pointer == 0 && timestamp == 0 && pa_buffers[0] == 0);
	set_audio_light(false);
}

static void test_level(void)
{
	reset_input();
	float c[200];
	for(int i = 0; i < 200; i++)
		c[i] = 0.5f;
	push_frames(c, 200, 1, false, false);
	CHECK(fabs(get_audio_level() - 0.1) < 1e-6); // 0.8 * 0 + 0.2 * 0.5
	push_frames(NULL, 100, 1, false, false);
	CHECK(fabs(get_audio_level() - 0.08) < 1e-6); // silence: 0.8 * 0.1
	/* The level of a stereo input is that of its channels, not their sum */
	reset_input();
	float s[400];
	for(int i = 0; i < 400; i++)
		s[i] = 0.5f;
	push_frames(s, 200, 2, false, false);
	CHECK(fabs(get_audio_level() - 0.1) < 1e-6);
}

/* The peak: the largest sample of any channel since the last read, and the samples
 * at full scale; each read starts again from 0 */
static void test_peak(void)
{
	reset_input();
	float peak;
	unsigned clips;
	float x[8] = {0.1f, -0.4f, 0.2f, 0, 0, 0, 0, 0};
	push_frames(x, 8, 1, false, false);
	x[0] = 0.3f;
	x[1] = 0;
	push_frames(x, 8, 1, false, false);
	get_audio_peak(&peak, &clips);
	CHECK(fabsf(peak - 0.4f) < 1e-6 && clips == 0); // the larger of the two pushes, negative
	get_audio_peak(&peak, &clips);
	CHECK(peak == 0 && clips == 0); // read: back to 0
	/* A clipped channel counts, even if the other is quiet; so does a sample just
	 * under full scale, where some converters stop */
	float s[6] = {1.0f, 0.01f, -0.9995f, 0.01f, 0.5f, 0.01f};
	push_frames(s, 3, 2, false, false);
	get_audio_peak(&peak, &clips);
	CHECK(peak == 1.0f && clips == 2);
	/* Silence: nothing */
	push_frames(NULL, 100, 1, false, false);
	get_audio_peak(&peak, &clips);
	CHECK(peak == 0 && clips == 0);
}

/* What is heard: the mean of the channels, in a ring that drops frames when it is full */
static void test_listening(void)
{
	reset_input();
	g_atomic_int_set(&monitor_head, 0);
	g_atomic_int_set(&monitor_tail, 0);
	g_atomic_int_set(&monitor_active, 1);
	float x[100];
	for(int i = 0; i < 100; i++)
		x[i] = i / 100.0f;
	push_frames(x, 100, 1, false, true);
	CHECK(g_atomic_int_get(&monitor_head) == 100);
	CHECK(monitor_ring[0] == x[0] && monitor_ring[99] == x[99]);

	/* Not when the frames are not to be heard (a recording played faster than real time) */
	push_frames(x, 100, 1, false, false);
	CHECK(g_atomic_int_get(&monitor_head) == 100);

	float s[20];
	for(int i = 0; i < 10; i++) {
		s[2 * i] = i;
		s[2 * i + 1] = i + 2;
	}
	push_frames(s, 10, 2, false, true);
	CHECK(g_atomic_int_get(&monitor_head) == 110);
	for(int i = 0; i < 10; i++)
		CHECK(monitor_ring[100 + i] == i + 1);

	/* A full ring: only what fits is kept */
	g_atomic_int_set(&monitor_head, (gint)(MONITOR_RING_CAPACITY - 5));
	g_atomic_int_set(&monitor_tail, 0);
	push_frames(x, 50, 1, false, true);
	CHECK(g_atomic_int_get(&monitor_head) == (gint)MONITOR_RING_CAPACITY);

	/* Not listening: nothing is copied */
	g_atomic_int_set(&monitor_active, 0);
	g_atomic_int_set(&monitor_head, 0);
	push_frames(x, 50, 1, false, true);
	CHECK(g_atomic_int_get(&monitor_head) == 0);
}

/* The callback of the input device: a block of frames from the sound card */
static void test_input_callback(void)
{
	struct callback_info stereo = {.channels = 2, .light = false};
	float in[8] = {1, 2, 3, 4, 5, 6, 7, 8};
	reset_input();
	CHECK(paudio_callback(in, NULL, 4, NULL, 0, &stereo) == 0);
	CHECK(timestamp == 4 && write_pointer == 4);
	CHECK(pa_buffers[0] == 3 && pa_buffers[1] == 7 && pa_buffers[2] == 11 && pa_buffers[3] == 15);

	struct callback_info light = {.channels = 2, .light = true};
	reset_input();
	CHECK(paudio_callback(in, NULL, 4, NULL, 0, &light) == 0);
	CHECK(timestamp == 4);
}

/* The callback of the output device that plays what is heard. 480 frames at 48 kHz are
 * 10 ms; the volume is raised over 20 ms, so after those the gain is half */
static void test_output_callback(void)
{
	float out[2 * 480];
	monitor_channels = 2;
	monitor_source_rate = 48000;
	monitor_output_rate = 48000;
	g_atomic_int_set(&monitor_volume, 10000);

	/* No buffer to write to */
	CHECK(monitor_callback(NULL, NULL, 10, NULL, 0, NULL) == paAbort);
	CHECK(g_atomic_int_get(&monitor_failed) == 1);
	g_atomic_int_set(&monitor_failed, 0);

	/* Not listening, nothing heard: silence; at the end of the stream, it completes */
	for(int i = 0; i < 2 * 64; i++)
		out[i] = 9;
	monitor_gain = 0;
	g_atomic_int_set(&monitor_active, 0);
	g_atomic_int_set(&monitor_shutdown, 0);
	CHECK(monitor_callback(NULL, out, 64, NULL, 0, NULL) == paContinue);
	for(int i = 0; i < 2 * 64; i++)
		CHECK(out[i] == 0);
	g_atomic_int_set(&monitor_shutdown, 1);
	CHECK(monitor_callback(NULL, out, 64, NULL, 0, NULL) == paComplete);
	g_atomic_int_set(&monitor_shutdown, 0);

	/* Listening to a constant 0.5: the gain rises, the two channels are the same */
	for(int i = 0; i < 6000; i++)
		monitor_ring[i] = 0.5f;
	g_atomic_int_set(&monitor_head, 6000);
	g_atomic_int_set(&monitor_tail, 0);
	g_atomic_int_inc(&monitor_generation);
	g_atomic_int_set(&monitor_active, 1);
	CHECK(monitor_callback(NULL, out, 480, NULL, 0, NULL) == paContinue);
	CHECK(out[0] > 0 && out[0] < 0.01);
	CHECK(fabs(out[2 * 479] - 0.25) < 0.01);
	for(int i = 0; i < 480; i++) {
		CHECK(out[2 * i] == out[2 * i + 1]);
		if(i) CHECK(out[2 * i] >= out[2 * (i - 1)]);
	}
	CHECK(g_atomic_int_get(&monitor_tail) >= 470 && g_atomic_int_get(&monitor_tail) <= 490);

	/* Stopping: what is already in the ring is not played, and at the end it completes */
	g_atomic_int_set(&monitor_active, 0);
	g_atomic_int_set(&monitor_shutdown, 1);
	float longer[2 * 1000];
	CHECK(monitor_callback(NULL, longer, 1000, NULL, 0, NULL) == paComplete);
	CHECK(monitor_gain < 0.0001);
	for(int i = 0; i < 2 * 1000; i++)
		CHECK(longer[i] == 0);
	g_atomic_int_set(&monitor_shutdown, 0);

	/* Listening with nothing in the ring (the sound card is faster): silence */
	g_atomic_int_set(&monitor_head, 0);
	g_atomic_int_set(&monitor_tail, 0);
	g_atomic_int_inc(&monitor_generation);
	g_atomic_int_set(&monitor_active, 1);
	CHECK(monitor_callback(NULL, out, 480, NULL, 0, NULL) == paContinue);
	for(int i = 0; i < 2 * 480; i++)
		CHECK(out[i] == 0);

	/* Values beyond full scale are clipped: 2.0 plays as 1.0 */
	for(int i = 0; i < 6000; i++)
		monitor_ring[i] = 2.0f;
	g_atomic_int_set(&monitor_head, 6000);
	g_atomic_int_set(&monitor_tail, 0);
	g_atomic_int_inc(&monitor_generation);
	CHECK(monitor_callback(NULL, out, 480, NULL, 0, NULL) == paContinue);
	CHECK(fabs(out[2 * 479] - 0.5) < 0.02);

	/* Far too much in the ring: it is consumed a little faster, by at most 0.5 % */
	g_atomic_int_set(&monitor_head, 100000);
	g_atomic_int_set(&monitor_tail, 0);
	g_atomic_int_inc(&monitor_generation);
	CHECK(monitor_callback(NULL, out, 480, NULL, 0, NULL) == paContinue);
	CHECK(g_atomic_int_get(&monitor_tail) >= 480 && g_atomic_int_get(&monitor_tail) <= 485);
	g_atomic_int_set(&monitor_active, 0);
	g_atomic_int_set(&monitor_head, 0);
	g_atomic_int_set(&monitor_tail, 0);
}

/* What is chosen and asked about, without a sound system to ask */
static void test_settings(void)
{
	/* The rates on offer, as long as they fit the analysis buffers */
	CHECK(sample_rate_valid(22050) && sample_rate_valid(32000));
	CHECK(sample_rate_valid(44100) && sample_rate_valid(48000));
	CHECK(!sample_rate_valid(0) && !sample_rate_valid(-1));
	CHECK(!sample_rate_valid(96000) && !sample_rate_valid(44101));

	set_audio_input_device(3);
	CHECK(get_audio_input_device() == 3);
	set_audio_input_device(-1);
	CHECK(get_audio_input_device() == AUDIO_DEVICE_DEFAULT);

	set_audio_sample_rate(48000);
	CHECK(get_audio_sample_rate() == 48000);
	set_audio_sample_rate(AUDIO_SAMPLE_RATE_AUTOMATIC);
	CHECK(get_audio_sample_rate() == AUDIO_SAMPLE_RATE_AUTOMATIC);
	set_audio_sample_rate(-5); // not a rate: ignored
	CHECK(get_audio_sample_rate() == AUDIO_SAMPLE_RATE_AUTOMATIC);

	set_audio_input_device_name("Microphone");
	CHECK(preferred_device_name && !strcmp(preferred_device_name, "Microphone"));
	set_audio_input_device_name("");
	CHECK(preferred_device_name == NULL);
	CHECK(get_audio_input_device_name() == NULL); // no stream is open
	set_audio_output_device_name("Speakers");
	CHECK(!strcmp(get_audio_output_device_name(), "Speakers"));
	set_audio_output_device_name(NULL);
	CHECK(get_audio_output_device_name() == NULL);

	/* PortAudio is not running: nothing to list or to be the default */
	set_audio_api(5);
	CHECK(get_audio_api() == AUDIO_API_DEFAULT && get_audio_api_name() == NULL);
	CHECK(get_default_audio_input_device() == AUDIO_DEVICE_DEFAULT);
	CHECK(get_audio_output_device() == AUDIO_DEVICE_DEFAULT);
	int rates[16];
	CHECK(list_supported_sample_rates(0, rates, 16) == 0);
	CHECK(audio_monitor_status() == 0);
	set_audio_api(AUDIO_API_DEFAULT);

	/* The volume of what is heard: from 0 to 0.5, and a value that is not a number is 0.15 */
	set_audio_monitor_volume(0.25);
	CHECK(g_atomic_int_get(&monitor_volume) == 2500);
	set_audio_monitor_volume(2);
	CHECK(g_atomic_int_get(&monitor_volume) == 5000);
	set_audio_monitor_volume(-1);
	CHECK(g_atomic_int_get(&monitor_volume) == 0);
	set_audio_monitor_volume(NAN);
	CHECK(g_atomic_int_get(&monitor_volume) == 1500);

	/* An error, quietly (standard error only) and as the program shows it */
	set_audio_errors_quiet(1);
	audio_error("a test error %d", 1);
	set_audio_errors_quiet(0);
	audio_error("a test error %d", 2);
}

int main(void)
{
	audio_set_console_mode();
	CHECK(audio_console_mode());
	test_recording_input();
	test_mono_and_stereo();
	test_light();
	test_level();
	test_peak();
	test_listening();
	test_input_callback();
	test_output_callback();
	test_settings();
	return 0;
}
