/* The windows of the Tools menu that follow a run (see ui_harness.h): the power reserve
 * test, from the start to the stop of the watch, and Compare runs. */
#include "ui_harness.h"

static void set_live_position(struct main_window *w, int position)
{
	gtk_combo_box_set_active(GTK_COMBO_BOX(w->snapshot_position_combo), position);
	ui_settle();
}

static void set_spin(GtkWidget *root, int n, double value)
{
	GtkWidget *spin = ui_nth(root, GTK_TYPE_SPIN_BUTTON, n);
	CHECK(spin);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin), value);
	ui_settle();
}

/* ---- Power reserve test ---- */

#define RESERVE "Power reserve test"

/* Open it and start it in a position, with a nominal reserve in hours (0: none) */
static GtkWidget *start_reserve(struct main_window *w, int position, double nominal_h)
{
	ui_menu(w, "Power reserve test…");
	GtkWidget *window = ui_window(RESERVE);
	CHECK(window);
	gtk_combo_box_set_active(GTK_COMBO_BOX(ui_nth(window, GTK_TYPE_COMBO_BOX, 0)), position - POS_DU);
	set_spin(window, 0, nominal_h);
	ui_click(ui_button(window, "_Start"));
	CHECK(reserve_window_active(w) && test_window_active(w));
	CHECK(w->live_position == position);
	return window;
}

static const struct trend *closed_trend(struct main_window *w)
{
	struct output_panel *run = ui_select_tab(w, 1);
	CHECK(run->snst->saved_state);
	return run->trend;
}

static void test_reserve_stop(struct main_window *w)
{
	ui_signal(w);
	ui_menu(w, "Power reserve test…");
	GtkWidget *window = ui_window(RESERVE);
	CHECK_SHOWN(window, "The run in progress is empty");
	CHECK_SHOWN(window, "no beat has come for 5 minutes");
	ui_menu(w, "Power reserve test…"); // opened again: the same window, to the front
	CHECK(ui_window(RESERVE) == window);
	ui_click(ui_button(window, "_Cancel"));
	CHECK(!w->reserve_ui);

	window = start_reserve(w, POS_DD, 1);
	CHECK_SHOWN(window, "Waiting for the beats of the watch.");
	CHECK(!gtk_widget_get_sensitive(w->stop_button)); // only the test ends its run
	ui_readings(w, 40, 4, 280);
	CHECK_SHOWN(window, "The watch is running.");
	CHECK_SHOWN(window, "left of the nominal 1 h");
	CHECK_SHOWN(window, "+4.0 s/d");

	/* No beat for a while: it waits, then the watch has stopped */
	ui_advance(w, 120);
	CHECK_SHOWN(window, "No beat for 2:00");
	ui_advance(w, 200);
	CHECK_SHOWN(window, "The watch stopped");
	CHECK_SHOWN(window, "Running time");
	CHECK_SHOWN(window, "the test goes on by itself");

	/* It had not stopped: the test goes on, past the nominal reserve */
	ui_click(ui_button(window, "_Keep Waiting"));
	CHECK(reserve_window_active(w));
	ui_readings(w, 1700, 4, 270);
	CHECK_SHOWN(window, "beyond the nominal 1 h");
	ui_advance(w, 320);
	CHECK_SHOWN(window, "The watch stopped");
	/* The beats came again: it goes on by itself */
	ui_readings(w, 3, 4, 260);
	CHECK_SHOWN(window, "The watch is running.");
	ui_advance(w, 320);
	CHECK_SHOWN(window, "The watch stopped");

	/* Finish: the results in the notes, the stop marked, the run closed */
	int tabs = ui_tabs(w);
	ui_click(ui_button(window, "_Finish"));
	CHECK(!w->reserve_ui && !w->recording && ui_tabs(w) == tabs + 1);
	const struct trend *t = closed_trend(w);
	struct output_panel *run = ui_select_tab(w, 1);
	CHECK(g_str_has_prefix(run->snst->notes, "Power reserve test, Dial down (DD). The watch stopped."));
	CHECK(strstr(run->snst->notes, "(nominal 1 h: +"));
	CHECK(t->mark_count == 1 && !strcmp(t->marks[0].text, "Watch stopped"));
	CHECK(g_str_has_suffix(ui_tab_title(w, 1), " Reserve")); // named after the test
	ui_select_tab(w, 0);
}

static void test_reserve_end(struct main_window *w)
{
	ui_signal(w);
	ui_click(w->stop_button); // nothing to keep
	ui_menu(w, "Power reserve test…");
	GtkWidget *window = ui_window(RESERVE);
	CHECK_SHOWN(window, "A new run starts when the test starts.");
	ui_close_window(window);
	CHECK(!w->reserve_ui);

	/* Ended before the watch stops, after asking */
	window = start_reserve(w, POS_CU, 0);
	CHECK(w->recording);
	ui_readings(w, 10, -2, 250);
	ui_expect("End the power reserve test now?", GTK_RESPONSE_CANCEL);
	ui_click(ui_button(window, "_End Test…"));
	CHECK_DIALOGS_DONE();
	CHECK_SHOWN(window, "The watch is running.");
	ui_expect("End the power reserve test now?", GTK_RESPONSE_ACCEPT);
	ui_close_window(window); // from the title bar: as End
	CHECK_DIALOGS_DONE();
	CHECK_SHOWN(window, "Test ended");
	CHECK_SHOWN(window, "Finish puts the results in the notes of the run");
	int tabs = ui_tabs(w);
	ui_close_window(window); // now as Finish
	CHECK(!w->reserve_ui && ui_tabs(w) == tabs + 1);
	struct output_panel *run = ui_select_tab(w, 1);
	CHECK(strstr(run->snst->notes, "Ended before the watch stopped."));
	CHECK(run->trend->mark_count == 0);
	ui_select_tab(w, 0);

	/* The run in progress has readings: the test goes in a new run */
	ui_click(w->record_button);
	ui_readings(w, 3, 0, 280);
	ui_menu(w, "Power reserve test…");
	window = ui_window(RESERVE);
	CHECK_SHOWN(window, "it is closed into its tab and the test is recorded in a new run");
	ui_close_window(window);

	/* Another lift angle starts the Trend over: the test no longer follows the run */
	window = start_reserve(w, POS_DU, 40);
	ui_readings(w, 10, 0, 280);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->la_spin_button), 48);
	ui_readings(w, 1, 0, 280);
	CHECK_SHOWN(window, "The test ended, because its run ended or its Trend started over.");
	CHECK(!reserve_window_active(w) && w->recording);
	ui_click(ui_button(window, "_Close"));
	CHECK(!w->reserve_ui);
}

/* ---- Compare runs ---- */

#define COMPARE "Compare runs"

static GtkComboBox *compare_combo(GtkWidget *window, int n)
{
	return GTK_COMBO_BOX(ui_nth(window, GTK_TYPE_COMBO_BOX, n));
}

/* Readings in two positions: dial up, then crown down */
static void two_positions(struct main_window *w, double up, double down, double amp)
{
	set_live_position(w, POS_DU);
	ui_readings(w, 70, up, amp);
	set_live_position(w, POS_CD);
	ui_readings(w, 70, down, amp - 20);
	set_live_position(w, POS_NONE);
}

static void test_compare(struct main_window *w)
{
	ui_signal(w);
	ui_menu(w, "Compare runs…");
	GtkWidget *window = ui_window(COMPARE);
	CHECK(window);
	CHECK_SHOWN(window, "Two runs are needed");
	int a, b;
	CHECK(!compare_window_choice(w, &a, &b));
	ui_click(ui_button(window, "_Close"));
	CHECK(!w->compare_ui);

	/* Two runs without readings: a snapshot keeps the first */
	ui_click(w->snapshot_button);
	ui_click(w->stop_button);
	ui_select_tab(w, 0);
	ui_click(w->record_button);
	ui_menu(w, "Compare runs…");
	window = ui_window(COMPARE);
	CHECK_SHOWN(window, "Neither run has readings to compare.");
	CHECK(compare_window_choice(w, &a, &b) && a == 1 && b == 2);
	ui_close_window(window);

	/* Run 2, then run 3 in progress, each in two positions */
	two_positions(w, 12, 20, 260);
	ui_click(w->stop_button);
	ui_select_tab(w, 0);
	ui_click(w->record_button);
	two_positions(w, 2, 3, 290);
	ui_menu(w, "Compare runs…");
	window = ui_window(COMPARE);
	ui_menu(w, "Compare runs…"); // the same window, to the front
	CHECK(ui_window(COMPARE) == window);
	/* The run shown (the one being recorded), after the one before it */
	CHECK(compare_window_choice(w, &a, &b) && a == 2 && b == 3);
	CHECK_SHOWN(window, "By position");
	CHECK_SHOWN(window, "Dial up");
	CHECK_SHOWN(window, "Change");
	CHECK_SHOWN(window, "+12.0"); // dial up, before
	CHECK_SHOWN(window, "\xE2\x88\x92"
			    "10.0"); // and its change
	CHECK_SHOWN(window, "Closer to 0");
	CHECK_SHOWN(window, "+10.0");		 // dial up came 10 s/d closer to 0
	CHECK_NOT_SHOWN(window, "\xE2\x86\x92"); // a table, without arrows
	CHECK_SHOWN(window, "Mean of the positions");
	CHECK_SHOWN(window, "Largest difference between positions");

	/* The same run on both sides */
	gtk_combo_box_set_active(compare_combo(window, 1), gtk_combo_box_get_active(compare_combo(window, 0)));
	ui_settle();
	CHECK_SHOWN(window, "Choose two different runs.");
	CHECK(!compare_window_choice(w, &a, &b));
	gtk_combo_box_set_active(compare_combo(window, 1), 2);
	ui_settle();

	/* The run in progress goes on: the comparison follows it */
	ui_readings(w, 5, 2, 290);
	compare_window_update(w);
	CHECK_SHOWN(window, "By position");
	/* A run closed: the choices are made again, keeping those chosen */
	ui_click(w->stop_button);
	compare_window_update(w);
	CHECK(compare_window_choice(w, &a, &b) && a == 2 && b == 3);
	ui_click(ui_button(window, "_Close"));
	CHECK(!w->compare_ui);

	/* The first run shown: it is the one before */
	for(int i = 1; i < ui_tabs(w); i++) {
		struct output_panel *op = ui_select_tab(w, i);
		if(op->snst->saved_state && op->snst->run == 1) break;
	}
	ui_menu(w, "Compare runs…");
	window = ui_window(COMPARE);
	CHECK(compare_window_choice(w, &a, &b) && a == 1 && b == 2);
	ui_close_window(window);
	ui_select_tab(w, 0);
}

int main(void)
{
	ui_init();
	ui_run("power reserve test, to the stop", test_reserve_stop);
	ui_run("power reserve test, ended", test_reserve_end);
	ui_run("compare runs", test_compare);
	ui_finish();
	return 0;
}
