/* The titles, order and numbers of the runs and snapshots of a session
 * (src/core/measurement.c), which the window decides without widgets. */
#include <assert.h>

#include "../src/tg.h"

#define CHECK(X)                                                        \
	do {                                                            \
		if(!(X)) {                                              \
			fprintf(stderr, "line %d: %s\n", __LINE__, #X); \
			abort();                                        \
		}                                                       \
	} while(0)

static void check_title(const struct snapshot *s, const char *name, const char *expected)
{
	gchar *title = measurement_title(s, name);
	if(strcmp(title, expected)) {
		fprintf(stderr, "title \"%s\", expected \"%s\"\n", title, expected);
		abort();
	}
	g_free(title);
}

static void test_titles(void)
{
	/* A run: its number, then its name; no position, even if one is set */
	struct snapshot run = {.saved_state = 1, .run = 2, .position = POS_DU};
	check_title(&run, NULL, "Run 2");
	check_title(&run, "recording.wav", "Run 2 recording.wav");
	run.run = 0;
	check_title(&run, NULL, "Run");

	/* A snapshot: the numbers of its run and of itself, then its name and position */
	struct snapshot snap = {.run = 2, .snap = 3};
	check_title(&snap, NULL, "2.3");
	check_title(&snap, "balance", "2.3 balance");
	snap.position = POS_CU;
	check_title(&snap, "balance", "2.3 balance (CU)");
	snap.position = POS_COUNT; // not a position
	check_title(&snap, NULL, "2.3");

	/* Older files have no numbers: the name, or "Snapshot" */
	struct snapshot old = {0};
	check_title(&old, NULL, "Snapshot");
	check_title(&old, "old one", "old one");
	old.position = POS_DD;
	check_title(&old, "old one", "old one (DD)");
	struct snapshot half = {.run = 2}; // a run without the number of the snapshot
	check_title(&half, NULL, "Snapshot");
}

static int order(const struct snapshot *a, int ia, const struct snapshot *b, int ib)
{
	int r = measurement_order_compare(a, ia, b, ib);
	return r < 0 ? -1 : r > 0;
}

static void test_order(void)
{
	struct snapshot run1 = {.saved_state = 1, .run = 1};
	struct snapshot run2 = {.saved_state = 1, .run = 2};
	struct snapshot s21 = {.run = 2, .snap = 1, .wall_time = 100};
	struct snapshot s22 = {.run = 2, .snap = 2, .wall_time = 90};
	struct snapshot old1 = {.wall_time = 50}, old2 = {.wall_time = 60};

	/* The newest run first, a run before its snapshots, these by number, the newest first */
	CHECK(order(&run2, 5, &run1, 0) == -1 && order(&run1, 0, &run2, 5) == 1);
	CHECK(order(&run2, 5, &s21, 0) == -1 && order(&s21, 0, &run2, 5) == 1);
	CHECK(order(&s22, 5, &s21, 0) == -1 && order(&s21, 0, &s22, 5) == 1);
	CHECK(order(&s21, 0, &run1, 1) == -1); // of run 2, which is newer than run 1

	/* Without snapshot numbers, by the time they were taken */
	struct snapshot a = {.run = 3, .wall_time = 200}, b = {.run = 3, .wall_time = 100};
	CHECK(order(&a, 7, &b, 2) == -1 && order(&b, 2, &a, 7) == 1);
	/* Without anything to tell them apart, as they were */
	struct snapshot c = {.run = 3}, d = {.run = 3};
	CHECK(order(&c, 1, &d, 4) == -1 && order(&d, 4, &c, 1) == 1 && order(&c, 1, &c, 1) == 0);

	/* Those of older files, with no run, go after every run, as they were */
	CHECK(order(&run1, 9, &old1, 0) == -1 && order(&old1, 0, &run1, 9) == 1);
	CHECK(order(&old1, 0, &old2, 1) == -1 && order(&old2, 1, &old1, 0) == 1);

	/* It sorts a whole list */
	struct {
		const struct snapshot *s;
		int index;
	} list[] = {{&old1, 0}, {&s21, 1}, {&run1, 2}, {&run2, 3}, {&s22, 4}};
	int n = 5;
	for(int i = 1; i < n; i++)
		for(int j = i; j > 0 && measurement_order_compare(list[j].s, list[j].index, list[j - 1].s, list[j - 1].index) < 0;
			j--) {
			__typeof__(list[0]) t = list[j];
			list[j] = list[j - 1];
			list[j - 1] = t;
		}
	CHECK(list[0].s == &run2 && list[1].s == &s22 && list[2].s == &s21);
	CHECK(list[3].s == &run1 && list[4].s == &old1);
}

static void test_numbers(void)
{
	struct snapshot run = {.saved_state = 1, .run = 2, .snap = 9}; // a run is not counted
	struct snapshot s1 = {.run = 2, .snap = 1}, s3 = {.run = 2, .snap = 3};
	struct snapshot other = {.run = 3, .snap = 7};
	const struct snapshot *list[] = {&run, &s1, NULL, &s3, &other};

	CHECK(measurement_next_snap(list, 5, 2, 0) == 4);
	CHECK(measurement_next_snap(list, 5, 3, 0) == 8);
	CHECK(measurement_next_snap(list, 5, 4, 0) == 1);
	/* Closing a snapshot does not renumber the others: the highest taken counts */
	CHECK(measurement_next_snap(list, 5, 2, 5) == 6);
	CHECK(measurement_next_snap(list, 5, 2, 2) == 4);
	CHECK(measurement_next_snap(NULL, 0, 1, 0) == 1);
}

static void test_watch(void)
{
	struct snapshot set = {.bph = 21600, .guessed_bph = 18000};
	struct snapshot guessed = {.guessed_bph = 18000};
	struct snapshot none = {0};

	CHECK(measurement_bph(&set) == 21600);
	CHECK(measurement_bph(&guessed) == 18000);
	CHECK(measurement_bph(&none) == 0);

	/* A watch fits at its bph, or if it is "guess"; unknown fits any */
	CHECK(measurement_watch_fits(21600, &set));
	CHECK(!measurement_watch_fits(18000, &set));
	CHECK(measurement_watch_fits(0, &set));
	CHECK(measurement_watch_fits(18000, &guessed));
	CHECK(!measurement_watch_fits(21600, &guessed));
	CHECK(measurement_watch_fits(21600, &none));

	CHECK(measurement_same_lift_angle(52, 52));
	CHECK(measurement_same_lift_angle(52, 52.04));
	CHECK(!measurement_same_lift_angle(52, 52.1));
	CHECK(!measurement_same_lift_angle(49, 52));
}

int main(void)
{
	test_titles();
	test_order();
	test_numbers();
	test_watch();
	return 0;
}
