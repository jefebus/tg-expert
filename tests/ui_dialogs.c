/* The windows and dialogs of the program, used as a person would (see ui_harness.h): the
 * positional evaluation (TG-43), the guided measurement (TG-11), the audio settings with the
 * live listening, and the export of the PDF report (TG-16). */
#include <glib/gstdio.h>

#include "ui_harness.h"

static void set_spin(GtkWidget *root, int n, double value)
{
	GtkWidget *spin = ui_nth(root, GTK_TYPE_SPIN_BUTTON, n);
	CHECK(spin && gtk_widget_is_sensitive(spin));
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin), value);
}

static void set_live_position(struct main_window *w, int position)
{
	gtk_combo_box_set_active(GTK_COMBO_BOX(w->snapshot_position_combo), position);
}

/* ---- Positional evaluation ---- */

static void test_positional(struct main_window *w)
{
	const char *title = "Positional evaluation";
	ui_menu(w, "Positional evaluation…");
	GtkWidget *window = ui_window(title);
	CHECK_SHOWN(window, "Real-time tab");
	CHECK_SHOWN(window, "No readings yet");
	ui_menu(w, "Positional evaluation…"); // the same one, brought to the front
	CHECK(ui_window(title) == window && w->positional_window == window);

	/* It follows the Trend: 20 s without a position */
	ui_signal(w);
	ui_readings(w, 10, 2.5, 280);
	CHECK_SHOWN(window, "No watch position set");
	CHECK_SHOWN(window, "Measured only 0:20");
	CHECK_SHOWN(window, "+2.5 s/d");
	CHECK_SHOWN(window, "needs two or more positions");

	/* Two minutes dial up: the only position, and it is the one evaluated */
	set_live_position(w, POS_DU);
	ui_readings(w, 60, 3, 280);
	CHECK_SHOWN(window, "One position counted");
	CHECK_SHOWN(window, "+3.0 s/d");
	CHECK_NOT_SHOWN(window, "Measured only");

	/* Dial down as well: two horizontal positions cannot be compared with a vertical one */
	set_live_position(w, POS_DD);
	ui_readings(w, 60, 1, 270);
	CHECK_SHOWN(window, "2 positions counted (2 horizontal, 0 vertical)");
	CHECK_SHOWN(window, "needs a horizontal and a vertical position");
	CHECK_NOT_SHOWN(window, "Amplitude drop");

	/* Crown down, far too slow and unsteady; crown left, for a moment only */
	set_live_position(w, POS_CD);
	for(int i = 0; i < 30; i++) {
		ui_readings(w, 1, -30, 240);
		ui_readings(w, 1, -10, 240);
	}
	set_live_position(w, POS_CL);
	ui_readings(w, 5, 0, 0);
	CHECK_SHOWN(window, "3 positions counted (2 horizontal, 1 vertical)");
	CHECK_SHOWN(window, "+23.0 s/d"); // largest difference: 3 - (-20)
	CHECK_SHOWN(window, "outside");
	CHECK_SHOWN(window, "unsteady rate");
	CHECK_SHOWN(window, "too short");
	CHECK_SHOWN(window, "not counted"); // the readings without a position
	CHECK_SHOWN(window, "Amplitude drop, horizontal to vertical\n35°");
	CHECK_SHOWN(window, "Positions measured less than 2:00 are not counted.");
	CHECK_SHOWN(window, "The rate varies by more than 5 s/d");
	CHECK_SHOWN(window, "2 horizontal and 1 vertical are counted here");

	/* And the selected tab: a snapshot has no Trend, a run has its own */
	ui_click(w->snapshot_button);
	ui_select_tab(w, 1);
	CHECK_SHOWN(window, "A snapshot has no Trend");
	ui_select_tab(w, 0);
	ui_click(w->stop_button);
	ui_advance(w, 0);
	CHECK_SHOWN(window, "No readings yet");
	ui_select_tab(w, 1);
	gtk_editable_set_text(GTK_EDITABLE(w->snapshot_name_entry), "A <b> & c");
	ui_select_tab(w, 0);
	ui_select_tab(w, 1);
	CHECK_SHOWN(window, "Run: A <b> & c"); // shown as typed, not as markup
	CHECK_SHOWN(window, "3 positions counted");

	ui_click(ui_button(window, "_Close"));
	CHECK(!ui_window(title) && !w->positional_window && !w->positional_box);
}

/* ---- Guided measurement ---- */

#define GUIDED "Guided measurement"

/* Open it and start the sequence of two positions, 2 minutes each */
static GtkWidget *start_guided(struct main_window *w, int settling)
{
	ui_menu(w, "Guided measurement…");
	GtkWidget *window = ui_window(GUIDED);
	CHECK(window);
	gtk_combo_box_set_active(GTK_COMBO_BOX(ui_nth(window, GTK_TYPE_COMBO_BOX, 0)), GUIDED_PRESET_2);
	set_spin(window, 0, 2);
	set_spin(window, 1, settling);
	ui_click(ui_button(window, "_Start"));
	CHECK(w->guided_hold && guided_window_active(w));
	CHECK_SHOWN(window, "Position 1 of 2");
	return window;
}

static void test_guided_complete(struct main_window *w)
{
	ui_signal(w);
	ui_menu(w, "Guided measurement…");
	GtkWidget *window = ui_window(GUIDED);
	CHECK_SHOWN(window, "Settling is off");
	CHECK_SHOWN(window, "The run in progress is empty");
	CHECK_SHOWN(window, "5. Crown left");	   // the preset of COSC, the first time
	CHECK_SHOWN(window, "About 27:30 in all"); // 5 positions of 5 min, and 30 s of settling
	ui_menu(w, "Guided measurement…");
	CHECK(ui_window(GUIDED) == window);
	ui_click(ui_button(window, "_Cancel"));
	CHECK(!ui_window(GUIDED) && !w->guided_ui);

	window = start_guided(w, 0);
	CHECK(w->guided_preset == GUIDED_PRESET_2 && w->guided_minutes == 2);
	CHECK(w->live_position == POS_DU);
	CHECK(gtk_combo_box_get_active(GTK_COMBO_BOX(w->snapshot_position_combo)) == POS_DU);
	CHECK(w->run_number == 1); // it was empty
	CHECK_TEXT(w->run_notes, "Guided measurement: 2 positions, 2 min per position");
	/* The measurement has the control */
	CHECK(!gtk_widget_get_sensitive(w->record_button) && !gtk_widget_get_sensitive(w->stop_button));
	CHECK(!gtk_widget_get_sensitive(w->snapshot_position_combo));
	CHECK(!g_action_get_enabled(G_ACTION(w->cal_action)));
	CHECK(!g_action_get_enabled(G_ACTION(w->open_recording_action)));

	/* On hold, nothing is recorded */
	ui_readings(w, 5, 3, 280);
	CHECK(w->active_panel->trend->count == 0);

	ui_click(ui_button(window, "Start _measuring now"));
	CHECK(!w->guided_hold);
	ui_readings(w, 30, 3, 280);
	CHECK_SHOWN(window, "Measuring: 1:00 left (1:00 measured)");
	GtkWidget *progress = ui_nth(window, GTK_TYPE_PROGRESS_BAR, 0);
	CHECK(fabs(gtk_progress_bar_get_fraction(GTK_PROGRESS_BAR(progress)) - 0.5) < 0.01);
	CHECK_NOT_SHOWN(window, "No signal");
	ui_advance(w, GUIDED_NO_SIGNAL_S + 1);
	CHECK_SHOWN(window, "No signal: the measurement waits for it.");

	/* The reading that completes the position puts the run on hold at once: the next ones are
	 * of a watch being turned */
	ui_readings(w, 35, 3, 280);
	CHECK(w->active_panel->trend->count == 60);
	CHECK(w->guided_hold && w->live_position == POS_CD);
	CHECK_SHOWN(window, "Position 2 of 2");
	CHECK_SHOWN(window, "The previous position is measured.");
	ui_click(ui_button(window, "Start _measuring now"));
	ui_readings(w, 60, -1, 250);
	CHECK_SHOWN(window, "All the positions are measured");
	CHECK_SHOWN(window, "COSC criteria");
	CHECK_SHOWN(window, "+4.0 s/d"); // 3 - (-1)
	CHECK(w->guided_hold && w->recording);

	ui_click(ui_button(window, "_Close"));
	CHECK(!w->guided_ui && !w->guided_hold && !w->recording);
	CHECK(gtk_widget_get_sensitive(w->record_button));
	CHECK(ui_tabs(w) == 2);
	struct output_panel *run = ui_select_tab(w, 1);
	CHECK(run->snst->saved_state && run->trend->count == 120);
	CHECK(run->trend->pos_rate[POS_DU].n == 60 && run->trend->pos_rate[POS_CD].n == 60);
	CHECK_TEXT(run->snst->notes, "Guided measurement: 2 positions");
}

/* The run of the guided measurement, closed: it is not "in progress" */
static void inspect_guided_report(GtkWidget *dialog, void *data);

static void test_guided_settling_and_stop(struct main_window *w)
{
	ui_signal(w);
	ui_readings(w, 3, 0, 280);
	ui_menu(w, "Guided measurement…");
	CHECK_SHOWN(ui_window(GUIDED), "The run in progress has readings, snapshots or notes");
	ui_close_window(ui_window(GUIDED));
	CHECK(!w->guided_ui);

	/* The run with readings goes to its tab, and the measurement to a new one */
	GtkWidget *window = start_guided(w, 10);
	CHECK(w->run_number == 2 && ui_tabs(w) == 2);
	CHECK(w->settling_seconds == 10); // the setting of the Trend page
	CHECK(gtk_spin_button_get_value(GTK_SPIN_BUTTON(w->active_panel->settling_spin)) == 10);

	/* It settles from when the position starts, however long it took to place the watch */
	ui_advance(w, 60);
	ui_click(ui_button(window, "Start _measuring now"));
	CHECK_SHOWN(window, "Settling: 0:10 left");
	ui_readings(w, 2, 0, 280);
	CHECK_SHOWN(window, "Settling: 0:06 left");
	CHECK(w->active_panel->trend->rate.n == 0); // recorded, but not counted
	ui_readings(w, 10, 0, 280);
	CHECK_SHOWN(window, "Measuring:");
	int counted = w->active_panel->trend->rate.n;
	CHECK(counted == 8);

	/* Stop asks; going on changes nothing */
	ui_expect("Stop the guided measurement?", GTK_RESPONSE_CANCEL);
	ui_click(ui_button(window, "_Stop…"));
	CHECK(guided_window_active(w) && ui_window(GUIDED) == window);
	ui_readings(w, 1, 0, 280);
	CHECK(w->active_panel->trend->rate.n == counted + 1);

	/* So does closing the window; what was measured is kept */
	ui_expect("The positions already measured are kept", GTK_RESPONSE_ACCEPT);
	ui_close_window(window);
	CHECK(!w->guided_ui && !w->recording && ui_tabs(w) == 3);
	// Named after the guided measurement: "Run 2 Measurement 5 pos"
	CHECK(g_str_has_prefix(ui_tab_title(w, 1), "Run 2 Measurement "));
	CHECK(g_str_has_suffix(ui_tab_title(w, 1), " pos"));
	CHECK(ui_select_tab(w, 1)->trend->rate.n == counted + 1);

	/* Stopped: it says that a new run starts */
	ui_select_tab(w, 0);
	ui_menu(w, "Guided measurement…");
	CHECK_SHOWN(ui_window(GUIDED), "A new run starts when the measurement starts.");
	CHECK_NOT_SHOWN(ui_window(GUIDED), "Settling is off");
	/* Not while calibrating, also if the calibration starts with the window open */
	ui_menu(w, "Start calibration");
	guided_window_update(w);
	CHECK_SHOWN(ui_window(GUIDED), "Not available while calibrating.");
	CHECK(!gtk_widget_get_sensitive(ui_button(ui_window(GUIDED), "_Start")));
}

/* Pause, in the window or in the measurement bar, stops the time of the position
 * and keeps what was measured; going on settles it again */
static void test_guided_pause(struct main_window *w)
{
	ui_signal(w);
	GtkWidget *window = start_guided(w, 10);
	CHECK(!gtk_widget_get_sensitive(w->record_button)); // on hold: nothing to pause
	ui_click(ui_button(window, "Start _measuring now"));
	CHECK(gtk_widget_get_sensitive(w->record_button) && !gtk_widget_get_sensitive(w->stop_button));
	ui_readings(w, 20, 2, 280);
	CHECK_SHOWN(window, "Measuring:");
	int counted = w->active_panel->trend->pos_rate[POS_DU].n;
	CHECK(counted > 0);

	ui_click(ui_button(window, "_Pause"));
	CHECK(w->recording && w->run_paused && guided_window_active(w));
	CHECK_SHOWN(window, "Paused: the time of this position does not advance.");
	CHECK(!strcmp(ui_button_text(w->record_button), "Record"));
	int count = w->active_panel->trend->count;
	ui_readings(w, 10, 2, 280);
	CHECK(w->active_panel->trend->count == count);
	CHECK(w->active_panel->trend->pos_rate[POS_DU].n == counted);

	/* Record in the bar goes on, and Pause there pauses it again */
	ui_click(w->record_button);
	CHECK(!w->run_paused);
	CHECK_SHOWN(window, "Settling: 0:10 left");
	ui_click(w->record_button);
	CHECK(w->run_paused);
	CHECK_SHOWN(window, "Paused:");
	ui_click(ui_button(window, "_Continue"));
	CHECK(!w->run_paused);
	CHECK_SHOWN(window, "Settling:");
	ui_readings(w, 2, 2, 280);
	CHECK(w->active_panel->trend->pos_rate[POS_DU].n == counted); // settling, not counted

	/* The position ends with its full time */
	ui_readings(w, 100, 2, 280);
	CHECK_SHOWN(window, "Position 2 of 2");
	CHECK(w->active_panel->trend->pos_rate[POS_DU].n == 60);
	CHECK(w->run_number == 1 && ui_tabs(w) == 1);

	/* Stop ends the measurement also while paused */
	ui_click(ui_button(window, "Start _measuring now"));
	ui_click(ui_button(window, "_Pause"));
	ui_expect("The positions already measured are kept", GTK_RESPONSE_ACCEPT);
	ui_click(ui_button(window, "_Stop…"));
	CHECK(!w->guided_ui && !w->recording && !w->run_paused && ui_tabs(w) == 2);
}

static void test_guided_interrupted(struct main_window *w)
{
	ui_signal(w);
	/* Another lift angle starts the Trend over: the positions measured are gone */
	GtkWidget *window = start_guided(w, 0);
	ui_click(ui_button(window, "Start _measuring now"));
	ui_readings(w, 10, 0, 280);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->la_spin_button), 48);
	ui_readings(w, 1, 0, 280);
	CHECK_SHOWN(window, "The guided measurement stopped");
	CHECK_SHOWN(window, "the positions measured are lost");
	CHECK(w->recording && !guided_window_active(w) && !w->guided_hold);
	CHECK(gtk_widget_get_sensitive(w->record_button));
	ui_click(ui_button(window, "_Close"));
	CHECK(!w->guided_ui);

	/* Another session ends the run. The window, at the end, closes with its button too. */
	window = start_guided(w, 0);
	ui_expect("Save the changes to the current session?", GTK_RESPONSE_REJECT);
	ui_menu(w, "New session");
	run_close(w); // the new session is recording its own run 1
	guided_window_update(w);
	CHECK_SHOWN(window, "The run ended");
	ui_close_window(window);
	CHECK(!w->guided_ui);

	/* The end of the sequence, closed from the title bar: as with Close */
	window = start_guided(w, 0);
	for(int i = 0; i < 2; i++) {
		ui_click(ui_button(window, "Start _measuring now"));
		ui_readings(w, 60, 0, 280);
	}
	CHECK_SHOWN(window, "All the positions are measured");
	int tabs = ui_tabs(w);
	ui_close_window(window);
	CHECK(!w->guided_ui && !w->recording && ui_tabs(w) == tabs + 1);

	/* The report and the session from the last step: the run is closed first, once */
	window = start_guided(w, 0);
	for(int i = 0; i < 2; i++) {
		ui_click(ui_button(window, "Start _measuring now"));
		ui_readings(w, 60, 0, 280);
	}
	CHECK_SHOWN(window, "All the positions are measured");
	tabs = ui_tabs(w);
	ui_expect_do("Export report", GTK_RESPONSE_CANCEL, inspect_guided_report, NULL);
	ui_click(ui_button(window, "_Export report…"));
	CHECK_DIALOGS_DONE();
	CHECK(w->guided_ui && !w->guided_hold && !w->recording && ui_tabs(w) == tabs + 1);
	CHECK_SHOWN(window, "COSC criteria"); // the evaluation stays
	ui_expect("Save session", GTK_RESPONSE_CANCEL);
	ui_click(ui_button(window, "_Save session"));
	CHECK_DIALOGS_DONE();
	CHECK(ui_tabs(w) == tabs + 1);
	ui_click(ui_button(window, "_Close"));
	CHECK(!w->guided_ui && ui_tabs(w) == tabs + 1);
}

/* ---- Audio settings and listening ---- */

#define AUDIO "Audio settings"

enum {
	API,
	DEVICE,
	SAMPLE_RATE,
	OUTPUT
};

static GtkComboBox *audio_combo(int which)
{
	GtkWidget *combo = ui_nth(ui_window(AUDIO), GTK_TYPE_COMBO_BOX, which);
	CHECK(combo);
	return GTK_COMBO_BOX(combo);
}

static void choose_audio(int which, int id)
{
	CHECK(gtk_widget_is_sensitive(GTK_WIDGET(audio_combo(which))));
	char s[16];
	snprintf(s, sizeof(s), "%d", id);
	CHECK(gtk_combo_box_set_active_id(audio_combo(which), s));
}

static int chosen_audio(int which)
{
	const char *id = gtk_combo_box_get_active_id(audio_combo(which));
	return id ? atoi(id) : -1000;
}

static int entries(int which)
{
	return gtk_tree_model_iter_n_children(gtk_combo_box_get_model(audio_combo(which)), NULL);
}

static int audio_restarted(struct main_window *w)
{
	return !w->restart_audio;
}

static int level_shown(const char *line)
{
	char *text = ui_text(ui_window(AUDIO));
	int shown = strstr(text, line) != NULL;
	g_free(text);
	return shown;
}

static int level_is_half(struct main_window *w)
{
	UNUSED(w);
	return level_shown("\n\xE2\x88\x92"
			   "6 dBFS\n");
}

/* The label of that text in root */
static GtkWidget *find_label(GtkWidget *root, const char *text)
{
	for(int i = 0;; i++) {
		GtkWidget *l = ui_nth(root, GTK_TYPE_LABEL, i);
		if(!l || !strcmp(gtk_label_get_text(GTK_LABEL(l)), text)) return l;
	}
}

static int clip_lit(struct main_window *w)
{
	UNUSED(w);
	return gtk_widget_get_opacity(find_label(ui_window(AUDIO), "CLIP")) == 1;
}

static GtkRange *system_scale(void)
{
	return GTK_RANGE(ui_nth(ui_window(AUDIO), GTK_TYPE_SCALE, 0));
}

static int scale_at_40(struct main_window *w)
{
	UNUSED(w);
	return fabs(gtk_range_get_value(system_scale()) - 40) < 0.5;
}

/* Adjust listens to the ticks a while: the input goes on as the condition is asked */
static float adjust_sample;

static void feed_adjust(void)
{
	static float x[2 * 441];
	for(int i = 0; i < 2 * 441; i++)
		x[i] = i % 100 ? 0 : adjust_sample; // a tick now and then, silence between
	pa_fake_feed(x, 441);
}

static int volume_lowered(struct main_window *w)
{
	UNUSED(w);
	feed_adjust();
	return ui_input_volume < 0.39;
}

static int adjust_ended(struct main_window *w)
{
	UNUSED(w);
	feed_adjust();
	return level_shown("Adjusted:");
}

static int no_level(struct main_window *w)
{
	UNUSED(w);
	return level_shown("\n—\n");
}

static void test_audio_input(struct main_window *w)
{
	CHECK_SHOWN(w->audio_button, "Fake mic · ALSA · 44.1 kHz");
	ui_click(w->audio_button);
	GtkWidget *dialog = ui_window(AUDIO);
	CHECK(dialog && audio_settings_is_open(w));
	ui_menu(w, "Audio settings…");
	CHECK(ui_window(AUDIO) == dialog);
	CHECK(chosen_audio(API) == paALSA && entries(API) == 2);
	CHECK(chosen_audio(DEVICE) == 0 && entries(DEVICE) == 3); // two inputs and "Audio file…"
	CHECK(chosen_audio(SAMPLE_RATE) == 44100 && entries(SAMPLE_RATE) == 4);
	CHECK(chosen_audio(OUTPUT) == 1 && entries(OUTPUT) == 1);

	/* Each change is applied at once. The readings of the other input are dropped. */
	ui_signal(w);
	ui_readings(w, 3, 0, 280);
	choose_audio(SAMPLE_RATE, 48000);
	CHECK(w->restart_audio);
	CHECK_SHOWN(dialog, "Opening audio input…");
	ui_wait(w, audio_restarted);
	CHECK(w->nominal_sr == 48000 && pa_fake.input->rate == 48000);
	CHECK(w->active_panel->trend->count == 0);
	CHECK_SHOWN(w->audio_button, "Fake mic · ALSA · 48 kHz");

	/* Another input keeps the rate, if it has it */
	choose_audio(DEVICE, 2);
	ui_wait(w, audio_restarted);
	CHECK(w->audio_device == 2 && pa_fake.input->device == 2 && w->nominal_sr == 48000);
	CHECK(!strcmp(w->audio_device_name, "Fake mono mic"));
	/* The system has no level for this input */
	CHECK_SHOWN(dialog, "The level of this input cannot be changed from here");
	CHECK(!gtk_widget_is_sensitive(GTK_WIDGET(system_scale())));
	/* and otherwise takes the default one */
	pa_fake.rates[3] = 0;
	choose_audio(DEVICE, 0);
	ui_wait(w, audio_restarted);
	CHECK(w->audio_device == 0 && w->nominal_sr == 44100 && entries(SAMPLE_RATE) == 3);

	/* The level meter follows the input */
	static float loud[2 * 4410];
	for(int i = 0; i < 2 * 4410; i++)
		loud[i] = 0.5f;
	for(int i = 0; i < 50; i++)
		pa_fake_feed(loud, 4410);
	ui_wait(w, level_is_half);
	CHECK_SHOWN(dialog, "clipped samples: 0");
	CHECK(gtk_widget_get_opacity(find_label(dialog, "CLIP")) < 1);
	/* A sample at full scale: CLIP lights, and it is counted in each channel */
	static float clipped[2 * 441];
	for(int i = 0; i < 2 * 441; i++)
		clipped[i] = i % 2 ? -1.0f : 1.0f;
	pa_fake_feed(clipped, 441);
	ui_wait(w, clip_lit);
	CHECK_SHOWN(dialog, "Last 5 s: highest 0 dBFS \xC2\xB7 clipped samples: 882");

	/* The level of the input in the system: on the scale, and set from it */
	CHECK(gtk_widget_is_sensitive(GTK_WIDGET(system_scale())));
	CHECK(fabs(gtk_range_get_value(system_scale()) - 50) < 0.5);
	gtk_range_set_value(system_scale(), 30);
	CHECK(fabs(ui_input_volume - 0.3) < 1e-6);
	ui_input_volume = 0.4; // changed in the sound settings of the system
	ui_wait(w, scale_at_40);

	/* Adjust starts from the same level whatever it was, and can be stopped */
	ui_click(ui_button(dialog, "_Adjust"));
	CHECK_SHOWN(dialog, "Adjusting: let the watch tick on the microphone");
	CHECK(!gtk_widget_is_sensitive(GTK_WIDGET(system_scale())));
	CHECK(ui_input_volume == LEVEL_ADJUST_START);
	ui_click(ui_button(dialog, "_Stop"));
	CHECK_NOT_SHOWN(dialog, "Adjusting:");
	CHECK(gtk_widget_is_sensitive(GTK_WIDGET(system_scale())));
	/* Ticks that clip: down by half; then ticks under -12 dBFS (these do not
	 * follow the level): it closes in on the lowest level found over, and keeps the
	 * highest under */
	ui_input_volume = 0.9;
	ui_click(ui_button(dialog, "_Adjust"));
	adjust_sample = 1.0f;
	ui_wait(w, volume_lowered);
	CHECK(fabs(ui_input_volume - (0.02 + 0.5) / 2) < 1e-6);
	adjust_sample = 0.2f; // -14 dBFS
	ui_wait(w, adjust_ended);
	CHECK(ui_input_volume < 0.5 && ui_input_volume >= 0.5 - LEVEL_ADJUST_RESOLUTION);
	CHECK(ui_button(dialog, "_Adjust") && gtk_widget_is_sensitive(GTK_WIDGET(system_scale())));

	/* Another audio system: its default input; it has no output */
	choose_audio(API, paJACK);
	ui_wait(w, audio_restarted);
	CHECK(w->audio_api == paJACK && w->audio_device == 3 && pa_fake.input->device == 3);
	CHECK(!gtk_widget_get_sensitive(GTK_WIDGET(audio_combo(OUTPUT))));
	choose_audio(API, paALSA);
	ui_wait(w, audio_restarted);
	CHECK(w->audio_device == 0);

	/* "Audio file…" asks for a recording; without one, the input stays */
	ui_expect("Import recording", GTK_RESPONSE_CANCEL);
	choose_audio(DEVICE, -100);
	ui_settle();
	CHECK_DIALOGS_DONE();
	CHECK(chosen_audio(DEVICE) == 0 && !w->restart_audio);

	/* Locked on the tab of a snapshot, and during a calibration */
	ui_signal(w);
	ui_click(w->snapshot_button);
	ui_select_tab(w, 1);
	CHECK_SHOWN(dialog, "Input settings are locked on snapshot tabs");
	CHECK(!gtk_widget_get_sensitive(GTK_WIDGET(audio_combo(DEVICE))));
	CHECK(gtk_widget_get_sensitive(GTK_WIDGET(audio_combo(OUTPUT))));
	ui_select_tab(w, 0);
	CHECK(gtk_widget_get_sensitive(GTK_WIDGET(audio_combo(DEVICE))));
	ui_menu(w, "Start calibration");
	CHECK_SHOWN(dialog, "Audio settings are locked during calibration.");
	CHECK(!gtk_widget_get_sensitive(GTK_WIDGET(audio_combo(OUTPUT))));

	gtk_dialog_response(GTK_DIALOG(dialog), GTK_RESPONSE_CLOSE);
	ui_settle();
	CHECK(!ui_window(AUDIO) && !audio_settings_is_open(w));
}

static void test_audio_input_fails(struct main_window *w)
{
	ui_click(w->audio_button);
	GtkWidget *dialog = ui_window(AUDIO);
	/* The chosen input does not open: the default one, and the dialog says so (it would be a
	 * message if it were closed). Two failures: JACK is tried in between. */
	pa_fake.open_failures = 2;
	choose_audio(DEVICE, 2);
	ui_wait(w, audio_restarted);
	CHECK(w->audio_ok && w->audio_device == 0 && chosen_audio(DEVICE) == 0);
	CHECK_SHOWN(dialog, "The chosen input could not be opened; using the default input.");

	/* None opens */
	choose_audio(API, paJACK);
	pa_fake.open_failures = 100;
	ui_wait(w, audio_restarted);
	CHECK(!w->audio_ok);
	CHECK_SHOWN(dialog, "No audio input");
	CHECK_SHOWN(dialog, "Could not open this input. It may be in use or disabled.");
	ui_wait(w, no_level);
	CHECK(!gtk_widget_get_sensitive(GTK_WIDGET(audio_combo(SAMPLE_RATE))));
	CHECK(!gtk_widget_get_sensitive(w->listen_button));

	/* With the dialog closed, a message */
	gtk_window_destroy(GTK_WINDOW(dialog));
	ui_expect("Could not open this input.", GTK_RESPONSE_CLOSE);
	request_audio_restart(w, paALSA, 0, 44100);
	ui_wait(w, audio_restarted);
	CHECK_DIALOGS_DONE();

	/* It is there again */
	pa_fake.open_failures = 0;
	request_audio_restart(w, paALSA, 0, 44100);
	ui_wait(w, audio_restarted);
	CHECK(w->audio_ok && gtk_widget_get_sensitive(w->listen_button));
}

static void no_input_at_start(void)
{
	pa_fake.open_failures = 100;
	ui_expect("No audio input could be opened.", GTK_RESPONSE_ACCEPT);
}

static void test_no_input_at_start(struct main_window *w)
{
	CHECK_DIALOGS_DONE();
	CHECK(!w->audio_ok);
	CHECK(ui_window(AUDIO)); // the answer was to open it
	CHECK_SHOWN(w->audio_button, "No audio input");
}

static void two_outputs(void)
{
	pa_fake.extra_output = 1;
}

static int not_listening(struct main_window *w)
{
	return !w->listen_active;
}

static void test_listening(struct main_window *w)
{
	GtkWidget *listen = w->listen_button;
	/* The first time it warns about the speakers */
	ui_expect("Use headphones for live listening.", GTK_RESPONSE_CANCEL);
	tg_toggle_set(listen, TRUE);
	CHECK(!w->listen_active && !tg_toggle_get(listen) && !pa_fake.output);
	tg_toggle_set(listen, TRUE);
	CHECK(w->listen_active && pa_fake.output && pa_fake.output->device == 1);
	CHECK(!strcmp(ui_button_text(GTK_WIDGET(listen)), "Listening LIVE"));

	ui_click(w->audio_button);
	GtkWidget *dialog = ui_window(AUDIO);
	CHECK_SHOWN(dialog, "Live listening is active.");
	CHECK(entries(OUTPUT) == 2);
	// The second scale: the first is the input level of the system
	gtk_range_set_value(GTK_RANGE(ui_nth(dialog, GTK_TYPE_SCALE, 1)), 40);
	CHECK(fabs(w->listen_volume - 0.4) < 1e-9);

	/* Another output, while listening: it goes on there, and is remembered */
	choose_audio(OUTPUT, 4);
	CHECK(w->listen_active && pa_fake.output->device == 4 && pa_fake.output->active);
	CHECK_TEXT(w->audio_output_device_name, "Fake headphones");
	char *path = ui_path(CONFIG_FILE_NAME), *settings = NULL;
	CHECK(g_file_get_contents(path, &settings, NULL, NULL));
	CHECK_TEXT(settings, "Fake headphones");
	g_free(settings);
	g_free(path);

	/* One that does not open turns it off, with a message */
	pa_fake.open_failures = 100;
	ui_expect("", GTK_RESPONSE_CLOSE);
	choose_audio(OUTPUT, 1);
	CHECK_DIALOGS_DONE();
	CHECK(!w->listen_active && !tg_toggle_get(listen));
	CHECK_SHOWN(dialog, "The selected output could not be opened; live listening is off.");
	ui_expect("", GTK_RESPONSE_CLOSE);
	tg_toggle_set(listen, TRUE);
	CHECK_DIALOGS_DONE();
	CHECK(!w->listen_active && !tg_toggle_get(listen));
	pa_fake.open_failures = 0;

	/* The output fails later (unplugged) */
	tg_toggle_set(listen, TRUE);
	CHECK(w->listen_active);
	pa_fake.output->active = 0;
	ui_expect("Live listening stopped because the selected output failed.", GTK_RESPONSE_CLOSE);
	ui_wait(w, not_listening);
	CHECK_DIALOGS_DONE();

	/* Turned off by hand, and by a change of input */
	tg_toggle_set(listen, TRUE);
	tg_toggle_set(listen, FALSE);
	CHECK(!w->listen_active);
	tg_toggle_set(listen, TRUE);
	choose_audio(DEVICE, 2);
	CHECK(!w->listen_active);
	ui_wait(w, audio_restarted);
}

/* ---- PDF report ---- */

static void inspect_empty_report(GtkWidget *dialog, void *data)
{
	UNUSED(data);
	/* Run 1 is in progress, but nothing was measured in it */
	CHECK(gtk_widget_is_sensitive(ui_button(dialog, "Run 1 (in progress)")));
	CHECK(!gtk_widget_is_sensitive(ui_button(dialog, "Trends")));
	CHECK(!gtk_widget_is_sensitive(ui_button(dialog, "State when exporting")));
	CHECK(!gtk_widget_is_sensitive(ui_button(dialog, "Include the owner")));
}

static void inspect_no_runs(GtkWidget *dialog, void *data)
{
	UNUSED(data);
	CHECK_SHOWN(dialog, "There are no runs in the session.");
	CHECK(!gtk_widget_is_sensitive(ui_button(dialog, "Table of the runs")));
}

static int checked(GtkWidget *dialog, const char *label)
{
	GtkWidget *b = ui_button(dialog, label);
	return gtk_widget_is_sensitive(b) && tg_toggle_get(b);
}

static void toggle(GtkWidget *dialog, const char *label, int active)
{
	tg_toggle_set(ui_button(dialog, label), active);
}

static void inspect_guided_report(GtkWidget *dialog, void *data)
{
	UNUSED(data);
	CHECK_SHOWN(dialog, "Positional evaluation");
	CHECK_SHOWN(dialog, "Final state");
	CHECK_NOT_SHOWN(dialog, "(in progress)");
}

/* Run 2 in progress; run 1 closed, with the snapshots 1.1 and 1.2 */
static void fill_whole_report(GtkWidget *dialog, void *data)
{
	UNUSED(data);
	/* Complete to begin with: every part of every run */
	CHECK(tg_toggle_get(ui_button(dialog, "Complete")));
	CHECK(checked(dialog, "Run 2 (in progress)") && checked(dialog, "Run 1 First"));
	CHECK(checked(dialog, "State when exporting") && checked(dialog, "Final state"));
	CHECK(checked(dialog, "1.1 (DU)") && checked(dialog, "1.2"));
	CHECK(checked(dialog, "Positional evaluation"));
	CHECK(checked(dialog, "Comparison of two runs"));
	CHECK_SHOWN(dialog, "Snapshots 2/2");
	/* Before and After are never the same run: the other side takes the run this one had */
	GtkComboBox *before = GTK_COMBO_BOX(ui_nth(dialog, GTK_TYPE_COMBO_BOX, 0));
	GtkComboBox *after = GTK_COMBO_BOX(ui_nth(dialog, GTK_TYPE_COMBO_BOX, 1));
	CHECK(gtk_combo_box_get_active(before) == 0 && gtk_combo_box_get_active(after) == 1);
	gtk_combo_box_set_active(before, 1);
	CHECK(gtk_combo_box_get_active(after) == 0);
	gtk_combo_box_set_active(after, 1);
	CHECK(gtk_combo_box_get_active(before) == 0);
	/* A box changed by hand: Custom */
	toggle(dialog, "Current state: the real-time tab, frozen when exporting", 1);
	CHECK(tg_toggle_get(ui_button(dialog, "Custom")));
	toggle(dialog, "Include the owner", 1);
}

/* Compact: the first page alone */
static void fill_compact_report(GtkWidget *dialog, void *data)
{
	UNUSED(data);
	ui_click(ui_button(dialog, "Compact"));
	CHECK(checked(dialog, "Run 1 First") && checked(dialog, "Table of the runs"));
	CHECK(!checked(dialog, "Trends") && !checked(dialog, "Final state"));
	CHECK(!checked(dialog, "1.1 (DU)"));
	CHECK_SHOWN(dialog, "Snapshots 0/2");
	toggle(dialog, "1.2", 1); // one snapshot after all
	CHECK(tg_toggle_get(ui_button(dialog, "Custom")) && checked(dialog, "1.2"));
	CHECK_SHOWN(dialog, "Snapshots 1/2");
	ui_click(ui_button(dialog, "Check all"));
	CHECK_SHOWN(dialog, "Snapshots 2/2");
	ui_click(ui_button(dialog, "Uncheck all"));
	CHECK_SHOWN(dialog, "Snapshots 0/2");
}

static void fill_short_report(GtkWidget *dialog, void *data)
{
	UNUSED(data);
	toggle(dialog, "Run 1 First", 0);
	CHECK(!gtk_widget_is_sensitive(ui_button(dialog, "1.2"))); // its parts go with it
	CHECK(!checked(dialog, "Comparison of two runs"));	   // and the comparison: one run left
	toggle(dialog, "Table of the runs", 0);
	toggle(dialog, "Monochrome", 1);
}

static long pdf_size(const char *path)
{
	char *data = NULL;
	gsize size = 0;
	CHECK(g_file_get_contents(path, &data, &size, NULL));
	CHECK(size > 1000 && !memcmp(data, "%PDF-", 5));
	g_free(data);
	return (long)size;
}

static void check_suggestion(GtkWidget *chooser, void *data)
{
	char *name = gtk_file_chooser_get_current_name(GTK_FILE_CHOOSER(chooser));
	CHECK_TEXT(name, data);
	g_free(name);
}

static void test_report(struct main_window *w)
{
	ui_expect_do("Export report", GTK_RESPONSE_CANCEL, inspect_empty_report, NULL);
	ui_menu(w, "Export report…");
	ui_click(w->stop_button); // nothing to keep: no tab
	CHECK(ui_tabs(w) == 1);
	ui_expect_do("Export report", GTK_RESPONSE_CANCEL, inspect_no_runs, NULL);
	ui_menu(w, "Export report…");
	CHECK_DIALOGS_DONE();

	ui_menu(w, "New session");
	ui_signal(w);
	ui_readings(w, 70, 2, 280);
	set_live_position(w, POS_DU);
	ui_click(w->snapshot_button);
	set_live_position(w, POS_NONE);
	ui_click(w->snapshot_button);
	ui_click(w->stop_button);
	ui_select_tab(w, 1);
	gtk_editable_set_text(GTK_EDITABLE(w->snapshot_name_entry), "First");
	ui_select_tab(w, 0);
	ui_click(w->record_button);
	ui_readings(w, 5, 2, 280);
	w->project.owner = strdup("Somebody");
	w->project.title = strdup("Service");

	char *whole = ui_path("whole.pdf"), *part = ui_path("part"), *part_pdf = ui_path("part.pdf");
	ui_expect_do("Export report", GTK_RESPONSE_ACCEPT, fill_whole_report, NULL);
	ui_expect_file("Export report", whole);
	ui_menu(w, "Export report…");
	CHECK_DIALOGS_DONE();
	long whole_size = pdf_size(whole);

	/* The extension is added. Less is chosen: less is written. */
	ui_expect_do("Export report", GTK_RESPONSE_ACCEPT, fill_short_report, NULL);
	ui_expect_file("Export report", part);
	ui_menu(w, "Export report…");
	CHECK_DIALOGS_DONE();
	CHECK(pdf_size(part_pdf) < whole_size);

	/* The first page alone */
	char *compact = ui_path("compact.pdf");
	ui_expect_do("Export report", GTK_RESPONSE_ACCEPT, fill_compact_report, NULL);
	ui_expect_file("Export report", compact);
	ui_menu(w, "Export report…");
	CHECK_DIALOGS_DONE();
	CHECK(pdf_size(compact) < pdf_size(part_pdf));
	g_free(compact);

	/* The name suggested; cancelled there, nothing is written */
	ui_expect("Export report", GTK_RESPONSE_ACCEPT);
	ui_expect_do("Export report", GTK_RESPONSE_CANCEL, check_suggestion, "Service.pdf");
	ui_menu(w, "Export report…");

	/* Not replaced without asking */
	g_file_set_contents(part_pdf, "mine", -1, NULL);
	ui_expect("Export report", GTK_RESPONSE_ACCEPT);
	ui_expect_file("Export report", part_pdf);
	ui_expect("already exists", GTK_RESPONSE_CANCEL);
	ui_menu(w, "Export report…");
	CHECK_DIALOGS_DONE();
	char *kept = NULL;
	CHECK(g_file_get_contents(part_pdf, &kept, NULL, NULL) && !strcmp(kept, "mine"));
	g_free(kept);

	/* A folder that does not exist */
	char *nowhere = ui_path("missing/report.pdf");
	ui_expect("Export report", GTK_RESPONSE_ACCEPT);
	ui_expect_file("Export report", nowhere);
	ui_expect("The report could not be written.", GTK_RESPONSE_CLOSE);
	ui_menu(w, "Export report…");
	CHECK_DIALOGS_DONE();
	g_free(nowhere);
	g_free(part_pdf);
	g_free(part);
	g_free(whole);
}

int main(void)
{
	ui_init();
	ui_run("positional evaluation", test_positional);
	ui_run("guided measurement, complete", test_guided_complete);
	ui_run("guided measurement, settling and stop", test_guided_settling_and_stop);
	ui_run("guided measurement, paused", test_guided_pause);
	ui_run("guided measurement, interrupted", test_guided_interrupted);
	ui_run("audio input", test_audio_input);
	ui_run("audio input that does not open", test_audio_input_fails);
	ui_before_start = no_input_at_start;
	ui_run("no audio input at the start", test_no_input_at_start);
	ui_before_start = two_outputs;
	ui_run("live listening", test_listening);
	ui_before_start = NULL;
	ui_run("PDF report", test_report);
	ui_finish();
	return 0;
}
