/* The input level meter, the automatic adjustment of the level (input_level.c),
 * and the level of the input in the system with a backend of the test
 * (input_volume.c): the names of the devices and what the program does with them. */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/core/input_level.h"
#include "../src/ui/input_volume.h"

#define CHECK(X)                                                                \
	do {                                                                    \
		if(!(X)) {                                                      \
			fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #X); \
			exit(1);                                                \
		}                                                               \
	} while(0)

static int near(double a, double b, double tolerance)
{
	return fabs(a - b) <= tolerance;
}

static void test_db(void)
{
	CHECK(near(level_db(1), 0, 1e-9));
	CHECK(near(level_db(0.5), -6.02, 0.01));
	CHECK(level_db(0) == LEVEL_FLOOR_DB);
	CHECK(level_db(1e-9) == LEVEL_FLOOR_DB);
}

/* The bar jumps up and falls back quickly; the highest peak is held a moment and
 * then descends slowly */
static void test_meter(void)
{
	struct level_meter m;
	level_meter_reset(&m);
	unsigned clips;
	CHECK(m.peak_db == LEVEL_FLOOR_DB && level_meter_recent(&m, 0, &clips) == LEVEL_FLOOR_DB);
	CHECK(clips == 0 && !level_meter_clipping(&m, 0));

	level_meter_update(&m, 0.5f, 0, 10.0, 0.1); // -6 dBFS
	CHECK(near(m.peak_db, -6.02, 0.01) && near(m.hold_db, -6.02, 0.01));

	/* Quiet for half a second: the bar falls 10 dB, the mark stays */
	level_meter_update(&m, 0.001f, 0, 10.5, 0.5);
	CHECK(near(m.peak_db, -16.02, 0.01));
	CHECK(near(m.hold_db, -6.02, 0.01));
	/* After LEVEL_HOLD_S the mark falls too, slower than the bar, never under it */
	level_meter_update(&m, 0.001f, 0, 10.0 + LEVEL_HOLD_S + 0.1, 0.1);
	CHECK(near(m.hold_db, -6.02 - LEVEL_HOLD_FALL_DB_S * 0.1, 0.01));
	level_meter_update(&m, 0.001f, 0, 12.0, 0.4);
	CHECK(near(m.hold_db, -6.02 - LEVEL_HOLD_FALL_DB_S * 0.5, 0.01));
	CHECK(m.peak_db < m.hold_db - 10);
	/* The highest of the last seconds is still -6 */
	CHECK(near(level_meter_recent(&m, 12.0, NULL), -6.02, 0.01));
	/* Long silence: down to the floor, no lower, and gone from the last seconds */
	level_meter_update(&m, 0, 0, 25, 20);
	CHECK(m.peak_db == LEVEL_FLOOR_DB && m.hold_db == LEVEL_FLOOR_DB);
	CHECK(level_meter_recent(&m, 25, NULL) == LEVEL_FLOOR_DB);

	/* Clipping lights the indicator for LEVEL_CLIP_S and is counted while recent */
	level_meter_update(&m, 1.0f, 3, 30, 0.1);
	CHECK(m.peak_db == 0 && level_meter_recent(&m, 30, &clips) == 0 && clips == 3);
	CHECK(level_meter_clipping(&m, 30 + LEVEL_CLIP_S - 0.1));
	CHECK(!level_meter_clipping(&m, 30 + LEVEL_CLIP_S + 0.1));
	level_meter_update(&m, 0.25f, 2, 32.5, 0.1);
	CHECK(level_meter_recent(&m, 32.5, &clips) == 0 && clips == 5);
	/* 5 s later the first second has left the window, the other not yet */
	level_meter_update(&m, 0, 0, 35.2, 0.1);
	CHECK(near(level_meter_recent(&m, 35.2, &clips), -12.04, 0.01) && clips == 2);
	level_meter_update(&m, 0, 0, 37.9, 0.1);
	CHECK(level_meter_recent(&m, 37.9, &clips) == LEVEL_FLOOR_DB && clips == 0);
	level_meter_reset(&m);
	CHECK(!level_meter_clipping(&m, 40));
}

/* The level of a system that is not in dB: a cubic curve, as PulseAudio's, and a
 * microphone 3 dB under full scale at its top */
static double cubic_peak(double v)
{
	return v > 0 ? 60 * log10(v) - 3 : -120;
}

/* Run it to the end against a curve, with a given error on each measured peak;
 * the windows it took */
static int run(double (*curve)(double), double error_db, double *v, int *state)
{
	struct level_adjust a;
	*v = level_adjust_start(&a);
	int n = 0;
	do {
		double p = curve(*v) + (n % 2 ? error_db : -error_db);
		unsigned clips = p >= 0;
		*state = level_adjust_step(&a, p > 0 ? 0 : p, clips, v);
		n++;
	} while(*state == LEVEL_ADJUST_RUNNING && n < 50);
	return n;
}

/* Always the same start; halfway between under and over */
static void test_adjust_steps(void)
{
	struct level_adjust a;
	double v = level_adjust_start(&a);
	CHECK(v == LEVEL_ADJUST_START);
	CHECK(level_adjust_step(&a, -25, 0, &v) == LEVEL_ADJUST_RUNNING && near(v, 0.75, 1e-9));
	CHECK(level_adjust_step(&a, 0, 4, &v) == LEVEL_ADJUST_RUNNING && near(v, 0.625, 1e-9));
	/* Just over the target is over, clipping or not */
	CHECK(level_adjust_step(&a, LEVEL_TARGET_DB + 0.1, 0, &v) == LEVEL_ADJUST_RUNNING);
	CHECK(near(v, 0.5625, 1e-9));
	CHECK(level_adjust_step(&a, LEVEL_TARGET_DB, 0, &v) == LEVEL_ADJUST_RUNNING); // on it: under
	CHECK(a.under == 0.5625 && a.over == 0.625);
	/* Under and over close: it keeps the one under */
	a.over = a.under + LEVEL_ADJUST_RESOLUTION;
	v = a.under + LEVEL_ADJUST_RESOLUTION / 2;
	CHECK(level_adjust_step(&a, LEVEL_TARGET_DB - 1, 0, &v) == LEVEL_ADJUST_DONE);
	CHECK(v == a.under && a.under_db == LEVEL_TARGET_DB - 1);
	/* The target leaves room under clipping for a louder position */
	CHECK(LEVEL_TARGET_DB <= -12 && LEVEL_ADJUST_MIN_DB < LEVEL_TARGET_DB);
}

/* The ends: the top and the floor are tried before giving up */
static void test_adjust_ends(void)
{
	struct level_adjust a;
	double v = level_adjust_start(&a);
	int state = LEVEL_ADJUST_RUNNING;
	for(int i = 0; i < LEVEL_ADJUST_MAX_STEPS && state == LEVEL_ADJUST_RUNNING; i++)
		state = level_adjust_step(&a, -30, 0, &v);
	CHECK(state == LEVEL_ADJUST_TOO_LOW && v == 1);
	v = level_adjust_start(&a);
	state = LEVEL_ADJUST_RUNNING;
	for(int i = 0; i < LEVEL_ADJUST_MAX_STEPS && state == LEVEL_ADJUST_RUNNING; i++)
		state = level_adjust_step(&a, -58, 0, &v);
	CHECK(state == LEVEL_ADJUST_SILENT && v == 1);
	/* At the top, peaks a little under the target: good enough */
	v = level_adjust_start(&a);
	state = LEVEL_ADJUST_RUNNING;
	for(int i = 0; i < LEVEL_ADJUST_MAX_STEPS && state == LEVEL_ADJUST_RUNNING; i++)
		state = level_adjust_step(&a, LEVEL_ADJUST_MIN_DB + 1, 0, &v);
	CHECK(state == LEVEL_ADJUST_DONE && v == 1);
	/* Always over: down to the floor, then it says so */
	v = level_adjust_start(&a);
	state = LEVEL_ADJUST_RUNNING;
	for(int i = 0; i < LEVEL_ADJUST_MAX_STEPS && state == LEVEL_ADJUST_RUNNING; i++)
		state = level_adjust_step(&a, 0, 9, &v);
	CHECK(state == LEVEL_ADJUST_TOO_HIGH && v == a.floor);
	/* The peaks jump over the target between two near levels: the one under, said */
	v = level_adjust_start(&a);
	state = LEVEL_ADJUST_RUNNING;
	for(int i = 0; i < LEVEL_ADJUST_MAX_STEPS && state == LEVEL_ADJUST_RUNNING; i++)
		state = level_adjust_step(&a, v > 0.3 ? 0 : -30, v > 0.3, &v);
	CHECK(state == LEVEL_ADJUST_GAVE_UP && v <= 0.3 && v > 0.3 - LEVEL_ADJUST_RESOLUTION);
}

/* Predictable: from any level before, with errors in the peaks, it ends close to
 * the same level, with the peaks just under the target */
static void test_adjust_lands(void)
{
	double lo = 1, hi = 0;
	for(int k = 0; k < 4; k++) {
		double v;
		int state;
		int n = run(cubic_peak, k * 0.3, &v, &state);
		CHECK(state == LEVEL_ADJUST_DONE && n <= 8);
		CHECK(cubic_peak(v) <= LEVEL_TARGET_DB + 1 && cubic_peak(v) >= LEVEL_TARGET_DB - 3);
		if(v < lo) lo = v;
		if(v > hi) hi = v;
	}
	CHECK(hi - lo <= 0.06); // the resolution, and the error of the peaks on the curve
}

static void test_names(void)
{
	CHECK(input_volume_name_matches("USB Microphone", "usb microphone"));
	// Windows MME cuts at 31 characters
	CHECK(input_volume_name_matches("Microphone (Realtek High Defini",
		"Microphone (Realtek High Definition Audio)"));
	CHECK(input_volume_name_matches("Microphone (Realtek High Definition Audio)",
		"Microphone (Realtek High Defini"));
	// A short common start is not enough
	CHECK(!input_volume_name_matches("Microphone (", "Microphone (USB Audio)"));
	CHECK(!input_volume_name_matches("Microphone (Realtek)", "Microphone (USB Audio)"));
	CHECK(!input_volume_name_matches(NULL, "x") && !input_volume_name_matches("x", NULL));
	CHECK(!input_volume_name_matches("", ""));
}

/* A system of the test: one device, "Fake input", with a volume */
static double fake_volume = 0.5;
static int fake_open_count, fake_close_count, fake_fail_get;

static int fake_open(const char *name, int is_default)
{
	fake_open_count++;
	return !(is_default || input_volume_name_matches(name, "Fake input"));
}

static int fake_get(double *v)
{
	if(fake_fail_get) return 1;
	*v = fake_volume;
	return 0;
}

static int fake_set(double v)
{
	fake_volume = v;
	return 0;
}

static void fake_close(void)
{
	fake_close_count++;
}

static const struct input_volume_backend fake = {"Fake", fake_open, fake_get, fake_set, fake_close};

static void test_backend(void)
{
	input_volume_use_backend(&fake);
	CHECK(!strcmp(input_volume_backend_name(), "Fake"));
	double v;
	CHECK(!input_volume_available() && input_volume_get(&v) && input_volume_set(0.2));

	CHECK(input_volume_open("Other", 0) && !input_volume_available());
	CHECK(!input_volume_open("Fake input", 0) && input_volume_available());
	CHECK(!input_volume_get(&v) && v == 0.5);
	CHECK(!input_volume_set(0.25) && fake_volume == 0.25);
	CHECK(!input_volume_set(1.5) && fake_volume == 1); // to the nearest end
	CHECK(!input_volume_set(-1) && fake_volume == 0);
	CHECK(!input_volume_set(NAN) && fake_volume == 0);

	/* Another device closes the first */
	int closed = fake_close_count;
	CHECK(!input_volume_open("anything", 1)); // the default
	CHECK(fake_close_count == closed + 1);

	/* A device whose volume cannot be read is closed at once */
	fake_fail_get = 1;
	CHECK(input_volume_open("Fake input", 0) && !input_volume_available());
	fake_fail_get = 0;

	input_volume_close();
	closed = fake_close_count;
	input_volume_close(); // twice: nothing to close
	CHECK(fake_close_count == closed);
	input_volume_use_backend(NULL);
}

#ifdef _WIN32
/* The system's own backend (input_volume_windows.c), whatever the sound devices of the
 * computer: none, or some. It is only read, never set: the tests do not change the volume of
 * the computer they run on. */
static void test_windows(void)
{
	const struct input_volume_backend *b = input_volume_os_backend();
	CHECK(b && !strcmp(b->name, "Windows"));
	input_volume_use_backend(NULL); // the system's
	CHECK(!strcmp(input_volume_backend_name(), "Windows"));

	/* Nothing open: no volume to read or set, and closing does nothing */
	double v = -1;
	CHECK(b->get(&v) && v == -1);
	CHECK(b->set(0.5));
	b->close();

	/* A name that no endpoint has: every active capture endpoint is looked at by its
	 * name, none is taken, and COM is closed again */
	CHECK(b->open("No such microphone of the tg-expert tests", 0));
	CHECK(b->get(&v));
	CHECK(b->open(NULL, 0)); // neither a name nor the default
	CHECK(b->get(&v));

	/* The default capture endpoint, if the computer has one: its level is read, 0 to 1 */
	if(!b->open(NULL, 1)) {
		CHECK(!b->get(&v) && v >= 0 && v <= 1);
		b->close();
		CHECK(b->get(&v)); // closed
		CHECK(!input_volume_open(NULL, 1) && input_volume_available());
		input_volume_close();
	} else
		printf("No default capture endpoint: its volume is not read\n");
	CHECK(!input_volume_available());
}
#endif

int main(void)
{
#ifdef _WIN32
	test_windows();
#endif
	test_db();
	test_meter();
	test_adjust_steps();
	test_adjust_ends();
	test_adjust_lands();
	test_names();
	test_backend();
	return 0;
}
