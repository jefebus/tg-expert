/* Recordings as the audio input (TG-07) and the calibration, used as a person would (see
 * ui_harness.h): the import dialog, the player and the run it leaves; and the calibration with
 * a quartz reference, complete, stopped before its end and failed. */
#include <glib/gstdio.h>

#include "ui_harness.h"

#define IMPORT "Import recording"

static int ready(struct main_window *w)
{
	return !w->restart_audio;
}

static int finished(struct main_window *w)
{
	return w->file_end_handled;
}

static int beyond_two_seconds(struct main_window *w)
{
	UNUSED(w);
	return audio_file_position() > 2;
}

static const char *label(GtkWidget *button)
{
	return gtk_button_get_label(GTK_BUTTON(button));
}

static void toggle(GtkWidget *button, int active)
{
	CHECK(gtk_widget_is_sensitive(button));
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(button), active);
}

/* ---- The import dialog ---- */

/* Its fields, in order */
enum {
	CHANNEL,
	WATCH,
	BPH
}; // the combo boxes, with more than one channel
enum {
	LIFT_ANGLE,
	CALIBRATION
};

static GtkComboBox *combo(GtkWidget *dialog, int n)
{
	return GTK_COMBO_BOX(ui_nth(dialog, GTK_TYPE_COMBO_BOX, n));
}

static GtkSpinButton *spin(GtkWidget *dialog, int n)
{
	return GTK_SPIN_BUTTON(ui_nth(dialog, GTK_TYPE_SPIN_BUTTON, n));
}

static void stereo_with_watch(GtkWidget *dialog, void *data)
{
	UNUSED(data);
	CHECK_SHOWN(dialog, "stereo.wav\n");
	CHECK_SHOWN(dialog, "44.1 kHz");
	CHECK_SHOWN(dialog, "0:30");
	CHECK(gtk_tree_model_iter_n_children(gtk_combo_box_get_model(combo(dialog, CHANNEL)), NULL) == 3);
	CHECK(gtk_combo_box_set_active_id(combo(dialog, CHANNEL), "0"));

	/* A saved watch gives its settings; other ones are no longer that watch */
	CHECK(gtk_combo_box_set_active_id(combo(dialog, WATCH), "Fast"));
	CHECK(bph_combo_value(GTK_WIDGET(combo(dialog, BPH))) == 28800);
	CHECK(gtk_spin_button_get_value(spin(dialog, LIFT_ANGLE)) == 49);
	gtk_spin_button_set_value(spin(dialog, LIFT_ANGLE), 50);
	CHECK(!strcmp(gtk_combo_box_get_active_id(combo(dialog, WATCH)), ""));
	CHECK(gtk_combo_box_set_active_id(combo(dialog, WATCH), "Right"));
	gtk_entry_set_text(GTK_ENTRY(spin(dialog, CALIBRATION)), "3.5");
}

static void mono(GtkWidget *dialog, void *data)
{
	UNUSED(data);
	CHECK_NOT_SHOWN(dialog, "Channel");
}

static void import(struct main_window *w, const char *path, void (*fill)(GtkWidget *, void *))
{
	ui_expect_file(IMPORT, path);
	ui_expect_do(IMPORT, GTK_RESPONSE_ACCEPT, fill, NULL);
	ui_menu(w, "Import recording…");
	CHECK_DIALOGS_DONE();
	ui_wait(w, ready);
}

static void test_import(struct main_window *w)
{
	char *path = ui_path("stereo.wav"), *bad = ui_path("bad.wav"), *none = ui_path("none.wav");
	ui_write_recording(path, 30, 2);
	set_watch(w, "Fast", 28800, 49);
	set_watch(w, "Right", 21600, 51);
	watch_populate(w, NULL);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->cal_spin_button), 12);

	/* Not chosen, not accepted, not a recording: the input stays */
	ui_expect(IMPORT, GTK_RESPONSE_CANCEL);
	ui_menu(w, "Import recording…");
	ui_expect_file(IMPORT, path);
	ui_expect(IMPORT, GTK_RESPONSE_CANCEL);
	ui_menu(w, "Import recording…");
	CHECK(g_file_set_contents(bad, "this is not a recording", -1, NULL));
	ui_expect_file(IMPORT, bad);
	ui_expect("", GTK_RESPONSE_CLOSE); // the message of the decoder
	ui_menu(w, "Import recording…");
	CHECK_DIALOGS_DONE();
	CHECK(!audio_file_is_open() && !w->restart_audio);
	CHECK(!gtk_widget_get_visible(w->file_player));

	import(w, path, stereo_with_watch);
	CHECK(audio_file_is_open() && audio_file_get_info()->channel == 0);
	CHECK(w->bph == 21600 && w->la == 51 && w->cal == 35);
	CHECK(!g_strcmp0(selected_watch(w), "Right") && !g_strcmp0(w->project.watch_label, "Right"));
	CHECK(!gtk_widget_get_sensitive(w->guided_item)); // its positions are of a real watch

	/* The settings are still those of the input device */
	save_config(w);
	char *settings_path = ui_path(CONFIG_FILE_NAME), *settings = NULL;
	CHECK(g_file_get_contents(settings_path, &settings, NULL, NULL));
	CHECK_TEXT(settings, "\ncalibration=12\n");
	g_free(settings);
	g_free(settings_path);

	/* A recording that is gone when it is opened: back to the device */
	GApplication *app = G_APPLICATION(gtk_window_get_application(GTK_WINDOW(w->window)));
	GFile *file = g_file_new_for_path(none);
	ui_expect("", GTK_RESPONSE_CLOSE);
	g_application_open(app, &file, 1, "");
	ui_wait(w, ready);
	CHECK_DIALOGS_DONE();
	CHECK(!audio_file_is_open() && w->audio_ok && w->cal == 12);
	CHECK(pa_fake.input->open);
	g_object_unref(file);
	g_free(none);
	g_free(bad);
	g_free(path);
}

/* With measurements, another watch is asked for as in the selector */
static void test_import_other_watch(struct main_window *w)
{
	char *path = ui_path("stereo.wav");
	set_watch(w, "Fast", 28800, 49);
	set_watch(w, "Right", 21600, 51);
	watch_populate(w, NULL);
	ui_signal(w);
	ui_readings(w, 2, 0, 280);
	ui_click(w->snapshot_button);
	ui_expect_file(IMPORT, path);
	ui_expect_do(IMPORT, GTK_RESPONSE_ACCEPT, stereo_with_watch, NULL);
	ui_expect("Use the watch \"Right\" for this session?", GTK_RESPONSE_CANCEL);
	ui_menu(w, "Import recording…");
	CHECK_DIALOGS_DONE();
	CHECK(!w->restart_audio && !audio_file_is_open() && !selected_watch(w) && w->bph == 0);
	g_free(path);
}

/* ---- The player ---- */

static void test_player(struct main_window *w)
{
	char *path = ui_path("Watch 7.wav");
	ui_write_recording(path, 30, 1);
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(w->listen_button), FALSE);
	import(w, path, mono);
	CHECK(gtk_widget_get_visible(w->file_player));
	CHECK_SHOWN(w->file_player, "Watch 7.wav");
	CHECK_TEXT(w->run_name, "Watch 7");
	CHECK_TEXT(w->run_notes, "Watch 7.wav");
	int first = w->run_number;

	/* In real time, with a pause; the run goes on after it */
	CHECK(audio_file_get_state() == AUDIO_FILE_PLAYING && !strcmp(label(w->file_play_button), "Pause"));
	ui_wait(w, beyond_two_seconds);
	ui_click(w->file_play_button);
	CHECK(audio_file_get_state() == AUDIO_FILE_PAUSED && !strcmp(label(w->file_play_button), "Play"));
	file_player_update(w);
	CHECK_TEXT(gtk_progress_bar_get_text(GTK_PROGRESS_BAR(w->file_progress)), " / 0:30");
	double fraction = gtk_progress_bar_get_fraction(GTK_PROGRESS_BAR(w->file_progress));
	CHECK(fraction > 0.05 && fraction < 0.9 && w->recording && w->run_number == first);

	/* The rest at maximum speed. At its end the run is closed, with the whole recording. */
	toggle(w->file_speed_button, TRUE);
	ui_click(w->file_play_button);
	ui_wait(w, finished);
	CHECK(!w->recording && ui_tabs(w) == 2);
	struct output_panel *run = ui_select_tab(w, 1);
	CHECK_TEXT(ui_tab_title(w, 1), "Watch 7");
	CHECK_TEXT(run->snst->notes, "Watch 7.wav");
	CHECK(run->snst->run == first && run->snst->guessed_bph == 21600);
	CHECK(run->trend->count >= 10 && run->trend->count <= 15); // one every 2 s, once detected
	CHECK(fabs(trend_stats_mean(&run->trend->rate)) < 1);
	ui_select_tab(w, 0);
	file_player_update(w);
	CHECK(gtk_progress_bar_get_fraction(GTK_PROGRESS_BAR(w->file_progress)) == 1);
	CHECK(!gtk_widget_get_sensitive(w->file_speed_button));

	/* Play, at the end, is from the start in another run; so is the restart button */
	int count = run->trend->count;
	ui_click(w->file_play_button);
	ui_wait(w, ready);
	CHECK(w->recording && w->run_number == first + 1);
	ui_wait(w, finished);
	CHECK(ui_tabs(w) == 3 && ui_select_tab(w, 1)->trend->count == count); // the same results
	ui_select_tab(w, 0);
	ui_click(w->file_restart_button);
	ui_wait(w, ready);
	CHECK(w->run_number == first + 2);
	ui_wait(w, finished);
	CHECK(ui_tabs(w) == 4);
	audio_file_set_max_speed(0);

	/* Closed, by its button or that of its window: back to the device. */
	ui_click(w->file_close_button);
	ui_wait(w, ready);
	file_player_update(w);
	CHECK(!audio_file_is_open() && !gtk_widget_get_visible(w->file_player));
	CHECK(pa_fake.input->open && !w->recording);
	import(w, path, mono);
	CHECK(gtk_widget_get_visible(w->file_player));
	ui_close_window(w->file_player);
	ui_wait(w, ready);
	file_player_update(w);
	CHECK(!audio_file_is_open() && !gtk_widget_get_visible(w->file_player));
	g_free(path);
}

/* Calibrating needs real time, and nothing else of the player */
static void test_player_locked(struct main_window *w)
{
	char *path = ui_path("Watch 7.wav");
	import(w, path, mono);
	ui_click(w->file_play_button);
	toggle(w->file_speed_button, TRUE);
	ui_menu(w, "Start calibration");
	CHECK(!audio_file_get_max_speed());
	CHECK(!gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(w->file_speed_button)));
	CHECK(!gtk_widget_get_sensitive(w->file_speed_button));
	CHECK(!gtk_widget_get_sensitive(w->file_restart_button));
	CHECK(!gtk_widget_get_sensitive(w->file_close_button));
	ui_close_window(w->file_player); // it stays
	CHECK(audio_file_is_open() && !w->restart_audio);
	g_free(path);
}

/* ---- Calibration ---- */

static long played;    // frames
static long next_tick; // frame of the next tick
static int drift;      // frames more than a second between ticks
static int jitter;     // frames, one way and the other by turns

/* Play the ticks of a quartz clock, a second at a time, each analysed */
static void ticks(struct main_window *w, int seconds, int analyse)
{
	int rate = (int)pa_fake.input->rate, channels = pa_fake.input->channels;
	float *x = g_new(float, rate *channels);
	for(int s = 0; s < seconds; s++) {
		memset(x, 0, sizeof(float) * (size_t)(rate * channels));
		for(int i = 0; i < rate; i++) {
			long k = played + i - next_tick;
			if(k >= 0 && k < rate / 100)
				x[i * channels] = (float)(exp(-k / (rate / 2000.)) * sin(2 * M_PI * 4000. * k / rate + 1));
			if(k == rate / 2) {
				next_tick += rate + drift + jitter;
				jitter = -jitter;
			}
		}
		pa_fake_feed(x, (unsigned long)rate);
		played += rate;
		if(analyse) ui_cycle(w);
	}
	g_free(x);
}

static int calibrating(struct main_window *w)
{
	return w->active_snapshot->calibrate;
}

static int not_calibrating(struct main_window *w)
{
	return !w->calibration_stop_pending && !w->active_snapshot->calibrate;
}

/* Start it with the buffers full of ticks; observations is when it is complete (900 in the
 * program, which takes 15 minutes) */
static void start_calibration(struct main_window *w, int frames_drift, int observations)
{
	played = 0;
	next_tick = 1000;
	drift = frames_drift;
	ticks(w, 20, 0);
	CHECK(observations <= w->computer->cdata->size);
	w->computer->cdata->size = observations;
	ui_menu(w, "Start calibration");
	ui_wait(w, calibrating);
}

static void test_calibration(struct main_window *w)
{
	struct output_panel *live = w->active_panel;
	start_calibration(w, 2, 12);
	CHECK(!strcmp(gtk_stack_get_visible_child_name(GTK_STACK(live->right_stack)), "calibration"));
	CHECK_SHOWN(live->panel, "Calibration in progress");
	CHECK(!gtk_widget_get_sensitive(w->save_item) && !gtk_widget_get_sensitive(w->record_button));
	CHECK(!gtk_widget_get_sensitive(w->la_spin_button));
	ui_menu_item(w, "Stop calibration");

	/* Two frames of 44100 a second are 3.9 s/d */
	ticks(w, 6, 1);
	CHECK_SHOWN(live->panel, "Provisional estimate: ~+3.9 s/d");
	CHECK(w->cal == 0);
	ticks(w, 10, 1);
	CHECK_SHOWN(live->panel, "Calibration complete");
	CHECK(w->cal == 39 && gtk_spin_button_get_value(GTK_SPIN_BUTTON(w->cal_spin_button)) == 39);

	/* Complete, it stops without a question, and is saved */
	ui_click(live->calibration_stop_button);
	ui_wait(w, not_calibrating);
	CHECK(w->cal == 39 && gtk_widget_get_sensitive(w->la_spin_button));
	CHECK(!strcmp(gtk_stack_get_visible_child_name(GTK_STACK(live->right_stack)), "panels"));
	ui_menu_item(w, "Start calibration");
}

static void test_calibration_kept(struct main_window *w)
{
	CHECK(w->cal == 39);
}

static void check_question(GtkWidget *dialog, void *data)
{
	char *text;
	g_object_get(dialog, "text", &text, NULL);
	CHECK_TEXT(text, "Provisional estimate: ~-3.9 s/d");
	CHECK_TEXT(text, data);
	g_free(text);
}

static void test_calibration_stopped(struct main_window *w)
{
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->cal_spin_button), 15);
	/* Nothing measured yet: it only stops */
	ui_menu(w, "Start calibration");
	ui_wait(w, calibrating);
	ui_menu(w, "Stop calibration");
	ui_wait(w, not_calibrating);
	CHECK(w->cal == 15);

	/* With an estimate it asks: to keep the previous one, or to use it */
	start_calibration(w, -2, 100);
	ticks(w, 6, 1);
	ui_expect_do("Calibration is not complete.", GTK_RESPONSE_CANCEL, check_question,
		"Previous correction: +1.5 s/d");
	ui_menu(w, "Stop calibration");
	ui_wait(w, not_calibrating);
	CHECK_DIALOGS_DONE();
	CHECK(w->cal == 15);

	start_calibration(w, -2, 100);
	ticks(w, 6, 1);
	ui_expect("Calibration is not complete.", GTK_RESPONSE_ACCEPT);
	/* It is used even if the settings cannot be written, and that is said */
	gchar *file = w->config_file_name;
	w->config_file_name = ui_path("missing/settings.ini");
	ui_expect("The correction was applied in memory but could not be saved", GTK_RESPONSE_CLOSE);
	ui_menu(w, "Stop calibration");
	ui_wait(w, not_calibrating);
	CHECK_DIALOGS_DONE();
	CHECK(w->cal == -39);
	g_free(w->config_file_name);
	w->config_file_name = file;
}

static void test_calibration_fails(struct main_window *w)
{
	jitter = 40; // about 1 ms
	start_calibration(w, 0, 5);
	ticks(w, 12, 1);
	jitter = 0;
	CHECK_SHOWN(w->active_panel->panel, "Calibration fit failed; improve the signal and try again.");
	ui_menu(w, "Stop calibration"); // no question
	ui_wait(w, not_calibrating);
	CHECK(w->cal == 0);
}

int main(void)
{
	ui_init();
	ui_run("import a recording", test_import);
	ui_run("import with another watch", test_import_other_watch);
	ui_run("recording player", test_player);
	ui_run("recording player while calibrating", test_player_locked);
	ui_run("calibration", test_calibration);
	ui_run_again("calibration, started again", test_calibration_kept);
	ui_run("calibration stopped before its end", test_calibration_stopped);
	ui_run("calibration that fails", test_calibration_fails);
	ui_finish();
	return 0;
}
