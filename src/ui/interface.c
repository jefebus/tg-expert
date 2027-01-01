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

/* The main window: the computing thread, the timers, the controls of the top bar and the audio and calibration requests.
 * See interface_internal.h for what the files of the window share. */

#include "interface_internal.h"

static void kill_computer(struct main_window *w);
static void recompute(struct main_window *w);
static void update_sensitivity(struct main_window *w);
static gboolean watch_audio_monitor(struct main_window *w);
static void computer_callback(void *w);

/* What the core's error() does in the window: a line on stderr and a dialog
 * (registered in interface_application_new()) */
static void show_error_dialog(const char *message)
{
	fprintf(stderr, "%s\n", message);

#ifdef DEBUG
	if(testing) return;
#endif

	tg_message(NULL, GTK_MESSAGE_ERROR, message, NULL);
}

void refresh_results(struct main_window *w)
{
	w->active_snapshot->bph = w->bph;
	w->active_snapshot->la = w->la;
	w->active_snapshot->cal = w->cal;
	compute_results(w->active_snapshot);
	delete_range_update(w);
}

/* The bph in a combo box made by bph_combo_new(): 0 for "auto" or any text
 * that is not a valid bph */
int bph_combo_value(GtkWidget *combo)
{
	char *s = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(combo));
	if(!s) return -1;
	char *t;
	int n = (int)strtol(s, &t, 10);
	int bph = *t || n < MIN_BPH || n > MAX_BPH ? 0 : n;
	g_free(s);
	return bph;
}

/* The bph, lift angle and cal of the top bar. A change that starts a long
 * Trend over is asked first (run_confirm_trend_reset); on Cancel the control
 * shows the setting in use again. */

static const struct trend *live_trend(struct main_window *w)
{
	return w->active_panel->trend;
}

static void apply_bph(struct main_window *w, void *bph)
{
	w->bph = GPOINTER_TO_INT(bph);
	refresh_results(w);
	tg_queue_draw_tree(w->notebook);
	watch_sync_selection(w);
}

static void restore_bph(struct main_window *w, void *bph)
{
	UNUSED(bph);
	w->settings_restoring++;
	set_bph_combo(w, w->bph);
	w->settings_restoring--;
}

void handle_bph_change(GtkComboBox *b, struct main_window *w)
{
	// A saved watch sets its bph itself (watch_apply), once asked
	if(!w->controls_active || w->settings_restoring || w->watch_updating) return;
	int bph = bph_combo_value(GTK_WIDGET(b));
	if(bph < 0 || bph == w->bph) return;
	// "auto" keeps the Trend while it guesses the same rate
	if(bph && bph != live_trend(w)->bph)
		run_confirm_trend_reset(w, apply_bph, restore_bph, GINT_TO_POINTER(bph), NULL);
	else
		apply_bph(w, GINT_TO_POINTER(bph));
}

static void apply_la(struct main_window *w, void *la)
{
	w->la = *(double *)la;
	refresh_results(w);
	tg_queue_draw_tree(w->notebook);
	watch_sync_selection(w);
}

static void restore_la(struct main_window *w, void *la)
{
	UNUSED(la);
	w->settings_restoring++;
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->la_spin_button), w->la);
	w->settings_restoring--;
}

void handle_la_change(GtkSpinButton *b, struct main_window *w)
{
	if(!w->controls_active || w->settings_restoring || w->watch_updating) return;
	double la = gtk_spin_button_get_value(b);
	if(la < MIN_LA || la > MAX_LA) la = DEFAULT_LA;
	if(la == w->la) return;
	double *value = g_new(double, 1);
	*value = la;
	if(la != live_trend(w)->la)
		run_confirm_trend_reset(w, apply_la, restore_la, value, g_free);
	else {
		apply_la(w, value);
		g_free(value);
	}
}

/* An editable list of beat rates: "auto" (0) and the presets */
GtkWidget *bph_combo_new(void)
{
	GtkWidget *combo = gtk_combo_box_text_new_with_entry();
	gtk_editable_set_width_chars(GTK_EDITABLE(gtk_combo_box_get_child(GTK_COMBO_BOX(combo))), 6);
	/* TRANSLATORS: first entry of the beats-per-hour list: the program detects the beat rate by itself. Short.
	 * The program reads the entry back as a number and treats any non-numeric text as "auto". */
	gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), _("auto"));
	for(int i = 0; preset_bph[i]; i++) {
		char s[32];
		sprintf(s, "%d", preset_bph[i]);
		gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), s);
	}
	return combo;
}

/* Show bph in a combo box made by bph_combo_new(): a preset entry, "auto" (0) or custom text */
void bph_combo_show(GtkWidget *combo, int bph)
{
	int i, current = 0;
	for(i = 0; preset_bph[i]; i++) {
		if(bph == preset_bph[i]) {
			current = i + 1;
			break;
		}
	}
	if(current || bph == 0)
		gtk_combo_box_set_active(GTK_COMBO_BOX(combo), current);
	else {
		char s[32];
		sprintf(s, "%d", bph);
		GtkEntry *e = GTK_ENTRY(gtk_combo_box_get_child(GTK_COMBO_BOX(combo)));
		gtk_editable_set_text(GTK_EDITABLE(e), s);
	}
}

void set_bph_combo(struct main_window *w, int bph)
{
	bph_combo_show(w->bph_combo_box, bph);
}

/* The remembered watch and the matching of a watch are in config.c */

static void apply_cal(struct main_window *w, void *cal)
{
	w->cal = GPOINTER_TO_INT(cal);
	refresh_results(w);
	tg_queue_draw_tree(w->notebook);
}

static void restore_cal(struct main_window *w, void *cal)
{
	UNUSED(cal);
	w->settings_restoring++;
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->cal_spin_button), w->cal);
	w->settings_restoring--;
}

void handle_cal_change(GtkSpinButton *b, struct main_window *w)
{
	if(!w->controls_active || w->settings_restoring) return;
	int cal = gtk_spin_button_get_value(b);
	if(cal == w->cal) return;
	if(cal != live_trend(w)->cal)
		run_confirm_trend_reset(w, apply_cal, restore_cal, GINT_TO_POINTER(cal), NULL);
	else
		apply_cal(w, GINT_TO_POINTER(cal));
}

/* Restart audio with another audio system, input device or sample rate.
 * The change is applied when the computation thread has stopped, in
 * computer_terminated(). Used by the audio settings dialog. */
static int audio_restart_possible(struct main_window *w)
{
	return w->controls_active && !w->calibrate && !w->calibration_stop_pending &&
		!w->restart_audio && !w->restart_algorithm;
}

struct audio_request {
	int api, device, rate;
};

static void audio_restart_now(struct main_window *w, void *data)
{
	struct audio_request *r = data;
	int api = r->api, device = r->device, rate = r->rate;
	if(!audio_restart_possible(w)) return;
	if(w->listen_active) {
		stop_audio_monitor();
		w->listen_active = 0;
		audio_settings_update(w);
	}
	w->pending_audio_api = api;
	w->pending_audio_device = device;
	w->pending_audio_rate = rate;
	w->restart_audio = 1;
	w->audio_message = NULL;
	update_sensitivity(w);

	lock_computer(w->computer);
	if(w->computer->recompute >= 0) kill_computer(w);
	unlock_computer(w->computer);
}

/* Cancelled: the audio settings show the input in use again */
static void restore_audio(struct main_window *w, void *data)
{
	UNUSED(data);
	audio_settings_update(w);
}

void request_audio_restart(struct main_window *w, int api, int device, int rate)
{
	if(!audio_restart_possible(w)) return;
	struct audio_request *r = g_new(struct audio_request, 1);
	*r = (struct audio_request){api, device, rate};
	// Readings from another input are not comparable: the Trend starts over
	run_confirm_trend_reset(w, audio_restart_now, restore_audio, r, g_free);
}

/* Use a recording (TG-07) as the audio input, through the same restart as
 * request_audio_restart(). channel is the one analysed, or AUDIO_FILE_MIX;
 * cal is the calibration of the sound card it was recorded with.
 * Returns 1, doing nothing, while calibrating or restarting. */
int request_audio_file(struct main_window *w, const char *path, int channel, int cal)
{
	if(!path || w->calibrate || w->calibration_stop_pending || w->restart_audio ||
		w->restart_algorithm)
		return 1;
	if(w->listen_active) {
		pause_audio_monitor();
		w->listen_active = 0;
	}
	g_free(w->pending_audio_file);
	w->pending_audio_file = g_strdup(path);
	w->pending_audio_file_channel = channel;
	w->pending_audio_file_cal = cal < MIN_CAL ? MIN_CAL : cal > MAX_CAL ? MAX_CAL
									    : cal;
	w->restart_audio = 1;
	w->audio_message = NULL;
	update_sensitivity(w);

	lock_computer(w->computer);
	if(w->computer->recompute >= 0) kill_computer(w);
	unlock_computer(w->computer);
	return 0;
}

gboolean output_cal(GtkSpinButton *spin, gpointer data)
{
	UNUSED(data);
	GtkAdjustment *adj;
	gchar *text;
	int value;

	adj = gtk_spin_button_get_adjustment(spin);
	value = (int)gtk_adjustment_get_value(adj);
	text = g_strdup_printf("%c%d.%d", value < 0 ? '-' : '+', abs(value) / 10, abs(value) % 10);
	gtk_editable_set_text(GTK_EDITABLE(spin), text);
	g_free(text);

	return TRUE;
}

gboolean input_cal(GtkSpinButton *spin, double *val, gpointer data)
{
	UNUSED(data);
	double x = 0;
	sscanf(gtk_editable_get_text(GTK_EDITABLE(spin)), "%lf", &x);
	int n = round(x * 10);
	if(n < MIN_CAL) n = MIN_CAL;
	if(n > MAX_CAL) n = MAX_CAL;
	*val = n;

	return TRUE;
}

static void on_shutdown(GApplication *app, void *p)
{
	UNUSED(p);
	debug("Main loop has terminated\n");
	struct main_window *w = g_object_get_data(G_OBJECT(app), "main-window");
	// The feeder of a recording must not reach w once it is freed
	audio_file_set_cycle_trigger(NULL, NULL);
	if(w) {
		save_config(w);
		if(w->computer) computer_destroy(w->computer);
		op_destroy(w->active_panel);
		if(w->last_live) snapshot_destroy(w->last_live);
		free(w->run_notes);
		free(w->run_name);
		project_metadata_free(&w->project);
		g_free(w->session_path);
		notes_panel_free(w->notes);
		close_config(w);
		g_free(w->audio_device_name);
		g_free(w->audio_output_device_name);
		g_free(w->pending_audio_file);
		free(w);
	}
	audio_file_close();
	terminate_portaudio();
}

/* The cal in use and in the top bar (its change handler only applies it
 * on the real-time tab) */
static void set_cal_shown(struct main_window *w, int cal)
{
	w->cal = cal;
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->cal_spin_button), cal);
}

static void remove_runtime_timers(struct main_window *w)
{
	if(w->kick_timeout) {
		g_source_remove(w->kick_timeout);
		w->kick_timeout = 0;
	}
	if(w->save_timeout) {
		g_source_remove(w->save_timeout);
		w->save_timeout = 0;
	}
	session_recovery_stop(w);
}

static void startup_audio_answered(GtkWidget *dialog, int response, void *w)
{
	UNUSED(dialog);
	if(response == GTK_RESPONSE_ACCEPT) audio_settings_open(w);
}

/* Shown once at startup when no input could be opened, with a way to fix it */
static void startup_audio_warning(struct main_window *w)
{
	GtkWidget *dialog = gtk_message_dialog_new(GTK_WINDOW(w->window),
		GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_WARNING,
		GTK_BUTTONS_NONE, _("No audio input could be opened."));
	gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dialog),
		_("Choose an audio system and input device in the audio settings, "
		  "or check the system's microphone settings."));
	gtk_dialog_add_buttons(GTK_DIALOG(dialog), _("_Close"), GTK_RESPONSE_CLOSE,
		_("_Audio settings…"), GTK_RESPONSE_ACCEPT, NULL);
	gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_ACCEPT);
	tg_dialog_open(dialog, startup_audio_answered, w, NULL);
}

/* One attempt to open the audio input. Errors are collected by the caller. */
static int open_audio(int device, int rate, double *real_sr)
{
	int nominal = rate;
	terminate_portaudio();
	set_audio_input_device(device);
	set_audio_sample_rate(rate);
	*real_sr = rate;
	return start_portaudio(&nominal, real_sr);
}

/* Without an input. PortAudio stays initialized so that devices can still be listed. */
static void no_input_opened(struct main_window *w)
{
	w->audio_device = AUDIO_DEVICE_DEFAULT;
	w->nominal_sr = PA_SAMPLE_RATE;
}

/* Analyse with c, whose results are shown by refresh() */
static void use_computer(struct main_window *w, struct computer *c)
{
	w->computer = c;
	c->callback = computer_callback;
	c->callback_data = w;
	audio_file_set_cycle_trigger(file_cycle_trigger, w);
}

/* The recording chosen becomes the input. Returns whether it could be
 * opened; if not, the device input is opened again. */
static int open_pending_recording(struct main_window *w, int was_file)
{
	char *message = NULL;
	int failed = audio_file_open(
		w->pending_audio_file, w->pending_audio_file_channel, &message);
	g_free(w->pending_audio_file);
	w->pending_audio_file = NULL;
	if(failed) {
		error("%s", message ? message : _("The recording could not be opened."));
		g_free(message);
		return 0;
	}
	/* The device settings (pending_audio_*) and its cal are kept, to go
	 * back to them */
	if(!was_file) w->device_cal = w->cal;
	set_cal_shown(w, w->pending_audio_file_cal);
	w->nominal_sr = audio_file_get_info()->sample_rate;
	w->audio_ok = 1;
	w->restart_audio = 0;
	w->file_end_pending = 0;
	w->file_end_handled = 0;
	/* The recording is a new run from its start; the run in progress, from
	 * the previous input, goes to its tab */
	if(w->recording) run_close(w);
	// Named after the recording (run_name_from_recording)
	run_start_new(w, next_run_number(w));
	return 1;
}

/* An input as asked for, else the same at the default rate, else the
 * default input. Returns nonzero if none could be opened. */
static int open_requested_input(int device, int rate)
{
	double real_sr;
	int failed = open_audio(device, rate, &real_sr);
	if(failed && rate != AUDIO_SAMPLE_RATE_AUTOMATIC && rate != PA_SAMPLE_RATE)
		failed = open_audio(device, PA_SAMPLE_RATE, &real_sr);
	if(failed && device != AUDIO_DEVICE_DEFAULT)
		failed = open_audio(AUDIO_DEVICE_DEFAULT,
			rate == AUDIO_SAMPLE_RATE_AUTOMATIC ? AUDIO_SAMPLE_RATE_AUTOMATIC
							    : PA_SAMPLE_RATE,
			&real_sr);
	return failed;
}

/* The input now in use, and a message if it is not the one asked for */
static void requested_input_opened(struct main_window *w, int device, int rate)
{
	w->audio_device = get_audio_input_device();
	w->nominal_sr = get_audio_sample_rate();
	const char *name = get_audio_input_device_name();
	g_free(w->audio_device_name);
	w->audio_device_name = g_strdup(name ? name : "");
	/* A request for the default input is met by whichever device that is */
	if(device != AUDIO_DEVICE_DEFAULT && w->audio_device != device)
		w->audio_message =
			_("The chosen input could not be opened; using the default input.");
	else if(rate != AUDIO_SAMPLE_RATE_AUTOMATIC && w->nominal_sr != rate)
		w->audio_message = _("The chosen rate is not available; using the default rate.");
}

/* Change to the input asked for in w->pending_audio_* */
static void restart_audio_input(struct main_window *w, int was_file)
{
	/* A device input replaces the recording, whose run ends here */
	if(was_file) {
		if(w->recording) run_close(w);
		set_cal_shown(w, w->device_cal);
	}
	audio_file_close();
	int device = w->pending_audio_device;
	int rate = w->pending_audio_rate;
	if(w->pending_audio_api != w->audio_api) {
		device = AUDIO_DEVICE_DEFAULT;
		rate = AUDIO_SAMPLE_RATE_AUTOMATIC;
	}
	/* The audio system changes even if no device can be opened,
	 * so that the settings dialog lists its devices */
	w->audio_api = w->pending_audio_api;
	set_audio_api(w->audio_api);
	set_audio_input_device_name(NULL);
	/* Collect errors from the attempts and report once at the end */
	set_audio_errors_quiet(1);
	w->audio_ok = !open_requested_input(device, rate);
	set_audio_errors_quiet(0);

	if(w->audio_ok) {
		requested_input_opened(w, device, rate);
	} else {
		no_input_opened(w);
		w->audio_message = _("Could not open this input. It may be in use or disabled.");
	}
	w->pending_audio_device = w->audio_device;
	w->pending_audio_rate = w->nominal_sr;
	w->restart_audio = 0;
	/* Readings from another input are not comparable */
	trend_reset(w->active_panel->trend);
	/* The settings dialog shows the result itself */
	if(w->audio_message && !audio_settings_is_open(w)) error("%s", w->audio_message);
}

/* The analysis ended to start again with another input or algorithm */
static void restart_computer(struct main_window *w)
{
	debug("Restarting computer");

	int algorithm_changed = w->restart_algorithm;
	if(algorithm_changed) {
		computer_join(w->computer);
		algorithm_settings_load(w);
	}

	int was_file = audio_file_is_open();
	int play_file = w->restart_audio && w->pending_audio_file &&
		open_pending_recording(w, was_file);
	if(w->restart_audio) restart_audio_input(w, was_file);

	struct computer *c =
		start_computer(w->nominal_sr, w->bph, w->la, w->cal, w->is_light);
	if(!c) {
		remove_runtime_timers(w);
		w->zombie = 1;
		error(_("Failed to restart computation thread"));
		tg_window_destroy(w->window);
		return;
	}
	computer_destroy(w->computer);
	w->active_panel->computer = c;
	use_computer(w, c);

	if(algorithm_changed) {
		trend_reset(w->active_panel->trend);
		refresh(w);
	}
	w->restart_algorithm = 0;
	recompute(w);
	update_sensitivity(w);
	if(play_file) audio_file_play();
	file_player_update(w);
}

static guint computer_terminated(struct main_window *w)
{
	/* The old computer is destroyed below: a recording at maximum speed
	 * waits until the new one is set */
	audio_file_set_cycle_trigger(NULL, NULL);
	if(w->zombie) {
		debug("Closing main window\n");
		tg_window_destroy(w->window);
	} else {
		restart_computer(w);
	}
	return FALSE;
}

static void computer_quit(void *w)
{
	g_idle_add((GSourceFunc)computer_terminated, w);
}

static void kill_computer(struct main_window *w)
{
	w->computer->recompute = -1;
	w->computer->callback = computer_quit;
	w->computer->callback_data = w;
}

static gboolean quit(struct main_window *w)
{
	remove_runtime_timers(w);
	// A normal end: the changes were saved or discarded on purpose
	session_recovery_forget(w);
	keep_awake(w, 0);
	w->zombie = 1;
	if(w->computer) {
		lock_computer(w->computer);
		kill_computer(w);
		unlock_computer(w->computer);
	} else {
		tg_window_destroy(w->window);
	}
	return FALSE;
}

/* The unsaved changes answered (saved or discarded): the program ends */
static void quit_if_ok(struct main_window *w, int ok, void *data)
{
	UNUSED(data);
	if(ok && !w->zombie) quit(w);
}

gboolean delete_event(GtkWindow *window, gpointer w)
{
	UNUSED(window);
	debug("Received delete event\n");
	struct main_window *mw = w;
	if(!mw->zombie) session_confirm_discard(mw, quit_if_ok, NULL, NULL);
	return TRUE; // closed by quit(), once the unsaved changes are answered
}

void handle_quit(GtkWidget *m, struct main_window *w)
{
	UNUSED(m);
	if(!w->zombie) session_confirm_discard(w, quit_if_ok, NULL, NULL);
}

static void recompute(struct main_window *w)
{
	w->computer_timeout = 0;
	/* A recording at maximum speed asks for each cycle itself
	 * (file_cycle_trigger); the settings are still passed on */
	int run = !audio_file_max_speed_running();
	lock_computer(w->computer);
	if(w->computer->recompute >= 0) {
		if(w->is_light != w->computer->actv->is_light) {
			kill_computer(w);
		} else {
			w->computer->bph = w->bph;
			w->computer->la = w->la;
			w->computer->calibrate = w->calibrate;
			if(run) w->computer->recompute = 1;
		}
	}
	unlock_computer(w->computer);
}

static guint kick_computer(struct main_window *w)
{
	watch_audio_monitor(w);
	op_update_settling_status(w->active_panel);
	file_check_end(w);
	file_player_update(w);
	w->computer_timeout++;
	if(w->calibrate && w->computer_timeout < 10) {
		return TRUE;
	} else {
		recompute(w);
		return TRUE;
	}
}

/* The position selector: measurements loaded from a session file, and closed
 * runs, keep their position (any run or snapshot can still be named, after its
 * number); on the real-time tab the guided measurement sets the position */
void update_position_combo(struct main_window *w)
{
	if(!w->notebook || !w->snapshot_position_combo) return;
	int p = gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook));
	GtkWidget *panel = p >= 0 ? gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), p) : NULL;
	struct output_panel *op = panel ? g_object_get_data(G_OBJECT(panel), "op-pointer") : NULL;
	// A run may have several positions (its Trend has them): it has none to edit
	int locked = op ? op->snst->saved_state ||
			GPOINTER_TO_INT(g_object_get_data(G_OBJECT(panel), "from-file"))
			: test_window_active(w);
	gtk_widget_set_sensitive(w->snapshot_position_combo, !locked);
}

/* Apply widget sensitivity from controls_active (real-time tab shown) and calibrate */
/* For the controls that may not exist yet */
static void set_sensitive(GtkWidget *control, int sensitive)
{
	if(control) gtk_widget_set_sensitive(control, sensitive);
}

static int calibration_locked(const struct main_window *w)
{
	return w->calibrate || w->calibration_stop_pending;
}

/* The settings of the top bar, only for the real-time tab */
static void update_settings_controls(struct main_window *w)
{
	int settings = w->controls_active && !calibration_locked(w) && !w->restart_algorithm;
	watch_update_buttons(w);
	gtk_widget_set_sensitive(w->bph_combo_box, settings);
	gtk_widget_set_sensitive(w->la_spin_button, settings);
	gtk_widget_set_sensitive(w->cal_spin_button, settings);
	set_sensitive(w->listen_button, w->audio_ok && !w->restart_audio);
	// The audio settings dialog locks itself when audio cannot be changed
	audio_settings_update(w);
}

/* Always allow stopping a running calibration, whichever tab is shown;
 * a guided measurement or a power reserve test controls the run, and
 * calibration would stop it */
static void update_calibration_controls(struct main_window *w, int guided)
{
	int allowed = (w->controls_active || w->calibrate) && !w->restart_algorithm &&
		!w->calibration_stop_pending && !w->algorithm_dialog && !guided;
	action_set_enabled(w->cal_action, allowed);
	calibration_menu_update(w);
	if(w->active_panel) set_sensitive(w->active_panel->calibration_stop_button, allowed);
}

/* What starts or ends a run */
static void update_run_controls(struct main_window *w, int unlocked, int guided)
{
	action_set_enabled(w->new_session_action, unlocked);
	action_set_enabled(w->open_action, unlocked);
	action_set_enabled(w->recent_action, unlocked);
	action_set_enabled(w->open_recording_action,
		unlocked && !w->restart_audio && !w->restart_algorithm && !guided);
	file_player_update(w);
	// A guided measurement lets Pause, and Record after it, stop the time of a position
	set_sensitive(w->record_button, unlocked && (!guided || guided_window_can_pause(w)));
	set_sensitive(w->stop_button, unlocked && !guided && w->recording);
	mark_update(w);
}

/* Their positions are physical: not with a recording as the input; one test at a time */
static void update_test_actions(struct main_window *w, int unlocked)
{
	int guided = guided_window_active(w), reserve = reserve_window_active(w);
	int can_start = !audio_file_is_open() && !guided && !reserve;
	action_set_enabled(w->guided_action, unlocked && (guided || can_start));
	action_set_enabled(w->reserve_action, unlocked && (reserve || can_start));
}

static void update_document_actions(struct main_window *w, int unlocked)
{
	action_set_enabled(w->algorithm_action,
		unlocked && !w->restart_audio && !w->restart_algorithm && !w->algorithm_dialog);
	action_set_enabled(w->save_action, unlocked);
	action_set_enabled(w->save_as_action, unlocked);
	if(w->export_action)
		action_set_enabled(
			w->export_action, menu_item_wanted(w->export_action) && unlocked);
	action_set_enabled(w->report_action, unlocked);
	delete_update(w);
}

/* Apply widget sensitivity from controls_active (real-time tab shown) and
 * calibrate: most menu entries are locked while calibrating (Quit stays
 * available) */
static void update_sensitivity(struct main_window *w)
{
	int unlocked = !calibration_locked(w);
	int guided = test_window_active(w);
	update_settings_controls(w);
	update_calibration_controls(w, guided);
	update_run_controls(w, unlocked, guided);
	update_test_actions(w, unlocked);
	update_position_combo(w);
	/* Readings of the live Trend are not deleted while calibrating, nor during a
	 * guided measurement, which counts them (TG-45) */
	if(w->active_panel) op_set_trend_editing(w->active_panel, unlocked && !guided);
	update_document_actions(w, unlocked);
}

void algorithm_dialog_state_changed(struct main_window *w)
{
	if(gtk_widget_in_destruction(w->window)) {
		algorithm_trace_enable(0);
		return;
	}
	op_set_algorithm_diagnostics(w->active_panel, w->algorithm_dialog != NULL);
	update_sensitivity(w);
}

void interface_update_sensitivity(struct main_window *w)
{
	update_sensitivity(w);
}

void handle_calibrate(GtkWidget *b, struct main_window *w)
{
	UNUSED(b);
	if(test_window_active(w)) return;
	w->calibration_stop_pending = w->calibrate;
	w->calibrate = !w->calibrate;
	update_sensitivity(w);
	recompute(w);
}

static void handle_stop_calibration(GtkButton *button, struct main_window *w)
{
	UNUSED(button);
	handle_calibrate(NULL, w);
}

static void start_listening(struct main_window *w);

/* The warning about headphones, answered: listening starts on Continue */
static void listen_warning_answered(GtkWidget *dialog, int response, void *data)
{
	UNUSED(dialog);
	struct main_window *w = data;
	if(response != GTK_RESPONSE_ACCEPT) {
		w->listen_active = 0;
		audio_settings_update(w);
		return;
	}
	start_listening(w);
}

void handle_listen_toggled(GtkToggleButton *button, struct main_window *w)
{
	if(w->listen_updating) return;
	if(!gtk_toggle_button_get_active(button)) {
		pause_audio_monitor();
		w->listen_active = 0;
		audio_settings_update(w);
		return;
	}
	// The first time, a warning about headphones comes first
	if(!w->listen_warning_shown) {
		GtkWidget *dialog = gtk_message_dialog_new(GTK_WINDOW(w->window),
			GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_WARNING,
			GTK_BUTTONS_NONE,
			_("Use headphones for live listening. Speakers can feed back into the microphone; "
			  "TG-Expert cannot detect whether headphones are connected."));
		gtk_dialog_add_buttons(GTK_DIALOG(dialog), _("_Cancel"), GTK_RESPONSE_CANCEL,
			_("_Continue"), GTK_RESPONSE_ACCEPT, NULL);
		gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_CANCEL);
		w->listen_warning_shown = 1;
		tg_dialog_open(dialog, listen_warning_answered, w, NULL);
		return;
	}
	start_listening(w);
}

/* Live listening through the output device of the audio settings */
static void start_listening(struct main_window *w)
{
	char *message = NULL;
	if(!w->audio_ok ||
		start_audio_monitor(get_audio_output_device(), w->listen_volume, &message)) {
		w->listen_active = 0;
		w->audio_message = _("Live listening could not be started.");
		audio_settings_update(w);
		if(message) {
			error("%s", message);
			g_free(message);
		} else
			error("%s", w->audio_message);
		return;
	}
	w->audio_message = NULL;
	w->listen_active = 1;
	audio_settings_update(w);
}

static gboolean watch_audio_monitor(struct main_window *w)
{
	if(!w->listen_active) return !w->zombie;
	int status = audio_monitor_status();
	if(status == 1) return TRUE;
	stop_audio_monitor();
	w->listen_active = 0;
	w->audio_message = _("Live listening stopped because the selected output failed. "
			     "Select an available output and activate listening again.");
	audio_settings_update(w);
	error("%s", w->audio_message);
	return !w->zombie;
}

static void format_calibration_value(int value, char *buffer, size_t size)
{
	snprintf(buffer, size, "%s%d.%d", value < 0 ? "\xE2\x88\x92" : "+", abs(value) / 10, abs(value) % 10);
}

static void apply_calibration_value(struct main_window *w, int value, gboolean persist)
{
	w->cal = value;
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->cal_spin_button), value);
	if(w->controls_active) {
		refresh_results(w);
		tg_queue_draw_tree(w->notebook);
	}

	if(persist) {
		GError *error = NULL;
		if(!save_config_checked(w, &error)) {
			gchar *text = g_strdup_printf(
				_("The correction was applied in memory but could not be saved:\n%s"),
				error->message);
			tg_message(GTK_WINDOW(w->window), GTK_MESSAGE_ERROR, text, NULL);
			g_free(text);
			g_error_free(error);
		}
	}
}

/* The provisional estimate of a calibration stopped early, and the window */
struct calibration_question {
	struct main_window *w;
	int estimate;
};

static void provisional_calibration_answered(GtkWidget *dialog, int response, void *data)
{
	UNUSED(dialog);
	struct calibration_question *q = data;
	if(response == GTK_RESPONSE_ACCEPT && !q->w->zombie) {
		apply_calibration_value(q->w, q->estimate, TRUE);
		update_sensitivity(q->w);
	}
}

/* Calibration stopped before it was complete: ask whether to use its
 * provisional estimate; it is applied when the answer comes */
static void ask_provisional_calibration(struct main_window *w, const struct snapshot *snapshot)
{
	char estimate[32], previous[32];
	format_calibration_value(snapshot->cal_estimate_result, estimate, sizeof(estimate));
	format_calibration_value(w->cal, previous, sizeof(previous));
	char *message = g_strdup_printf(_("Calibration is not complete.\n\n"
					  "Provisional estimate: \xE2\x89\x88 %s s/d\n"
					  "Previous correction: %s s/d\n"
					  "Data used: %d observations / %.0f s\n\n"
					  "Replace the previous correction with this estimate?"),
		estimate, previous, snapshot->cal_estimate_observations,
		snapshot->cal_estimate_duration);
	GtkWidget *dialog = gtk_message_dialog_new(GTK_WINDOW(w->window),
		GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_QUESTION,
		GTK_BUTTONS_NONE, "%s", message);
	g_free(message);
	gtk_dialog_add_buttons(GTK_DIALOG(dialog), _("_Keep previous calibration"),
		GTK_RESPONSE_CANCEL, _("_Apply estimate"), GTK_RESPONSE_ACCEPT, NULL);
	gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_CANCEL);
	struct calibration_question *q = g_new(struct calibration_question, 1);
	q->w = w;
	q->estimate = snapshot->cal_estimate_result;
	tg_dialog_open(dialog, provisional_calibration_answered, q, g_free);
}

static void algorithm_restart_now(struct main_window *w, void *light);

void request_algorithm_restart(struct main_window *w, int light)
{
	// The settings are saved already: the change cannot be cancelled
	run_confirm_trend_reset(w, algorithm_restart_now, NULL, GINT_TO_POINTER(light), NULL);
}

static void algorithm_restart_now(struct main_window *w, void *data)
{
	int light = GPOINTER_TO_INT(data);
	if(w->zombie) return;
	w->is_light = light;
	w->restart_algorithm = 1;
	update_sensitivity(w);
	lock_computer(w->computer);
	if(w->computer->recompute >= 0) kill_computer(w);
	unlock_computer(w->computer);
}

void controls_active(struct main_window *w, int active)
{
	w->controls_active = active;
	update_sensitivity(w);
	if(active) {
		gtk_widget_show(w->snapshot_button);
		if(w->record_button) gtk_widget_show(w->record_button);
		if(w->stop_button) gtk_widget_show(w->stop_button);
		if(w->mark_button) gtk_widget_show(w->mark_button);
		gtk_widget_hide(w->snapshot_name);
	} else {
		gtk_widget_hide(w->snapshot_button);
		if(w->record_button) gtk_widget_hide(w->record_button);
		if(w->stop_button) gtk_widget_hide(w->stop_button);
		if(w->mark_button) gtk_widget_hide(w->mark_button);
		gtk_widget_show(w->snapshot_name);
	}
}

/* Order of the tabs after the real-time tab: the newest run first, each
 * run followed by its snapshots, newest first. The snapshots of the run
 * being recorded have the highest number, so they come first. Older files
 * without run numbers: at the end, in their order. */

/* The dialog of Edit > Correct watch or lift angle */

/* Recordings (TG-07) */

/* The watch fields of the recording dialog: a saved watch fills in its beat
 * rate and lift angle, and editing those drops the watch */

guint save_on_change_timer(struct main_window *w)
{
	save_on_change(w);
	return TRUE;
}

/* The latest state of the analysis becomes the one shown. With the computer locked. */
static void adopt_snapshot(struct main_window *w, struct snapshot *s)
{
	double trace_centering = w->active_snapshot->trace_centering;
	double trace_zoom = w->active_snapshot->trace_zoom;
	snapshot_destroy(w->active_snapshot);
	w->active_snapshot = s;
	s->trace_centering = trace_centering;
	s->trace_zoom = trace_zoom > 0 ? trace_zoom : 1.0;
	if(w->computer->clear_trace && !s->calibrate) snapshot_clear_trace(s);
	if(s->calibrate && s->cal_state == 1 && s->cal_result != w->cal)
		set_cal_shown(w, s->cal_result);
}

/* What the computer has ready: the Trend readings, oldest first, and its
 * latest state. Returns the cycles it has done. */
static uint64_t take_results(struct main_window *w, GSList **readings)
{
	lock_computer(w->computer);
	uint64_t cycle = w->computer->cycles_done;
	struct snapshot *reading;
	*readings = NULL;
	while((reading = computer_take_reading(w->computer)))
		*readings = g_slist_prepend(*readings, reading);
	if(w->computer->curr) {
		adopt_snapshot(w, w->computer->curr);
		w->computer->curr = NULL;
	}
	unlock_computer(w->computer);
	*readings = g_slist_reverse(*readings);
	return cycle;
}

/* Only a run in progress records; paused or stopped the display still updates */
static void record_readings(struct main_window *w, GSList *readings)
{
	for(GSList *l = readings; l; l = l->next) {
		struct snapshot *r = l->data;
		// Paused, or on hold (guided measurement, between positions), the
		// run gets no readings
		if(w->recording && !w->run_paused && !w->guided_hold) {
			r->bph = w->bph;
			r->la = w->la;
			r->cal = w->cal;
			compute_results(r);
			trend_update(w->active_panel->trend, r, w->live_position);
			// The reading that completes a position puts the run on hold at once
			guided_window_update(w);
			reserve_window_update(w);
		}
		snapshot_destroy(r);
	}
	g_slist_free(readings);
}

/* Keep, every 2 s, the last live state with a waveform: the end of the
 * run, if the signal is lost before Stop or Save */
static void keep_last_live(struct main_window *w)
{
	if(!w->recording || w->run_paused) return;
	struct snapshot *a = w->active_snapshot;
	gint64 now = audio_clock_us();
	if(!a->pb || a->calibrate || a->is_old ||
		now - w->last_live_us < TREND_INTERVAL_S * G_USEC_PER_SEC)
		return;
	if(w->last_live) snapshot_destroy(w->last_live);
	w->last_live = snapshot_clone(a);
	w->last_live_us = now;
}

/* Redraw the real-time tab if it is the one shown, and allow a snapshot of it */
static void refresh_live_tab(struct main_window *w)
{
	int p = gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook));
	GtkWidget *panel = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), p);
	int photogenic = 0;
	if(!g_object_get_data(G_OBJECT(panel), "op-pointer")) {
		photogenic = !w->active_snapshot->calibrate && w->active_snapshot->pb;
		tg_queue_draw_live(w->notebook);
	}
	// A snapshot belongs to a run: none while paused or stopped
	gtk_widget_set_sensitive(
		w->snapshot_button, photogenic && w->recording && !w->run_paused);
}

/* The calibration was asked to stop: once it has, use its result, or ask
 * about its estimate */
static void finish_calibration_stop(struct main_window *w)
{
	const struct snapshot *s = w->active_snapshot;
	if(!w->calibration_stop_pending || s->calibrate) return;
	w->calibration_stop_pending = 0;
	if(s->cal_state == 1) {
		apply_calibration_value(w, s->cal_result, FALSE);
		save_on_change(w);
	} else if(s->cal_state == 0 && s->cal_estimate_available) {
		ask_provisional_calibration(w, s);
	}
	update_sensitivity(w);
}

guint refresh(struct main_window *w)
{
	if(!w->computer) return FALSE;
	GSList *readings;
	uint64_t cycle = take_results(w, &readings);
	refresh_results(w);
	record_readings(w, readings);
	guided_window_update(w);
	reserve_window_update(w);
	positional_window_update(w, 0);
	compare_window_update(w);
	keep_last_live(w);
	update_export_item(w);
	op_set_snapshot(w->active_panel, w->active_snapshot);
	refresh_live_tab(w);
	// New live readings are changes of a session in use (shown with * in the title)
	if(session_is_modified(w) != w->title_dirty_shown) session_update_title(w);
	finish_calibration_stop(w);
	/* kick_computer() updates these at a low priority: at maximum speed the
	 * refreshes come one after the other and it hardly runs */
	if(audio_file_is_open()) {
		file_player_update(w);
		if(audio_file_max_speed_running()) op_update_settling_status(w->active_panel);
	}
	// A recording at maximum speed gives its next second once this is shown
	audio_file_cycle_done(cycle);
	return FALSE;
}

static void computer_callback(void *w)
{
	/* A recording at maximum speed asks for its own refreshes, about once
	 * per second of the recording (file_cycle_trigger), so that the screen
	 * does not slow the analysis down */
	if(audio_file_max_speed_running()) return;
	g_idle_add((GSourceFunc)refresh, w);
}

/* Closing the message about a fatal error ends the program */
static void quit_after_message(GtkWidget *dialog, int response, void *app)
{
	UNUSED(dialog);
	UNUSED(response);
	g_application_quit(G_APPLICATION(app));
}


/* Reset on the Trend page of the real-time tab: asked first if the Trend is long */
static void apply_trend_reset(struct main_window *w, void *data)
{
	UNUSED(data);
	op_reset_trend(w->active_panel);
}

static void keep_trend(struct main_window *w, void *data)
{
	UNUSED(w);
	UNUSED(data);
}

static void handle_trend_reset_request(void *w, struct output_panel *op)
{
	UNUSED(op);
	run_confirm_trend_reset(w, apply_trend_reset, keep_trend, NULL, NULL);
}

/* A window with the default settings, before the saved ones are loaded:
 * everything not named here starts as 0 or NULL */
static struct main_window *new_main_window(GApplication *app)
{
	struct main_window *w = tg_malloc(sizeof(struct main_window));
	*w = (struct main_window){
		.app = GTK_APPLICATION(app),
		.controls_active = 1,
		.reserve_position = POS_DU,
		.guided_preset = GUIDED_PRESET_5,
		.guided_minutes = GUIDED_DEFAULT_MINUTES,
		.cal = MIN_CAL - 1, // not set: estimated from the sample rate
		.la = DEFAULT_LA,
		.paperstrip_tick_seconds = 10.0,
		.paperstrip_window_seconds = 60.0,
		.csv_format = CSV_FORMAT_PORTABLE,
		.nominal_sr = PA_SAMPLE_RATE,
		.audio_device = AUDIO_DEVICE_DEFAULT,
		.pending_audio_device = AUDIO_DEVICE_DEFAULT,
		.pending_audio_rate = PA_SAMPLE_RATE,
		.audio_api = AUDIO_API_DEFAULT,
		.pending_audio_api = AUDIO_API_DEFAULT,
		.listen_volume = 0.15,
		.pending_audio_file_channel = AUDIO_FILE_MIX,
		.live_position = POS_NONE,
		.title_dirty_shown = -1,
		.mark_kind = TREND_MARK_ADJUST,
		// The program starts recording run 1
		.recording = 1,
		.run_number = 1,
		.run_start = g_get_real_time() / G_USEC_PER_SEC,
	};
	session_recovery_init(w); // before anything marks the session saved
	project_metadata_init(&w->project);
	return w;
}

/* A saved number, or the default if it is not usable */
static double saved_or_default(double value, double min, double max, double fallback)
{
	return isfinite(value) && value >= min && value <= max ? value : fallback;
}

/* The saved settings, each one replaced by its default if it is not usable */
static void load_saved_settings(struct main_window *w)
{
	load_config(w);
	set_audio_output_device_name(w->audio_output_device_name);
	algorithm_settings_load(w);
	w->listen_volume = saved_or_default(w->listen_volume, 0, 0.5, 0.15);
	set_audio_monitor_volume(w->listen_volume);
	w->settling_seconds = saved_or_default(w->settling_seconds, 0, TREND_MAX_SETTLING_S, 0);
	w->guided_preset = saved_or_default(
		w->guided_preset, 0, GUIDED_PRESETS - 1, GUIDED_PRESET_5);
	w->guided_minutes = saved_or_default(w->guided_minutes, GUIDED_MIN_MINUTES,
		GUIDED_MAX_MINUTES, GUIDED_DEFAULT_MINUTES);
	if(w->csv_format != CSV_FORMAT_PORTABLE && w->csv_format != CSV_FORMAT_LOCALIZED)
		w->csv_format = CSV_FORMAT_PORTABLE;
	w->paperstrip_tick_seconds =
		saved_or_default(w->paperstrip_tick_seconds, 0.01, 3600.0, 10.0);
	w->paperstrip_window_seconds =
		saved_or_default(w->paperstrip_window_seconds, 10.0, 86400.0, 60.0);
	w->la = saved_or_default(w->la, MIN_LA, MAX_LA, DEFAULT_LA);
	w->bph = saved_or_default(w->bph, MIN_BPH, MAX_BPH, 0);
	/* Only use rates the analysis buffers can hold (a saved 96 kHz would overflow them) */
	if(!sample_rate_valid(w->nominal_sr)) w->nominal_sr = PA_SAMPLE_RATE;
	w->pending_audio_api = w->audio_api;
	set_audio_api(w->audio_api);
}

/* Reopen the saved input by name, since device numbers change between
 * sessions: first at the saved rate, then at the default rate. If that
 * fails, do the same with the default input. */
static int open_saved_input(struct main_window *w, double *real_sr)
{
	int saved_rate = w->nominal_sr;
	int have_name = w->audio_device_name && *w->audio_device_name;
	int failed = 1;
	for(int attempt = 0; attempt < 4 && failed; attempt++) {
		int use_name = attempt < 2;
		int rate = attempt % 2 ? (int)PA_SAMPLE_RATE : saved_rate;
		if(use_name && !have_name) continue;
		if(attempt % 2 && saved_rate == PA_SAMPLE_RATE) continue;
		set_audio_input_device_name(use_name ? w->audio_device_name : NULL);
		failed = open_audio(AUDIO_DEVICE_DEFAULT, rate, real_sr);
	}
	set_audio_input_device_name(NULL);
	return failed;
}

/* The input in use at startup, and a message if it is not the saved one */
static void startup_input_opened(struct main_window *w)
{
	int saved_rate = w->nominal_sr;
	int have_name = w->audio_device_name && *w->audio_device_name;
	w->audio_device = get_audio_input_device();
	w->nominal_sr = get_audio_sample_rate();
	/* The saved name is kept, so the input is used again once it is back */
	const char *name = get_audio_input_device_name();
	if(have_name && (!name || strcmp(name, w->audio_device_name)))
		w->audio_message = _("The saved input was not found; using the default input.");
	else if(w->nominal_sr != saved_rate)
		w->audio_message = _("The saved rate is not available; using the default rate.");
}

/* The audio input and output at startup; w->audio_ok says whether an input is open */
static void open_startup_audio(struct main_window *w)
{
	double real_sr;
	set_audio_errors_quiet(1);
	w->audio_ok = !open_saved_input(w, &real_sr);
	if(!w->audio_output_device_name && get_audio_output_device() >= 0) {
		set_audio_output_device(get_audio_output_device());
		w->audio_output_device_name = g_strdup(get_audio_output_device_name());
	}
	set_audio_errors_quiet(0);

	if(w->audio_ok) {
		startup_input_opened(w);
	} else {
		no_input_opened(w);
		real_sr = w->nominal_sr;
	}
	w->pending_audio_device = w->audio_device;
	w->pending_audio_rate = w->nominal_sr;
	if(w->cal < MIN_CAL || w->cal > MAX_CAL)
		w->cal = (real_sr - w->nominal_sr) * (3600 * 24) / w->nominal_sr;
}

/* The output panel of the real-time tab */
static void create_active_panel(struct main_window *w)
{
	struct output_panel *op = init_output_panel(w->computer, w->active_snapshot, 0);
	w->active_panel = op;
	g_signal_connect(op->calibration_stop_button, "clicked",
		G_CALLBACK(handle_stop_calibration), w);
	op_set_paperstrip_settings(op, w->paperstrip_tick_seconds, w->paperstrip_window_seconds);
	op_set_paperstrip_settings_callback(op, handle_paperstrip_settings_changed, w);
	op_set_settling_setting(op, w->settling_seconds, handle_settling_setting_changed, w);
	op_set_trend_changed_callback(op, handle_trend_changed, w);
	op_set_trend_reset_callback(op, handle_trend_reset_request, w);
	follow_trend_selection(w, op);
	trend_start_settling(op->trend, w->settling_seconds);
}

static void start_runtime_timers(struct main_window *w)
{
	w->kick_timeout =
		g_timeout_add_full(G_PRIORITY_LOW, 100, (GSourceFunc)kick_computer, w, NULL);
	w->save_timeout = g_timeout_add_full(
		G_PRIORITY_LOW, 10000, (GSourceFunc)save_on_change_timer, w, NULL);
	session_recovery_start(w);
#ifdef DEBUG
	if(testing) g_timeout_add_full(G_PRIORITY_LOW, 3000, (GSourceFunc)quit, w, NULL);
#endif
}

static void start_interface(GApplication *app, void *p)
{
	UNUSED(p);
	initialize_palette();

	struct main_window *w = new_main_window(app);
	load_saved_settings(w);
	open_startup_audio(w);

	struct computer *c =
		start_computer(w->nominal_sr, w->bph, w->la, w->cal, w->is_light);
	if(!c) {
		// The program cannot go on: it ends when the message is closed
		const char *text = _("Error starting computation thread");
		fprintf(stderr, "%s\n", text);
		tg_message_then(NULL, GTK_MESSAGE_ERROR, text, NULL, quit_after_message, app);
		return;
	}
	use_computer(w, c);
	w->active_snapshot = c->curr;
	c->curr = NULL;
	compute_results(w->active_snapshot);
	create_active_panel(w);

	init_main_window(w);
	audio_settings_update(w);
#ifdef DEBUG
	if(!testing)
#endif
		if(!w->audio_ok) startup_audio_warning(w);
	start_runtime_timers(w);

	g_object_set_data(G_OBJECT(app), "main-window", w);
}

static void handle_activate(GApplication *app, void *p)
{
	UNUSED(p);
	struct main_window *w = g_object_get_data(G_OBJECT(app), "main-window");
	if(w) gtk_window_present(GTK_WINDOW(w->window));
}

static int is_audio_file_name(const char *path)
{
	gchar *lower = g_ascii_strdown(path, -1);
	int audio = g_str_has_suffix(lower, ".wav") || g_str_has_suffix(lower, ".flac");
	g_free(lower);
	return audio;
}

/* A session opened from the command line or the file manager: its last tab */
static void show_last_tab(struct main_window *w, int ok, void *data)
{
	UNUSED(data);
	if(ok) gtk_notebook_set_current_page(GTK_NOTEBOOK(w->notebook), -1);
}

static void handle_open(GApplication *app, GFile **files, int cnt, char *hint, void *p)
{
	UNUSED(hint);
	UNUSED(p);
	struct main_window *w = g_object_get_data(G_OBJECT(app), "main-window");
	if(w && cnt > 0) {
		gtk_window_present(GTK_WINDOW(w->window));
		// A session is one file: the first one given replaces the current session
		char *path = g_file_get_path(files[0]);
		if(path && is_audio_file_name(path)) {
			// A recording is an audio input (TG-07), all its channels mixed
			gchar *utf8 = g_filename_to_utf8(path, -1, NULL, NULL, NULL);
			if(!utf8 || request_audio_file(w, utf8, AUDIO_FILE_MIX, w->cal))
				session_message(w, GTK_MESSAGE_WARNING,
					_("The recording cannot be opened now."), NULL);
			g_free(utf8);
		} else if(path) {
			session_open(w, path, show_last_tab, NULL, NULL);
		}
		g_free(path);
		if(cnt > 1)
			session_message(w, GTK_MESSAGE_INFO,
				_("Only the first file was opened: a session is one file."), NULL);
	}
}

GtkApplication *interface_application_new(void)
{
	error_set_handler(show_error_dialog);
	GtkApplication *app = gtk_application_new("li.ciovil.tg", G_APPLICATION_HANDLES_OPEN);
	g_signal_connect(app, "startup", G_CALLBACK(start_interface), NULL);
	g_signal_connect(app, "activate", G_CALLBACK(handle_activate), NULL);
	g_signal_connect(app, "open", G_CALLBACK(handle_open), NULL);
	g_signal_connect(app, "shutdown", G_CALLBACK(on_shutdown), NULL);
	return app;
}
