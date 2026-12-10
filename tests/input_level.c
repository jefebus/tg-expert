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

/* The bar jumps up and falls back slowly; the highest peak is held a moment */
static void test_meter(void)
{
	struct level_meter m;
	level_meter_reset(&m);
	CHECK(m.peak_db == LEVEL_FLOOR_DB && m.max_db == LEVEL_FLOOR_DB && m.clips == 0);
	CHECK(!level_meter_clipping(&m, 0));

	level_meter_update(&m, 0.5f, 0, 10.0, 0.1); // -6 dBFS
	CHECK(near(m.peak_db, -6.02, 0.01) && near(m.hold_db, -6.02, 0.01));
	CHECK(near(m.max_db, -6.02, 0.01));

	/* Quiet for half a second: the bar falls 10 dB, the hold stays */
	level_meter_update(&m, 0.001f, 0, 10.5, 0.5);
	CHECK(near(m.peak_db, -16.02, 0.01));
	CHECK(near(m.hold_db, -6.02, 0.01));
	/* After LEVEL_HOLD_S the hold falls too, but never under the bar */
	level_meter_update(&m, 0.001f, 0, 10.0 + LEVEL_HOLD_S + 0.1, 0.1);
	CHECK(m.hold_db < -6.02 && m.hold_db >= m.peak_db);
	/* Long silence: down to the floor, no lower */
	level_meter_update(&m, 0, 0, 20, 10);
	CHECK(m.peak_db == LEVEL_FLOOR_DB && m.hold_db == LEVEL_FLOOR_DB);
	CHECK(near(m.max_db, -6.02, 0.01)); // the highest is kept

	/* Clipping lights the indicator for LEVEL_CLIP_S and is counted */
	level_meter_update(&m, 1.0f, 3, 30, 0.1);
	CHECK(m.peak_db == 0 && m.max_db == 0 && m.clips == 3);
	CHECK(level_meter_clipping(&m, 30 + LEVEL_CLIP_S - 0.1));
	CHECK(!level_meter_clipping(&m, 30 + LEVEL_CLIP_S + 0.1));
	level_meter_update(&m, 1.0f, 2, 40, 0.1);
	CHECK(m.clips == 5);
	level_meter_reset(&m);
	CHECK(m.clips == 0 && !level_meter_clipping(&m, 40));
}

/* From weak ticks: up in steps of at most 12 dB, until the peaks are in the range */
static void test_adjust_up(void)
{
	struct level_adjust a;
	level_adjust_start(&a);
	double v = 0.05;
	CHECK(level_adjust_step(&a, -40, 0, &v) == LEVEL_ADJUST_RUNNING);
	CHECK(near(v, 0.05 * pow(10, 12 / 20.0), 1e-9)); // capped at 12 dB
	double before = v;
	CHECK(level_adjust_step(&a, -10.5, 0, &v) == LEVEL_ADJUST_DONE); // in the range
	CHECK(v == before);
	CHECK(level_adjust_step(&a, -9, 0, &v) == LEVEL_ADJUST_DONE);
	/* Just under the range: a small step to the target */
	CHECK(level_adjust_step(&a, -14, 0, &v) == LEVEL_ADJUST_RUNNING);
	CHECK(near(v, before * pow(10, 8 / 20.0), 1e-9));
}

/* Clipping: halve, whatever the peak says */
static void test_adjust_down(void)
{
	struct level_adjust a;
	level_adjust_start(&a);
	double v = 0.8;
	CHECK(level_adjust_step(&a, 0, 50, &v) == LEVEL_ADJUST_RUNNING);
	CHECK(near(v, 0.8 * pow(10, -6 / 20.0), 1e-9));
	/* In the range, but clipping: still down */
	double before = v;
	CHECK(level_adjust_step(&a, -5, 1, &v) == LEVEL_ADJUST_RUNNING && v < before);
	/* Over the range without clipping: to the target */
	v = 0.5;
	CHECK(level_adjust_step(&a, -1, 0, &v) == LEVEL_ADJUST_RUNNING);
	CHECK(near(v, 0.5 * pow(10, -5 / 20.0), 1e-9));
}

/* The ends: the level cannot go further */
static void test_adjust_limits(void)
{
	struct level_adjust a;
	level_adjust_start(&a);
	double v = 1;
	CHECK(level_adjust_step(&a, -30, 0, &v) == LEVEL_ADJUST_TOO_LOW && v == 1);
	CHECK(level_adjust_step(&a, -58, 0, &v) == LEVEL_ADJUST_SILENT);
	v = 0.9;
	CHECK(level_adjust_step(&a, -30, 0, &v) == LEVEL_ADJUST_RUNNING && v == 1); // up to 1, no more
	v = a.floor;
	CHECK(level_adjust_step(&a, 0, 10, &v) == LEVEL_ADJUST_TOO_HIGH);
	v = 0.03;
	CHECK(level_adjust_step(&a, 0, 10, &v) == LEVEL_ADJUST_RUNNING && v == a.floor);
	/* A level that never settles: it gives up */
	level_adjust_start(&a);
	v = 0.5;
	int state = LEVEL_ADJUST_RUNNING;
	for(int i = 0; i <= LEVEL_ADJUST_MAX_STEPS && state == LEVEL_ADJUST_RUNNING; i++)
		state = level_adjust_step(&a, i % 2 ? -40 : 0, i % 2 ? 0 : 5, &v);
	CHECK(state == LEVEL_ADJUST_GAVE_UP);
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

int main(void)
{
	test_db();
	test_meter();
	test_adjust_up();
	test_adjust_down();
	test_adjust_limits();
	test_names();
	test_backend();
	return 0;
}
