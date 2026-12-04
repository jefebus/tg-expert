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
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <libgen.h>
#include <ctype.h>

#ifdef DEBUG
int testing = 0;
#endif

int preset_bph[] = PRESET_BPH;

static guint kick_computer(struct main_window *w);
guint save_on_change_timer(struct main_window *w);
static void remove_runtime_timers(struct main_window *w);
static void update_sensitivity(struct main_window *w);

void print_debug(char *format, ...)
{
	va_list args;
	va_start(args, format);
	vfprintf(stderr, format, args);
	va_end(args);
}

void error(char *format, ...)
{
	va_list args;
	va_start(args, format);
	char *t = g_strdup_vprintf(format, args);
	va_end(args);

	fprintf(stderr, "%s\n", t);

#ifdef DEBUG
	if(testing) {
		g_free(t);
		return;
	}
#endif

	GtkWidget *dialog =
		gtk_message_dialog_new(NULL, 0, GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE, "%s", t);
	gtk_dialog_run(GTK_DIALOG(dialog));
	gtk_widget_destroy(dialog);
	g_free(t);
}

static void refresh_results(struct main_window *w)
{
	w->active_snapshot->bph = w->bph;
	w->active_snapshot->la = w->la;
	w->active_snapshot->cal = w->cal;
	compute_results(w->active_snapshot);
}

static void kill_computer(struct main_window *w);
static void watch_sync_selection(struct main_window *w);
static void show_position(struct main_window *w, int pos);
static int session_watch_change_allowed(struct main_window *w, const char *name);
static int session_confirm_discard(struct main_window *w);
static void notes_refresh_snapshot(struct main_window *w);
static gchar *run_title(int run);
static void delete_update(struct main_window *w);
static void session_remember(struct main_window *w, const char *path);

/* The bph in a combo box made by bph_combo_new(): 0 for "guess" or any text
 * that is not a valid bph */
static int bph_combo_value(GtkWidget *combo)
{
	char *s = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(combo));
	if(!s) return -1;
	char *t;
	int n = (int)strtol(s, &t, 10);
	int bph = *t || n < MIN_BPH || n > MAX_BPH ? 0 : n;
	g_free(s);
	return bph;
}

static void handle_bph_change(GtkComboBox *b, struct main_window *w)
{
	if(!w->controls_active) return;
	int bph = bph_combo_value(GTK_WIDGET(b));
	if(bph >= 0) {
		w->bph = bph;
		refresh_results(w);
		gtk_widget_queue_draw(w->notebook);
		watch_sync_selection(w);
	}
}

static void handle_la_change(GtkSpinButton *b, struct main_window *w)
{
	if(!w->controls_active) return;
	double la = gtk_spin_button_get_value(b);
	if(la < MIN_LA || la > MAX_LA) la = DEFAULT_LA;
	w->la = la;
	refresh_results(w);
	gtk_widget_queue_draw(w->notebook);
	watch_sync_selection(w);
}

/* An editable list of beat rates: "guess" (0) and the presets */
static GtkWidget *bph_combo_new(void)
{
	GtkWidget *combo = gtk_combo_box_text_new_with_entry();
	gtk_entry_set_width_chars(GTK_ENTRY(gtk_bin_get_child(GTK_BIN(combo))), 6);
	/* TRANSLATORS: first entry of the beats-per-hour list: the program detects the beat rate by itself. Short.
	 * The program reads the entry back as a number and treats any non-numeric text as "guess". */
	gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), _("guess"));
	for(int i = 0; preset_bph[i]; i++) {
		char s[32];
		sprintf(s, "%d", preset_bph[i]);
		gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), s);
	}
	return combo;
}

/* Show bph in a combo box made by bph_combo_new(): a preset entry, "guess" (0) or custom text */
static void bph_combo_show(GtkWidget *combo, int bph)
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
		GtkEntry *e = GTK_ENTRY(gtk_bin_get_child(GTK_BIN(combo)));
		gtk_entry_set_text(e, s);
	}
}

static void set_bph_combo(struct main_window *w, int bph)
{
	bph_combo_show(w->bph_combo_box, bph);
}

/* ---- Saved watches (bph + lift angle presets stored in the config file) ---- */

/* TRANSLATORS: entry of the saved watches list meaning that no watch is selected */
#define WATCH_NONE_LABEL N_("(none)")

/* Name of the watch selected in the combo box, or NULL for "(none)" */
static const char *selected_watch(struct main_window *w)
{
	const gchar *id = gtk_combo_box_get_active_id(GTK_COMBO_BOX(w->watch_combo_box));
	return id && *id ? id : NULL;
}

static void watch_update_buttons(struct main_window *w)
{
	// Watches change bph and lift angle, which are locked while calibrating
	int enabled = w->controls_active && !w->calibrate && !w->calibration_stop_pending;
	gtk_widget_set_sensitive(w->watch_combo_box, enabled);
	gtk_widget_set_sensitive(w->watch_save_button, enabled);
	gtk_widget_set_sensitive(w->watch_delete_button, enabled && selected_watch(w));
}

/* Select a watch by name without applying it (NULL selects "(none)") */
static void watch_select(struct main_window *w, const char *name)
{
	w->watch_updating++;
	if(!name || !gtk_combo_box_set_active_id(GTK_COMBO_BOX(w->watch_combo_box), name))
		gtk_combo_box_set_active_id(GTK_COMBO_BOX(w->watch_combo_box), "");
	w->watch_updating--;
	watch_update_buttons(w);
}

/* The last watch the user picked, kept in [tg] so it survives restarts */
static gchar *watch_remembered(struct main_window *w)
{
	return g_key_file_get_string(w->config_file, "tg", "watch", NULL);
}

static void watch_remember(struct main_window *w, const char *name)
{
	if(name)
		g_key_file_set_string(w->config_file, "tg", "watch", name);
	else
		g_key_file_remove_key(w->config_file, "tg", "watch", NULL);
}

static int watch_matches(struct main_window *w, const char *name, int bph, double la)
{
	int b;
	double l;
	if(!name || get_watch(w, name, &b, &l)) return 0;
	return b == bph && fabs(l - la) < 0.05;
}

/* Rebuild the combo box from the config file and select `name` */
static void watch_populate(struct main_window *w, const char *name)
{
	GtkComboBoxText *c = GTK_COMBO_BOX_TEXT(w->watch_combo_box);
	w->watch_updating++;
	gtk_combo_box_text_remove_all(c);
	gtk_combo_box_text_append(c, "", _(WATCH_NONE_LABEL));
	gchar **names = list_watches(w);
	int i;
	for(i = 0; names[i]; i++)
		gtk_combo_box_text_append(c, names[i], names[i]);
	g_strfreev(names);
	w->watch_updating--;
	watch_select(w, name);
}

/* Select the remembered watch if the current bph/lift angle still match it */
static void watch_restore(struct main_window *w)
{
	gchar *name = watch_remembered(w);
	watch_select(w, watch_matches(w, name, w->bph, w->la) ? name : NULL);
	g_free(name);
}

/* After a manual bph/lift angle edit, drop the selection if it no longer matches */
static void watch_sync_selection(struct main_window *w)
{
	if(w->watch_updating) return;
	const char *name = selected_watch(w);
	if(name && !watch_matches(w, name, w->bph, w->la)) watch_select(w, NULL);
}

static void watch_apply(struct main_window *w, int bph, double la)
{
	w->watch_updating++;
	set_bph_combo(w, bph);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->la_spin_button), la);
	w->watch_updating--;

	w->bph = bph;
	w->la = la;
	refresh_results(w);
	gtk_widget_queue_draw(w->notebook);
}

static void handle_watch_change(GtkComboBox *b, struct main_window *w)
{
	UNUSED(b);
	if(w->watch_updating || !w->controls_active) return;
	watch_update_buttons(w);

	// The selected watch is the watch of the session: ask before changing it
	// when the session already has measurements (or put the selection back)
	if(!session_watch_change_allowed(w, selected_watch(w))) return;
	const char *name = selected_watch(w);
	if(!name) {
		watch_remember(w, NULL);
		return;
	}

	int bph;
	double la;
	if(get_watch(w, name, &bph, &la)) {
		watch_populate(w, NULL);
		return;
	}
	watch_remember(w, name);
	watch_apply(w, bph, la);
}

static void watch_message(struct main_window *w, GtkMessageType type, const char *text)
{
	GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(w->window),
		GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, type, GTK_BUTTONS_CLOSE, "%s",
		text);
	gtk_dialog_run(GTK_DIALOG(d));
	gtk_widget_destroy(d);
}

static int watch_confirm(struct main_window *w, const char *text)
{
	GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(w->window),
		GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_QUESTION,
		GTK_BUTTONS_YES_NO, "%s", text);
	int ret = gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_YES;
	gtk_widget_destroy(d);
	return ret;
}

static void handle_watch_save(GtkButton *b, struct main_window *w)
{
	UNUSED(b);
	if(!w->controls_active) return;

	const char *sel = selected_watch(w);
	gchar *prefill = sel ? g_strdup(sel) : watch_remembered(w);

	GtkWidget *dialog = gtk_dialog_new_with_buttons(_("Save watch"), GTK_WINDOW(w->window),
		GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, _("_Cancel"),
		GTK_RESPONSE_CANCEL, _("_Save"), GTK_RESPONSE_ACCEPT, NULL);
	gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_ACCEPT);

	GtkWidget *area = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
	gtk_container_set_border_width(GTK_CONTAINER(area), 10);
	gtk_box_set_spacing(GTK_BOX(area), 6);

	/* TRANSLATORS: "bph guess" is the text shown for automatic beat rate detection; it replaces %s in the next message */
	gchar *bph_text = w->bph ? g_strdup_printf("%d bph", w->bph) : g_strdup(_("bph guess"));
	gchar *text = g_strdup_printf(
		_("Save the current settings (%s, lift angle %g deg) as:"), bph_text, w->la);
	GtkWidget *label = gtk_label_new(text);
	gtk_label_set_xalign(GTK_LABEL(label), 0);
	gtk_box_pack_start(GTK_BOX(area), label, FALSE, FALSE, 0);
	g_free(text);
	g_free(bph_text);

	GtkWidget *entry = gtk_entry_new();
	gtk_entry_set_max_length(GTK_ENTRY(entry), WATCH_NAME_MAX);
	gtk_entry_set_activates_default(GTK_ENTRY(entry), TRUE);
	gtk_entry_set_placeholder_text(GTK_ENTRY(entry), _("Watch name"));
	if(prefill) gtk_entry_set_text(GTK_ENTRY(entry), prefill);
	gtk_box_pack_start(GTK_BOX(area), entry, FALSE, FALSE, 0);
	g_free(prefill);

	gtk_widget_show_all(area);
	gtk_widget_grab_focus(entry);

	gchar *name = NULL;
	while(gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
		gchar *t = g_strstrip(g_strdup(gtk_entry_get_text(GTK_ENTRY(entry))));
		if(!watch_name_valid(t)) {
			gchar *msg = g_strdup_printf(
				_("Please enter a name of up to %d characters, without '[' or ']'."),
				WATCH_NAME_MAX);
			watch_message(w, GTK_MESSAGE_ERROR, msg);
			g_free(msg);
			g_free(t);
			continue;
		}
		if(watch_exists(w, t)) {
			gchar *msg = g_strdup_printf(
				_("A watch named \"%s\" already exists.\nReplace it with the current settings?"),
				t);
			int ok = watch_confirm(w, msg);
			g_free(msg);
			if(!ok) {
				g_free(t);
				continue;
			}
		}
		name = t;
		break;
	}
	gtk_widget_destroy(dialog);

	if(name) {
		watch_remember(w, name);
		set_watch(w, name, w->bph, w->la); // also writes the config file
		watch_populate(w, name);
		// The new watch is now selected: it becomes the watch of the session
		// as if picked in the selector (it has the current bph and lift angle)
		session_watch_change_allowed(w, name);
		g_free(name);
	}
}

static void handle_watch_delete(GtkButton *b, struct main_window *w)
{
	UNUSED(b);
	if(!w->controls_active) return;
	const char *sel = selected_watch(w);
	if(!sel) return;

	gchar *name = g_strdup(sel);
	gchar *msg = g_strdup_printf(
		_("Delete the saved watch \"%s\"?\nThe current bph and lift angle are kept."),
		name);
	if(watch_confirm(w, msg)) {
		gchar *remembered = watch_remembered(w);
		if(remembered && !strcmp(remembered, name)) watch_remember(w, NULL);
		g_free(remembered);
		delete_watch(w, name); // also writes the config file
		watch_populate(w, NULL);
	}
	g_free(msg);
	g_free(name);
}

static void handle_cal_change(GtkSpinButton *b, struct main_window *w)
{
	if(!w->controls_active) return;
	int cal = gtk_spin_button_get_value(b);
	w->cal = cal;
	refresh_results(w);
	gtk_widget_queue_draw(w->notebook);
}

/* Restart audio with another audio system, input device or sample rate.
 * The change is applied when the computation thread has stopped, in
 * computer_terminated(). Used by the audio settings dialog. */
void request_audio_restart(struct main_window *w, int api, int device, int rate)
{
	if(!w->controls_active || w->calibrate || w->calibration_stop_pending || w->restart_audio ||
		w->restart_algorithm)
		return;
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

static gboolean output_cal(GtkSpinButton *spin, gpointer data)
{
	UNUSED(data);
	GtkAdjustment *adj;
	gchar *text;
	int value;

	adj = gtk_spin_button_get_adjustment(spin);
	value = (int)gtk_adjustment_get_value(adj);
	text = g_strdup_printf("%c%d.%d", value < 0 ? '-' : '+', abs(value) / 10, abs(value) % 10);
	gtk_entry_set_text(GTK_ENTRY(spin), text);
	g_free(text);

	return TRUE;
}

static gboolean input_cal(GtkSpinButton *spin, double *val, gpointer data)
{
	UNUSED(data);
	double x = 0;
	sscanf(gtk_entry_get_text(GTK_ENTRY(spin)), "%lf", &x);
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

static void recompute(struct main_window *w);
static uint64_t file_cycle_trigger(void *data, int show);
static void computer_callback(void *w);
guint refresh(struct main_window *w);
static gboolean watch_audio_monitor(struct main_window *w);
static void run_start_new(struct main_window *w, int number);
static void run_close(struct main_window *w);
static int next_run_number(struct main_window *w);
static void file_player_update(struct main_window *w);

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
	int response = gtk_dialog_run(GTK_DIALOG(dialog));
	gtk_widget_destroy(dialog);
	if(response == GTK_RESPONSE_ACCEPT) audio_settings_open(w);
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

static guint computer_terminated(struct main_window *w)
{
	/* The old computer is destroyed below: a recording at maximum speed
	 * waits until the new one is set */
	audio_file_set_cycle_trigger(NULL, NULL);
	if(w->zombie) {
		debug("Closing main window\n");
		gtk_widget_destroy(w->window);
	} else {
		debug("Restarting computer");

		int algorithm_changed = w->restart_algorithm;
		if(algorithm_changed) {
			computer_join(w->computer);
			algorithm_settings_load(w);
		}

		int play_file = 0;
		int was_file = audio_file_is_open();
		if(w->restart_audio && w->pending_audio_file) {
			char *message = NULL;
			int failed = audio_file_open(
				w->pending_audio_file, w->pending_audio_file_channel, &message);
			g_free(w->pending_audio_file);
			w->pending_audio_file = NULL;
			if(!failed) {
				/* The device settings (pending_audio_*) and its cal are
				 * kept, to go back to them */
				if(!was_file) w->device_cal = w->cal;
				set_cal_shown(w, w->pending_audio_file_cal);
				w->nominal_sr = audio_file_get_info()->sample_rate;
				w->audio_ok = 1;
				w->restart_audio = 0;
				play_file = 1;
				w->file_end_pending = 0;
				w->file_end_handled = 0;
				/* The recording is a new run from its start; the run in
				 * progress, from the previous input, goes to its tab */
				if(w->recording) run_close(w);
				// Named after the recording (run_name_from_recording)
				run_start_new(w, next_run_number(w));
			} else {
				/* The device input is opened again below */
				error("%s",
					message ? message
						: _("The recording could not be opened."));
				g_free(message);
			}
		}

		if(w->restart_audio) {
			/* A device input replaces the recording, whose run ends here */
			if(was_file) {
				if(w->recording) run_close(w);
				set_cal_shown(w, w->device_cal);
			}
			audio_file_close();
			int requested_api = w->pending_audio_api;
			int api_changed = requested_api != w->audio_api;
			int requested_device = w->pending_audio_device;
			int requested_rate = w->pending_audio_rate;
			if(api_changed) {
				requested_device = AUDIO_DEVICE_DEFAULT;
				requested_rate = AUDIO_SAMPLE_RATE_AUTOMATIC;
			}
			double real_sr;
			/* The audio system changes even if no device can be opened,
			 * so that the settings dialog lists its devices */
			w->audio_api = requested_api;
			set_audio_api(w->audio_api);
			set_audio_input_device_name(NULL);
			/* Collect errors from the attempts and report once at the end */
			set_audio_errors_quiet(1);
			int failed = open_audio(requested_device, requested_rate, &real_sr);
			if(failed && requested_rate != AUDIO_SAMPLE_RATE_AUTOMATIC &&
				requested_rate != PA_SAMPLE_RATE)
				failed = open_audio(requested_device, PA_SAMPLE_RATE, &real_sr);
			if(failed && requested_device != AUDIO_DEVICE_DEFAULT)
				failed = open_audio(AUDIO_DEVICE_DEFAULT,
					requested_rate == AUDIO_SAMPLE_RATE_AUTOMATIC
						? AUDIO_SAMPLE_RATE_AUTOMATIC
						: PA_SAMPLE_RATE,
					&real_sr);
			set_audio_errors_quiet(0);

			w->audio_ok = !failed;
			if(failed) {
				/* PortAudio stays initialized so that devices can still be listed */
				w->audio_device = AUDIO_DEVICE_DEFAULT;
				w->nominal_sr = PA_SAMPLE_RATE;
				w->audio_message = _(
					"Could not open this input. It may be in use or disabled.");
			} else {
				w->audio_device = get_audio_input_device();
				w->nominal_sr = get_audio_sample_rate();
				const char *name = get_audio_input_device_name();
				g_free(w->audio_device_name);
				w->audio_device_name = g_strdup(name ? name : "");
				/* A request for the default input is met by whichever device that is */
				if(requested_device != AUDIO_DEVICE_DEFAULT &&
					w->audio_device != requested_device)
					w->audio_message = _(
						"The chosen input could not be opened; using the default input.");
				else if(requested_rate != AUDIO_SAMPLE_RATE_AUTOMATIC &&
					w->nominal_sr != requested_rate)
					w->audio_message = _(
						"The chosen rate is not available; using the default rate.");
			}
			w->pending_audio_api = w->audio_api;
			w->pending_audio_device = w->audio_device;
			w->pending_audio_rate = w->nominal_sr;
			w->restart_audio = 0;
			/* Readings from another input are not comparable */
			trend_reset(w->active_panel->trend);
			/* The settings dialog shows the result itself */
			if(w->audio_message && !audio_settings_is_open(w))
				error("%s", w->audio_message);
		}

		struct computer *c =
			start_computer(w->nominal_sr, w->bph, w->la, w->cal, w->is_light);
		if(!c) {
			remove_runtime_timers(w);
			w->zombie = 1;
			error(_("Failed to restart computation thread"));
			gtk_widget_destroy(w->window);
		} else {
			computer_destroy(w->computer);
			w->active_panel->computer = w->computer = c;

			w->computer->callback = computer_callback;
			w->computer->callback_data = w;
			audio_file_set_cycle_trigger(file_cycle_trigger, w);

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
	}
	return FALSE;
}

static void computer_quit(void *w)
{
	gdk_threads_add_idle((GSourceFunc)computer_terminated, w);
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
	w->zombie = 1;
	if(w->computer) {
		lock_computer(w->computer);
		kill_computer(w);
		unlock_computer(w->computer);
	} else {
		gtk_widget_destroy(w->window);
	}
	return FALSE;
}

static gboolean delete_event(GtkWidget *widget, GdkEvent *event, gpointer w)
{
	UNUSED(widget);
	UNUSED(event);
	debug("Received delete event\n");
	struct main_window *mw = w;
	if(!mw->zombie && session_confirm_discard(mw)) quit(mw);
	return TRUE;
}

static void handle_quit(GtkMenuItem *m, struct main_window *w)
{
	UNUSED(m);
	if(!w->zombie && session_confirm_discard(w)) quit(w);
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

/* Called by the feeder of a recording at maximum speed (audio_file.c): one
 * more analysis cycle, with the settings last given by recompute(). Returns
 * its number once it has been computed; with show, its results are then
 * shown (refresh() reports it with audio_file_cycle_done()). */
static uint64_t file_cycle_trigger(void *data, int show)
{
	struct main_window *w = data;
	uint64_t cycle = 0;
	int computed = 0;
	lock_computer(w->computer);
	if(w->computer->recompute >= 0) {
		w->computer->recompute = 1;
		cycle = ++w->computer->cycles_requested;
	}
	unlock_computer(w->computer);
	/* Wait for the analysis, not for the screen, before the next frames
	 * are given */
	while(cycle && !(computed = computer_wait_cycle(w->computer, cycle, 50))) {
		lock_computer(w->computer);
		int terminating = w->computer->recompute < 0;
		unlock_computer(w->computer);
		if(terminating || !audio_file_max_speed_running()) break;
	}
	// computer_callback() leaves the screen alone at maximum speed
	if(computed && show) gdk_threads_add_idle((GSourceFunc)refresh, w);
	return cycle;
}

/* The end of a recording: after one more analysis cycle, so that the last
 * audio is in the results, the run is closed into its own tab */
static void file_check_end(struct main_window *w)
{
	if(!audio_file_is_open() || w->restart_audio || w->file_end_handled) return;
	if(audio_file_get_state() != AUDIO_FILE_FINISHED) {
		w->file_end_pending = 0;
		return;
	}
	if(!w->file_end_pending) {
		w->file_end_pending = 1;
		return;
	}
	w->file_end_pending = 0;
	w->file_end_handled = 1;
	if(w->recording && !w->calibrate && !w->calibration_stop_pending) run_close(w);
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

/* Menu items whose availability depends on the program state (e.g. "Export
 * data" only with Trend readings) remember the wanted state here, so that
 * calibration can lock them and later restore them correctly. */
static void set_menu_item_enabled(struct main_window *w, GtkWidget *item, int enabled)
{
	g_object_set_data(G_OBJECT(item), "enabled-wanted", GINT_TO_POINTER(enabled ? 1 : 2));
	gtk_widget_set_sensitive(item, enabled && !w->calibrate && !w->calibration_stop_pending);
}

static int menu_item_wanted(GtkWidget *item)
{
	return GPOINTER_TO_INT(g_object_get_data(G_OBJECT(item), "enabled-wanted")) != 2;
}

static struct trend *current_trend(struct main_window *w, GtkWidget **tab)
{
	int page = gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook));
	GtkWidget *current =
		page >= 0 ? gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), page) : NULL;
	if(tab) *tab = current;
	if(!current) return NULL;
	struct output_panel *op = g_object_get_data(G_OBJECT(current), "op-pointer");
	if(op) return op->trend;
	return w->active_panel ? w->active_panel->trend : NULL;
}

struct trend *interface_selected_trend(struct main_window *w, int *kind, const char **name)
{
	GtkWidget *tab;
	struct trend *trend = current_trend(w, &tab);
	struct output_panel *op = tab ? g_object_get_data(G_OBJECT(tab), "op-pointer") : NULL;
	if(kind) *kind = !op ? 0 : op->snst->saved_state ? 1
							 : 2;
	if(name) *name = op ? g_object_get_data(G_OBJECT(tab), "tab-name") : NULL;
	return trend;
}

static void update_export_item(struct main_window *w)
{
	if(!w->export_item) return;
	struct trend *trend = current_trend(w, NULL);
	int enabled = trend && trend->count > 0;
	if(menu_item_wanted(w->export_item) != enabled)
		set_menu_item_enabled(w, w->export_item, enabled);
}

/* The position selector: measurements loaded from a session file, and closed
 * runs, keep their position (any run or snapshot can still be named, after its
 * number); on the real-time tab the guided measurement sets the position */
static void update_position_combo(struct main_window *w)
{
	if(!w->notebook || !w->snapshot_position_combo) return;
	int p = gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook));
	GtkWidget *panel = p >= 0 ? gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), p) : NULL;
	struct output_panel *op = panel ? g_object_get_data(G_OBJECT(panel), "op-pointer") : NULL;
	// A run may have several positions (its Trend has them): it has none to edit
	int locked = op ? op->snst->saved_state ||
			GPOINTER_TO_INT(g_object_get_data(G_OBJECT(panel), "from-file"))
			: guided_window_active(w);
	gtk_widget_set_sensitive(w->snapshot_position_combo, !locked);
}

/* Apply widget sensitivity from controls_active (real-time tab shown) and calibrate */
static void update_sensitivity(struct main_window *w)
{
	int live = w->controls_active;
	int calibration_locked = w->calibrate || w->calibration_stop_pending;
	int settings = live && !calibration_locked && !w->restart_algorithm;

	watch_update_buttons(w);
	gtk_widget_set_sensitive(w->bph_combo_box, settings);
	gtk_widget_set_sensitive(w->la_spin_button, settings);
	gtk_widget_set_sensitive(w->cal_spin_button, settings);
	if(w->listen_button)
		gtk_widget_set_sensitive(w->listen_button, w->audio_ok && !w->restart_audio);
	// The audio settings dialog locks itself when audio cannot be changed
	audio_settings_update(w);

	// Always allow stopping a running calibration, whichever tab is shown
	gtk_widget_set_sensitive(w->cal_button,
		(live || w->calibrate) && !w->restart_algorithm && !w->calibration_stop_pending &&
			!w->algorithm_dialog);
	gtk_menu_item_set_label(GTK_MENU_ITEM(w->cal_button),
		w->calibrate ? _("Stop calibration") : _("Start calibration"));

	// Other menu entries are locked while calibrating (Quit stays available)
	gtk_widget_set_sensitive(w->new_session_item, !calibration_locked);
	gtk_widget_set_sensitive(w->open_item, !calibration_locked);
	if(w->recent_item)
		gtk_widget_set_sensitive(w->recent_item,
			!calibration_locked &&
				GPOINTER_TO_INT(g_object_get_data(
					G_OBJECT(w->recent_item), "has-entries")));
	if(w->open_recording_item)
		gtk_widget_set_sensitive(w->open_recording_item,
			!calibration_locked && !w->restart_audio && !w->restart_algorithm);
	file_player_update(w);
	// The guided measurement controls the run, and calibration would stop it
	int guided = guided_window_active(w);
	if(w->record_button)
		gtk_widget_set_sensitive(w->record_button, !calibration_locked && !guided);
	if(guided) gtk_widget_set_sensitive(w->cal_button, FALSE);
	if(w->open_recording_item && guided)
		gtk_widget_set_sensitive(w->open_recording_item, FALSE);
	// Its positions are physical: not with a recording as the input
	if(w->guided_item)
		gtk_widget_set_sensitive(
			w->guided_item, !calibration_locked && (guided || !audio_file_is_open()));
	update_position_combo(w);
	gtk_widget_set_sensitive(w->algorithm_item,
		!calibration_locked && !w->restart_audio && !w->restart_algorithm &&
			!w->algorithm_dialog);
	gtk_widget_set_sensitive(w->save_item, !calibration_locked);
	gtk_widget_set_sensitive(w->save_as_item, !calibration_locked);
	if(w->export_item)
		gtk_widget_set_sensitive(
			w->export_item, menu_item_wanted(w->export_item) && !calibration_locked);
	if(w->report_item) gtk_widget_set_sensitive(w->report_item, !calibration_locked);
	delete_update(w);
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

static void handle_calibrate(GtkMenuItem *b, struct main_window *w)
{
	UNUSED(b);
	if(guided_window_active(w)) return;
	w->calibration_stop_pending = w->calibrate;
	w->calibrate = !w->calibrate;
	update_sensitivity(w);
	recompute(w);
}

static void handle_listen_toggled(GtkToggleButton *button, struct main_window *w)
{
	if(w->listen_updating) return;
	if(!gtk_toggle_button_get_active(button)) {
		pause_audio_monitor();
		w->listen_active = 0;
		audio_settings_update(w);
		return;
	}
	if(!w->listen_warning_shown) {
		GtkWidget *dialog = gtk_message_dialog_new(GTK_WINDOW(w->window),
			GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_WARNING,
			GTK_BUTTONS_NONE,
			_("Use headphones for live listening. Speakers can feed back into the microphone; "
			  "TG-Expert cannot detect whether headphones are connected."));
		gtk_dialog_add_buttons(GTK_DIALOG(dialog), _("_Cancel"), GTK_RESPONSE_CANCEL,
			_("_Continue"), GTK_RESPONSE_ACCEPT, NULL);
		gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_CANCEL);
		int response = gtk_dialog_run(GTK_DIALOG(dialog));
		gtk_widget_destroy(dialog);
		w->listen_warning_shown = 1;
		if(response != GTK_RESPONSE_ACCEPT) {
			w->listen_active = 0;
			audio_settings_update(w);
			return;
		}
	}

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
	snprintf(buffer, size, "%s%d.%d", value < 0 ? "-" : "+", abs(value) / 10, abs(value) % 10);
}

static void apply_calibration_value(struct main_window *w, int value, gboolean persist)
{
	w->cal = value;
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->cal_spin_button), value);
	if(w->controls_active) {
		refresh_results(w);
		gtk_widget_queue_draw(w->notebook);
	}

	if(persist) {
		GError *error = NULL;
		if(!save_config_checked(w, &error)) {
			GtkWidget *dialog = gtk_message_dialog_new(GTK_WINDOW(w->window),
				GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
				GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE,
				_("The correction was applied in memory but could not be saved:\n%s"),
				error->message);
			gtk_dialog_run(GTK_DIALOG(dialog));
			gtk_widget_destroy(dialog);
			g_error_free(error);
		}
	}
}

static gboolean confirm_provisional_calibration(
	struct main_window *w, const struct snapshot *snapshot)
{
	char estimate[32], previous[32];
	format_calibration_value(snapshot->cal_estimate_result, estimate, sizeof(estimate));
	format_calibration_value(w->cal, previous, sizeof(previous));
	char *message = g_strdup_printf(_("Calibration is not complete.\n\n"
					  "Provisional estimate: ~%s s/d\n"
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
	int response = gtk_dialog_run(GTK_DIALOG(dialog));
	gtk_widget_destroy(dialog);
	return response == GTK_RESPONSE_ACCEPT;
}

void request_algorithm_restart(struct main_window *w, int light)
{
	w->is_light = light;
	w->restart_algorithm = 1;
	update_sensitivity(w);
	lock_computer(w->computer);
	if(w->computer->recompute >= 0) kill_computer(w);
	unlock_computer(w->computer);
}

static void controls_active(struct main_window *w, int active)
{
	w->controls_active = active;
	update_sensitivity(w);
	if(active) {
		gtk_widget_show(w->snapshot_button);
		if(w->record_button) gtk_widget_show(w->record_button);
		gtk_widget_hide(w->snapshot_name);
	} else {
		gtk_widget_hide(w->snapshot_button);
		if(w->record_button) gtk_widget_hide(w->record_button);
		gtk_widget_show(w->snapshot_name);
	}
}

static int blank_string(char *s)
{
	if(!s) return 1;
	for(; *s; s++)
		if(!isspace((unsigned char)*s)) return 0;
	return 1;
}

/* The snapshot page of the notes panel follows the selected tab */
static void notes_refresh_snapshot(struct main_window *w)
{
	if(!w->notes) return;
	int p = gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook));
	GtkWidget *panel = p >= 0 ? gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), p) : NULL;
	struct output_panel *op = panel ? g_object_get_data(G_OBJECT(panel), "op-pointer") : NULL;
	if(op) {
		GtkLabel *label = g_object_get_data(G_OBJECT(panel), "tab-label");
		notes_panel_show_measurement(
			w->notes, &op->snst->notes, label ? gtk_label_get_text(label) : NULL, NULL);
	} else if(w->recording) {
		// The real-time tab: the notes of the run being recorded, which go
		// with it to its tab on Pause and into the file on Save
		gchar *run = run_title(w->run_number);
		/* TRANSLATORS: the run being recorded, in the notes panel; %s is "Run 2" */
		gchar *title = g_strdup_printf(_("%s (in progress)"), run);
		notes_panel_show_measurement(w->notes, &w->run_notes, title, NULL);
		g_free(title);
		g_free(run);
	} else
		notes_panel_show_measurement(w->notes, NULL, NULL,
			_("Paused: no run is being recorded. Select a run or snapshot tab to write its notes, or press Record."));
}

static void handle_tab_changed(GtkNotebook *nbk, GtkWidget *panel, guint x, struct main_window *w)
{
	UNUSED(nbk);
	UNUSED(x);
	// These are NULL for the Real Time tab
	struct output_panel *op = g_object_get_data(G_OBJECT(panel), "op-pointer");
	char *tab_name = g_object_get_data(G_OBJECT(panel), "tab-name");

	controls_active(w, !op);
	positional_window_update(w, 1);

	update_position_combo(w);
	GtkWidget *name_label = g_object_get_data(G_OBJECT(w->snapshot_name_entry), "name-label");
	if(name_label && op)
		gtk_label_set_text(GTK_LABEL(name_label),
			op->snst->saved_state
				?
				/* TRANSLATORS: label of the name field on a run tab */
				_("Current run:")
				: _("Current snapshot:"));

	int bph, cal;
	double la;
	if(op) {
		w->session_updating++; // showing the name is not renaming
		gtk_entry_set_text(GTK_ENTRY(w->snapshot_name_entry), tab_name ? tab_name : "");
		w->session_updating--;
		show_position(w, op->snst->saved_state ? POS_NONE : op->snst->position);
		bph = op->snst->bph;
		cal = op->snst->cal;
		la = op->snst->la;
	} else {
		show_position(w, w->live_position);
		bph = w->bph;
		cal = w->cal;
		la = w->la;
	}

	set_bph_combo(w, bph);

	gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->la_spin_button), la);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->cal_spin_button), cal);
	update_export_item(w);
	notes_refresh_snapshot(w);
	delete_update(w);

	// Snapshot tabs show their own bph/la, so no saved watch is selected there
	if(op)
		watch_select(w, NULL);
	else
		watch_restore(w);
}

static void handle_tab_closed(GtkNotebook *nbk, GtkWidget *panel, guint x, struct main_window *w)
{
	UNUSED(x);
	if(gtk_notebook_get_n_pages(nbk) == 1 && !w->zombie) {
		gtk_notebook_set_show_tabs(GTK_NOTEBOOK(nbk), FALSE);
		gtk_notebook_set_show_border(GTK_NOTEBOOK(nbk), FALSE);
	}
	// Now, are we sure that we are not going to segfault?
	struct output_panel *op = g_object_get_data(G_OBJECT(panel), "op-pointer");
	if(op) {
		if(!w->zombie) // when closing, the panel is being destroyed too
			notes_panel_forget(w->notes, &op->snst->notes);
		op_destroy(op);
	}
	free(g_object_get_data(G_OBJECT(panel), "tab-name"));
	g_object_set_data(G_OBJECT(panel), "tab-name", NULL);
	if(op && !w->zombie) session_mark_changed(w); // ignored while the session is being replaced
}

static void delete_tab_ask(struct main_window *w, GtkWidget *tab);

/* The close button of a run or snapshot tab deletes it, after asking, as
 * the delete button of the top bar does (TG-35): a tab is never just hidden */
static void handle_close_tab(GtkButton *b, struct output_panel *p)
{
	UNUSED(b);
	struct main_window *w = g_object_get_data(G_OBJECT(p->panel), "main-window");
	if(w) delete_tab_ask(w, p->panel);
}

/* ---- Watch position of snapshots ---- */

static const char *position_codes[POS_COUNT] = {NULL, "DU", "DD", "CU", "CD", "CL", "CR"};

/* Short code of a position (DU, DD, ...), NULL if not set */
const char *watch_position_code(int pos)
{
	return pos > POS_NONE && pos < POS_COUNT ? position_codes[pos] : NULL;
}

/* The position names are in a combo box and in the tab titles. The codes in
 * parentheses are the same in every language, see the comments below. */
static const char *position_labels[POS_COUNT] = {N_("(not set)"),
	/* TRANSLATORS: watch position. Translate the words, keep the code (DU) unchanged */
	N_("Dial up (DU)"),
	/* TRANSLATORS: watch position. Translate the words, keep the code (DD) unchanged */
	N_("Dial down (DD)"),
	/* TRANSLATORS: watch position. Translate the words, keep the code (CU) unchanged */
	N_("Crown up (CU)"),
	/* TRANSLATORS: watch position. Translate the words, keep the code (CD) unchanged */
	N_("Crown down (CD)"),
	/* TRANSLATORS: watch position. Translate the words, keep the code (CL) unchanged */
	N_("Crown left (CL)"),
	/* TRANSLATORS: watch position. Translate the words, keep the code (CR) unchanged */
	N_("Crown right (CR)")};

const char *watch_position_label(int pos)
{
	if(pos < POS_NONE || pos >= POS_COUNT) pos = POS_NONE;
	return _(position_labels[pos]);
}

/* "Run 2", or "Run" when the number is not known. Free with g_free(). */
static gchar *run_title(int run)
{
	/* TRANSLATORS: title of a run (a period of continuous recording, from
	 * Record to Pause), with its number. Short (tab title) */
	return run > 0 ? g_strdup_printf(_("Run %d"), run) : g_strdup(_("Run"));
}

/* Title of a run or snapshot, as its tab shows it: "Run 2" for a run, "2.3"
 * or "2.3 <name>" for the third snapshot of run 2, plus " (<position>)" for a
 * snapshot when a position is set. Snapshots of older files, without numbers, keep their
 * name ("Snapshot" if none). Free with g_free(). */
gchar *measurement_title(const struct snapshot *s, const char *name)
{
	gchar *base;
	if(s->saved_state) {
		// A run is titled by its number, then the name given to it
		base = run_title(s->run);
		if(name) {
			gchar *t = g_strdup_printf("%s %s", base, name);
			g_free(base);
			base = t;
		}
	} else if(s->run > 0 && s->snap > 0)
		base = name ? g_strdup_printf("%d.%d %s", s->run, s->snap, name)
			    : g_strdup_printf("%d.%d", s->run, s->snap);
	else
		/* TRANSLATORS: default title of a snapshot tab, short (tab title) */
		base = g_strdup(name ? name : _("Snapshot"));
	/* Only a snapshot has one position; a run may have been measured in several
	 * (its Trend tells them apart), so its title has none */
	int pos = s->saved_state ? POS_NONE : s->position;
	if(pos > POS_NONE && pos < POS_COUNT) {
		gchar *text = g_strdup_printf("%s (%s)", base, position_codes[pos]);
		g_free(base);
		return text;
	}
	return base;
}

static void update_tab_label(GtkWidget *panel)
{
	GtkLabel *label = g_object_get_data(G_OBJECT(panel), "tab-label");
	struct output_panel *op = g_object_get_data(G_OBJECT(panel), "op-pointer");
	if(!label || !op) return;

	gchar *text = measurement_title(op->snst, g_object_get_data(G_OBJECT(panel), "tab-name"));
	gtk_label_set_text(label, text);
	g_free(text);
	// A snapshot says which run it was taken in
	gchar *tip = !op->snst->saved_state && op->snst->run > 0 ? run_title(op->snst->run) : NULL;
	gtk_widget_set_tooltip_text(GTK_WIDGET(label), tip);
	g_free(tip);
}

static void handle_name_change(GtkEntry *e, struct main_window *w)
{
	int p = gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook));
	GtkWidget *panel = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), p);
	if(!g_object_get_data(G_OBJECT(panel), "op-pointer")) return; // real-time tab
	if(w->session_updating) return;				      // the entry is only showing the name
	char *old = g_object_get_data(G_OBJECT(panel), "tab-name");
	char *name = (char *)gtk_entry_get_text(e);
	name = blank_string(name) ? NULL : strdup(name);
	int changed = g_strcmp0(old, name) != 0;
	free(old);
	g_object_set_data(G_OBJECT(panel), "tab-name", name);
	update_tab_label(panel);
	notes_refresh_snapshot(w); // the notes show the new title
	if(changed) session_mark_changed(w);
}

/* Path of the installed manual, or NULL if it is not there. It is looked for
 * in doc/PACKAGE under: (on Windows) the installation directory, (on Unix)
 * DOCDIR from configure, and system data folders (/usr/share, etc.). */
static gchar *find_doc_file(const char *name)
{
	gchar **dirs = NULL;
	int num_dirs = 0;

#ifdef G_OS_WIN32
	gchar *inst_dir = g_win32_get_package_installation_directory_of_module(NULL);
	if(inst_dir) {
		dirs = g_malloc((2) * sizeof(gchar *));
		dirs[0] = g_build_filename(inst_dir, "share", "doc", PACKAGE, NULL);
		dirs[1] = NULL;
		num_dirs = 1;
		g_free(inst_dir);
	}
#endif

	if(!dirs) {
		const gchar *const *sys_dirs = g_get_system_data_dirs();
		for(num_dirs = 0; sys_dirs[num_dirs]; num_dirs++)
			;
		dirs = g_malloc((num_dirs + 2) * sizeof(gchar *));
		dirs[0] = g_strdup(DOCDIR);
		for(int i = 0; i < num_dirs; i++)
			dirs[i + 1] = g_build_filename(sys_dirs[i], "doc", PACKAGE, NULL);
		dirs[num_dirs + 1] = NULL;
		num_dirs++;
	}

	gchar *result = NULL;
	for(int i = 0; dirs[i]; i++) {
		gchar *path = g_build_filename(dirs[i], name, NULL);
		if(g_file_test(path, G_FILE_TEST_IS_REGULAR)) {
			result = path;
			break;
		}
		g_free(path);
	}

	for(int i = 0; dirs[i]; i++)
		g_free(dirs[i]);
	g_free(dirs);

	return result;
}

/* The manual in the user's language (MANUAL_FILE_NAME with -<lang> before
 * the extension, e.g. tg-expert-manual-es.pdf), else the English one */
static gchar *find_manual(void)
{
	const gchar *const *langs;
	for(langs = g_get_language_names(); *langs; langs++) {
		if(!strcmp(*langs, "C") || strchr(*langs, '.') || strchr(*langs, '@'))
			continue; // "C" is English; es_ES.UTF-8 also comes as es_ES and es
		gchar *base =
			g_strndup(MANUAL_FILE_NAME, strlen(MANUAL_FILE_NAME) - strlen(".pdf"));
		gchar *name = g_strdup_printf("%s-%s.pdf", base, *langs);
		gchar *path = find_doc_file(name);
		g_free(name);
		g_free(base);
		if(path) return path;
	}
	return find_doc_file(MANUAL_FILE_NAME);
}

/* Open the manual in the PDF viewer, or the releases page if it is not installed.
 * On Windows, GLib starts the viewer through gspawn-win64-helper.exe, which
 * the installer ships next to the executable (packaging/tg-expert_resources). */
static void handle_manual(GtkMenuItem *m, struct main_window *w)
{
	UNUSED(m);
	gchar *path = find_manual();
	gchar *uri = path ? g_filename_to_uri(path, NULL, NULL) : NULL;
	if(!uri) uri = g_strdup(MANUAL_URL);
	GError *err = NULL;
	if(!gtk_show_uri_on_window(GTK_WINDOW(w->window), uri, GDK_CURRENT_TIME, &err)) {
		error(_("Could not open the manual (%s): %s"), uri,
			err ? err->message : _("unknown error"));
		g_clear_error(&err);
	}
	g_free(uri);
	g_free(path);
}

static void handle_position_change(GtkComboBox *b, struct main_window *w)
{
	if(w->position_updating) return;
	int p = gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook));
	GtkWidget *panel = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), p);
	struct output_panel *op = g_object_get_data(G_OBJECT(panel), "op-pointer");

	int pos = gtk_combo_box_get_active(b);
	if(pos < POS_NONE || pos >= POS_COUNT) pos = POS_NONE;
	if(!op) {
		// Real-time tab: remember it for the next snapshot
		if(pos != w->live_position && w->live_position != POS_NONE) {
			trend_start_settling(w->active_panel->trend, w->settling_seconds);
			op_update_settling_status(w->active_panel);
		}
		w->live_position = pos;
		return;
	}
	if(GPOINTER_TO_INT(g_object_get_data(G_OBJECT(panel), "from-file"))) {
		show_position(w, op->snst->position); // kept as it was saved
		return;
	}
	if(op->snst->position == pos) return;
	op->snst->position = pos;
	update_tab_label(panel);
	notes_refresh_snapshot(w);
	session_mark_changed(w);
}

/* Show a position in the combo box without triggering a change */
static void show_position(struct main_window *w, int pos)
{
	if(pos < POS_NONE || pos >= POS_COUNT) pos = POS_NONE;
	w->position_updating++;
	gtk_combo_box_set_active(GTK_COMBO_BOX(w->snapshot_position_combo), pos);
	w->position_updating--;
}

#ifdef WIN_XP
static GtkWidget *image_from_file(char *filename)
{
	char *dir = g_win32_get_package_installation_directory_of_module(NULL);
	char *s = dir ? g_build_filename(dir, filename, NULL) : g_strdup(filename);
	GtkWidget *img = gtk_image_new_from_file(s);
	g_free(s);
	g_free(dir);
	return img;
}
#endif

static GtkWidget *make_tab_label(char *name, struct output_panel *panel_to_close)
{
	GtkWidget *hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);

	/* TRANSLATORS: tab titles, short. "Real time" is the live measurement tab, "Snapshot" a kept measurement */
	const char *nm = panel_to_close ? name ? name : _("Snapshot") : _("Real time");
	GtkWidget *icon = NULL;
	if(panel_to_close) {
		// A camera on snapshot tabs, so that they stand apart from runs
		// (update_tab_label() hides it on runs)
		icon = gtk_image_new_from_icon_name("camera-photo-symbolic", GTK_ICON_SIZE_MENU);
		gtk_widget_set_margin_start(icon, 4);
		gtk_box_pack_start(GTK_BOX(hbox), icon, FALSE, FALSE, 0);
	}
	GtkWidget *label = gtk_label_new(nm);
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 5);

	if(panel_to_close) {
		g_object_set_data(G_OBJECT(panel_to_close->panel), "tab-icon", icon);
#ifdef WIN_XP
		GtkWidget *image = image_from_file("window-close.png");
#else
		GtkWidget *image =
			gtk_image_new_from_icon_name("window-close-symbolic", GTK_ICON_SIZE_MENU);
#endif
		GtkWidget *button = gtk_button_new();
		gtk_button_set_image(GTK_BUTTON(button), image);
		gtk_button_set_relief(GTK_BUTTON(button), GTK_RELIEF_NONE);
		// Closing a run or snapshot tab deletes it, after asking (TG-35)
		gtk_widget_set_tooltip_text(button,
			_("Delete this run or snapshot from the session.\n"
			  "A run is deleted with its snapshots."));
		g_signal_connect(button, "clicked", G_CALLBACK(handle_close_tab), panel_to_close);
		gtk_box_pack_start(GTK_BOX(hbox), button, FALSE, FALSE, 0);
		g_object_set_data(G_OBJECT(panel_to_close->panel), "tab-close", button);
		g_object_set_data(G_OBJECT(panel_to_close->panel), "op-pointer", panel_to_close);
		g_object_set_data(G_OBJECT(panel_to_close->panel), "tab-label", label);
		g_object_set_data(
			G_OBJECT(panel_to_close->panel), "tab-name", name ? strdup(name) : NULL);
		update_tab_label(panel_to_close->panel);
	}

	gtk_widget_show_all(hbox);
	// icon only exists with panel_to_close; runs have no camera
	if(icon && panel_to_close && panel_to_close->snst->saved_state) gtk_widget_hide(icon);

	return hbox;
}

static void handle_paperstrip_settings_changed(
	void *data, double tick_seconds, double window_seconds)
{
	struct main_window *w = data;
	w->paperstrip_tick_seconds = tick_seconds;
	w->paperstrip_window_seconds = window_seconds;
	save_on_change(w);
}

static void handle_settling_setting_changed(void *data, int seconds)
{
	struct main_window *w = data;
	w->settling_seconds = seconds;
	save_on_change(w);
}

static struct output_panel *add_new_tab(struct snapshot *s, char *name, struct main_window *w)
{
	struct output_panel *op = init_output_panel(NULL, s, 5);
	op_set_paperstrip_settings(op, w->active_panel->paperstrip_tick_seconds,
		w->active_panel->paperstrip_window_seconds);
	g_object_set_data(G_OBJECT(op->panel), "main-window", w); // for its close button
	GtkWidget *label = make_tab_label(name, op);
	gtk_widget_show_all(op->panel);

	op_set_border(w->active_panel, 5);
	gtk_notebook_set_show_tabs(GTK_NOTEBOOK(w->notebook), TRUE);
	gtk_notebook_set_show_border(GTK_NOTEBOOK(w->notebook), TRUE);
	gtk_notebook_append_page(GTK_NOTEBOOK(w->notebook), op->panel, label);
	// The order is kept by tabs_reorder(): not by dragging
	gtk_notebook_set_tab_reorderable(GTK_NOTEBOOK(w->notebook), op->panel, FALSE);
	return op;
}

/* Order of the tabs after the real-time tab: the newest run first, each
 * run followed by its snapshots, newest first. The snapshots of the run
 * being recorded have the highest number, so they come first. Older files
 * without run numbers: at the end, in their order. */
struct tab_order {
	GtkWidget *tab;
	const struct snapshot *s;
	int index;
};

static int tab_order_compare(const void *pa, const void *pb)
{
	const struct tab_order *a = pa, *b = pb;
	int ra = a->s->run > 0 ? a->s->run : -1, rb = b->s->run > 0 ? b->s->run : -1;
	if(ra != rb) return ra > rb ? -1 : 1;
	if(ra > 0 && a->s->saved_state != b->s->saved_state)
		return a->s->saved_state ? -1 : 1; // the run before its snapshots
	if(ra > 0 && a->s->snap != b->s->snap && a->s->snap > 0 && b->s->snap > 0)
		return a->s->snap > b->s->snap ? -1 : 1;
	if(ra > 0 && a->s->wall_time != b->s->wall_time && a->s->wall_time && b->s->wall_time)
		return a->s->wall_time > b->s->wall_time ? -1 : 1;
	return a->index - b->index; // otherwise as they were
}

static void tabs_reorder(struct main_window *w)
{
	int pages = gtk_notebook_get_n_pages(GTK_NOTEBOOK(w->notebook));
	struct tab_order *t = g_new0(struct tab_order, pages + 1);
	int n = 0;
	for(int i = 0; i < pages; i++) {
		GtkWidget *tab = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), i);
		struct output_panel *op = g_object_get_data(G_OBJECT(tab), "op-pointer");
		if(!op) continue; // the real-time tab stays the first one
		t[n].tab = tab;
		t[n].s = op->snst;
		t[n].index = i;
		n++;
	}
	qsort(t, n, sizeof(*t), tab_order_compare);
	gtk_notebook_reorder_child(GTK_NOTEBOOK(w->notebook), w->active_panel->panel, 0);
	for(int i = 0; i < n; i++)
		gtk_notebook_reorder_child(GTK_NOTEBOOK(w->notebook), t[i].tab, i + 1);
	g_free(t);
}

/* The number of the next snapshot of a run: one after the highest taken in
 * it. Closing or deleting a snapshot does not renumber the others. */
static int next_snap_number(struct main_window *w, int run)
{
	int max = 0, pages = gtk_notebook_get_n_pages(GTK_NOTEBOOK(w->notebook));
	for(int i = 0; i < pages; i++) {
		GtkWidget *tab = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), i);
		struct output_panel *op = g_object_get_data(G_OBJECT(tab), "op-pointer");
		if(op && !op->snst->saved_state && op->snst->run == run && op->snst->snap > max)
			max = op->snst->snap;
	}
	if(run == w->run_number && w->run_last_snap > max)
		max = w->run_last_snap; // also the closed ones
	w->run_last_snap = max + 1;
	return max + 1;
}

static void handle_snapshot(GtkButton *b, struct main_window *w)
{
	UNUSED(b);
	if(w->active_snapshot->calibrate || !w->recording) return;
	struct snapshot *s = snapshot_clone(w->active_snapshot);
	s->timestamp = get_timestamp(s->is_light);
	s->wall_time = g_get_real_time() / G_USEC_PER_SEC; // when it was taken
	s->audio_status = w->active_panel->audio_status;
	s->position = w->live_position; // can still be changed on the snapshot tab
	s->run = w->run_number;
	s->snap = next_snap_number(w, s->run);
	// Titled by its numbers ("2.3"); the user may add a name
	struct output_panel *op = add_new_tab(s, NULL, w);
	// A snapshot is the moment: waveforms and paper strip. The recording goes
	// on, so its Trend belongs to the run, not to the snapshot.
	op->trend = NULL;
	op_update_trend_pages(op);
	update_tab_label(op->panel);
	tabs_reorder(w);
	update_export_item(w);
	session_mark_changed(w);
}

/* Keyboard shortcut for the most frequent action: Ctrl+Space takes a snapshot.
 * A chord is used because a plain key would clash with typing in the entries
 * and with the focused button. It presses the button itself, so it is only
 * available when the button is: real-time tab, measurable signal, not calibrating. */
static gboolean handle_key_press(GtkWidget *widget, GdkEventKey *event, struct main_window *w)
{
	UNUSED(widget);
	guint mods = event->state & gtk_accelerator_get_default_mod_mask();
	if(mods == GDK_CONTROL_MASK && event->keyval == GDK_KEY_space) {
		if(gtk_widget_get_visible(w->snapshot_button) &&
			gtk_widget_get_sensitive(w->snapshot_button))
			gtk_button_clicked(GTK_BUTTON(w->snapshot_button));
		return TRUE;
	}
	return FALSE;
}

static void chooser_set_filters(GtkFileChooser *chooser, const char *extension)
{
	GtkFileFilter *file_filter = gtk_file_filter_new();
	gtk_file_filter_set_name(file_filter, extension);
	gchar *pattern = g_strdup_printf("*%s", extension);
	gtk_file_filter_add_pattern(file_filter, pattern);
	g_free(pattern);
	gtk_file_chooser_add_filter(chooser, file_filter);

	GtkFileFilter *all_filter = gtk_file_filter_new();
	gtk_file_filter_set_name(all_filter, _("All files"));
	gtk_file_filter_add_pattern(all_filter, "*");
	gtk_file_chooser_add_filter(chooser, all_filter);

	// On windows seems not to work...
	gtk_file_chooser_set_filter(chooser, file_filter);
}

static FILE *fopen_check(char *filename, char *mode, struct main_window *w)
{
	FILE *f = NULL;

#ifdef _WIN32
	wchar_t *name = NULL;
	wchar_t *md = NULL;

	name = (wchar_t *)g_convert(filename, -1, "UTF-16LE", "UTF-8", NULL, NULL, NULL);
	if(!name) goto error;

	md = (wchar_t *)g_convert(mode, -1, "UTF-16LE", "UTF-8", NULL, NULL, NULL);
	if(!md) goto error;

	f = _wfopen(name, md);

error:
	g_free(name);
	g_free(md);
#else
	f = fopen(filename, mode);
#endif

	if(!f) {
		GtkWidget *dialog;
		dialog = gtk_message_dialog_new(GTK_WINDOW(w->window), 0, GTK_MESSAGE_ERROR,
			GTK_BUTTONS_CLOSE, _("Error opening file\n"));
		gtk_dialog_run(GTK_DIALOG(dialog));
		gtk_widget_destroy(dialog);
	}

	return f;
}

/* The file chosen in a save dialog, with the extension added when needed and
 * a confirmation if it exists. NULL if cancelled or unusable. Free with g_free(). */
static char *chooser_save_path(
	struct main_window *w, GtkFileChooser *chooser, const char *extension, int force_extension)
{
	GFile *gf = gtk_file_chooser_get_file(chooser);
	if(!gf) {
		GtkWidget *dialog = gtk_message_dialog_new(GTK_WINDOW(w->window), 0,
			GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE, _("Error opening file\n"));
		gtk_dialog_run(GTK_DIALOG(dialog));
		gtk_widget_destroy(dialog);
		return NULL;
	}
	char *filename = g_file_get_path(gf);
	g_object_unref(gf);
	if(!filename) {
		GtkWidget *dialog = gtk_message_dialog_new(GTK_WINDOW(w->window), 0,
			GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE, _("Error opening file\n"));
		gtk_dialog_run(GTK_DIALOG(dialog));
		gtk_widget_destroy(dialog);
		return NULL;
	}

	const char *filter_name = gtk_file_filter_get_name(gtk_file_chooser_get_filter(chooser));
	int add_extension = force_extension || (filter_name && !strcmp(extension, filter_name));
	size_t name_length = strlen(filename);
	size_t extension_length = strlen(extension);
	if(add_extension &&
		(name_length < extension_length ||
			strcasecmp(extension, filename + name_length - extension_length))) {
		char *with_extension = g_strconcat(filename, extension, NULL);
		g_free(filename);
		filename = with_extension;
	}

	// g_file_test takes UTF-8 names on Windows too (stat() would not)
	if(g_file_test(filename, G_FILE_TEST_EXISTS)) {
		GtkWidget *dialog = gtk_message_dialog_new(GTK_WINDOW(w->window),
			GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_QUESTION,
			GTK_BUTTONS_OK_CANCEL,
			_("File %s already exists. Do you want to replace it?"), filename);
		int replace = GTK_RESPONSE_OK == gtk_dialog_run(GTK_DIALOG(dialog));
		gtk_widget_destroy(dialog);
		if(!replace) {
			g_free(filename);
			return NULL;
		}
	}
	return filename;
}

static void add_recent_file(const char *filename)
{
	char *uri = g_filename_to_uri(filename, NULL, NULL);
	if(uri) gtk_recent_manager_add_item(gtk_recent_manager_get_default(), uri);
	g_free(uri);
}

static FILE *save_selected_file(
	struct main_window *w, GtkFileChooser *chooser, const char *extension, int force_extension)
{
	char *filename = chooser_save_path(w, chooser, extension, force_extension);
	if(!filename) return NULL;
	FILE *f = fopen_check(filename, "wb", w);
	if(f) add_recent_file(filename);
	g_free(filename);
	return f;
}

static FILE *choose_file_for_save_with_options(struct main_window *w, const char *title,
	char *suggestion, const char *extension, GtkWidget *extra, GtkWidget *choice,
	int *selected_choice, int force_extension)
{
	GtkWidget *dialog = gtk_file_chooser_dialog_new(title, GTK_WINDOW(w->window),
		GTK_FILE_CHOOSER_ACTION_SAVE, _("Cancel"), GTK_RESPONSE_CANCEL, _("Save"),
		GTK_RESPONSE_ACCEPT, NULL);
	GtkFileChooser *chooser = GTK_FILE_CHOOSER(dialog);
	if(suggestion) gtk_file_chooser_set_current_name(chooser, suggestion);
	chooser_set_filters(chooser, extension);
	if(extra) {
		gtk_file_chooser_set_extra_widget(chooser, extra);
		gtk_widget_show_all(extra);
	}

	FILE *f = NULL;
	if(GTK_RESPONSE_ACCEPT == gtk_dialog_run(GTK_DIALOG(dialog))) {
		if(selected_choice && choice)
			*selected_choice = gtk_combo_box_get_active(GTK_COMBO_BOX(choice));
		f = save_selected_file(w, chooser, extension, force_extension);
	}
	gtk_widget_destroy(dialog);
	return f;
}

/* A save dialog that returns the chosen path (UTF-8) instead of opening it */
char *choose_path_for_save(
	struct main_window *w, const char *title, const char *suggestion, const char *extension)
{
	GtkWidget *dialog = gtk_file_chooser_dialog_new(title, GTK_WINDOW(w->window),
		GTK_FILE_CHOOSER_ACTION_SAVE, _("Cancel"), GTK_RESPONSE_CANCEL, _("Save"),
		GTK_RESPONSE_ACCEPT, NULL);
	GtkFileChooser *chooser = GTK_FILE_CHOOSER(dialog);
	if(w->session_path) {
		gchar *dir = g_path_get_dirname(w->session_path);
		gtk_file_chooser_set_current_folder(chooser, dir);
		g_free(dir);
	}
	if(suggestion) gtk_file_chooser_set_current_name(chooser, suggestion);
	chooser_set_filters(chooser, extension);

	char *path = NULL;
	if(GTK_RESPONSE_ACCEPT == gtk_dialog_run(GTK_DIALOG(dialog)))
		path = chooser_save_path(w, chooser, extension, 1);
	gtk_widget_destroy(dialog);
	return path;
}

/* ---- The session ----
 *
 * One document: the project metadata (with the watch label), the runs and
 * the snapshots (TG-34). A run is a period of continuous recording, from
 * Record to Pause; Pause turns it into a tab, and Save writes the one in
 * progress as well (with the same number each time). Snapshots keep the
 * moment and do not stop the recording. The program and New session start
 * recording; an opened session is paused, and Record starts its next run:
 * runs are never joined. Loaded measurements and closed runs (tab data
 * "from-file") are kept as they are. Nothing here changes the saved
 * watches, the calibration or any other setting of the configuration file. */

static int session_snapshot_count(struct main_window *w)
{
	int n = 0, pages = gtk_notebook_get_n_pages(GTK_NOTEBOOK(w->notebook));
	for(int i = 0; i < pages; i++) {
		GtkWidget *tab = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), i);
		if(g_object_get_data(G_OBJECT(tab), "op-pointer")) n++;
	}
	return n;
}

static int text_set(const char *s)
{
	return s && *s;
}

/* The session holds something besides the live display: then new live
 * readings are changes too. Just watching the live display is not. */
static int session_in_use(struct main_window *w)
{
	const struct project_metadata *m = &w->project;
	return w->session_path || session_snapshot_count(w) || text_set(m->title) ||
		text_set(m->project_reference) || text_set(m->owner) ||
		text_set(m->last_service_date) || text_set(m->notes);
}

static int live_trend_changed(struct main_window *w)
{
	const struct trend *t = w->active_panel ? w->active_panel->trend : NULL;
	if(!t) return 0;
	return t->count != w->saved_trend_count ||
		(t->count && t->start_us != w->saved_trend_start_us);
}

static int session_is_modified(struct main_window *w)
{
	return w->session_dirty || (session_in_use(w) && live_trend_changed(w));
}

/* "tg-expert <version> — <project> (<file>) *", * with unsaved changes */
static void session_update_title(struct main_window *w)
{
	if(w->zombie || !w->window) return;
	int dirty = session_is_modified(w);
	w->title_dirty_shown = dirty;
	const char *title = text_set(w->project.title) ? w->project.title : NULL;
	gchar *file = w->session_path ? g_path_get_basename(w->session_path) : NULL;
	GString *s = g_string_new(PROGRAM_NAME " " VERSION);
	if(title || file) g_string_append(s, " \xE2\x80\x94 ");
	if(title) g_string_append(s, title);
	if(file) g_string_append_printf(s, title ? " (%s)" : "%s", file);
	if(dirty) g_string_append(s, " *");
	gtk_window_set_title(GTK_WINDOW(w->window), s->str);
	g_string_free(s, TRUE);
	g_free(file);
}

void session_mark_changed(struct main_window *w)
{
	if(w->session_updating) return;
	w->session_dirty = 1;
	session_update_title(w);
}

/* The session now matches its file (or is new and empty) */
static void session_mark_saved(struct main_window *w)
{
	const struct trend *t = w->active_panel ? w->active_panel->trend : NULL;
	w->session_dirty = 0;
	w->saved_trend_count = t ? t->count : 0;
	w->saved_trend_start_us = t ? t->start_us : 0;
	session_update_title(w);
}

static void session_set_watch_label(struct main_window *w, const char *name)
{
	free(w->project.watch_label);
	w->project.watch_label = name ? strdup(name) : NULL;
	notes_panel_show_watch(w->notes);
}

static void session_message(
	struct main_window *w, GtkMessageType type, const char *text, const char *detail)
{
	GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(w->window),
		GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, type, GTK_BUTTONS_CLOSE, "%s",
		text);
	if(detail) gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d), "%s", detail);
	gtk_dialog_run(GTK_DIALOG(d));
	gtk_widget_destroy(d);
}

/* The current run as a run entry: the real-time tab as it is now, or as it
 * last was with a waveform. NULL when there is nothing to keep (not
 * recording, or no waveform during the whole run). */
struct snapshot *session_current_run(struct main_window *w)
{
	if(!w->recording) return NULL;
	struct snapshot *a = w->active_snapshot;
	int now_ok = a && a->pb && !a->calibrate && !a->is_old;
	struct snapshot *base = now_ok ? a : w->last_live;
	if(!base && a && a->pb && !a->calibrate)
		base = a; // a stale reading, still better than nothing
	if(!base) return NULL;
	struct snapshot *s = snapshot_clone(base);
	if(!s->timestamp) s->timestamp = get_timestamp(s->is_light);
	s->wall_time = g_get_real_time() / G_USEC_PER_SEC; // when the run ends (or is saved)
	s->audio_status = w->active_panel->audio_status;
	s->position = w->live_position;
	s->saved_state = 1;
	s->run = w->run_number;
	s->run_start = w->run_start;
	free(s->notes);
	s->notes = w->run_notes ? strdup(w->run_notes) : NULL; // the run's notes
	return s;
}

/* The tab of a run or snapshot whose measurement is kept as it is: its
 * position cannot change. Like any run or snapshot it keeps its close
 * button, which deletes it after a question (delete_tab_ask). */
static void tab_keep(struct output_panel *op)
{
	g_object_set_data(G_OBJECT(op->panel), "from-file", GINT_TO_POINTER(1));
}

/* The run and snapshot tabs (not the real-time tab), in their order, and
 * their measurements. Free both with g_free(). */
static int session_tabs(struct main_window *w, GtkWidget ***tabs, const struct snapshot ***snaps)
{
	int pages = gtk_notebook_get_n_pages(GTK_NOTEBOOK(w->notebook));
	*tabs = g_new0(GtkWidget *, pages + 1);
	*snaps = g_new0(const struct snapshot *, pages + 1);
	int n = 0;
	for(int i = 0; i < pages; i++) {
		GtkWidget *tab = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), i);
		struct output_panel *op = g_object_get_data(G_OBJECT(tab), "op-pointer");
		if(!op) continue;
		(*tabs)[n] = tab;
		(*snaps)[n++] = op->snst;
	}
	return n;
}

/* The number of the next run: one after the highest in the session, or
 * given in it before (a deleted run's number is not given again) */
static int next_run_number(struct main_window *w)
{
	GtkWidget **tabs;
	const struct snapshot **snaps;
	int n = session_tabs(w, &tabs, &snaps);
	int next = session_next_run_number(snaps, n, w->run_number_used);
	g_free(tabs);
	g_free(snaps);
	return next;
}

/* ---- Deleting runs and snapshots (TG-35) ---- */

/* The tab shown, if it is a run or a snapshot (not the real-time tab) */
static GtkWidget *current_measurement_tab(struct main_window *w)
{
	if(!w->notebook) return NULL;
	int p = gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook));
	GtkWidget *tab = p >= 0 ? gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), p) : NULL;
	return tab && g_object_get_data(G_OBJECT(tab), "op-pointer") ? tab : NULL;
}

/* Delete is offered on run and snapshot tabs. The run being recorded is the
 * real-time tab: it cannot be deleted, it becomes a run tab on Pause. */
static void delete_update(struct main_window *w)
{
	int enabled = current_measurement_tab(w) != NULL;
	if(w->delete_item) set_menu_item_enabled(w, w->delete_item, enabled);
	if(w->lift_angle_item) set_menu_item_enabled(w, w->lift_angle_item, enabled);
	if(w->delete_button)
		gtk_widget_set_sensitive(
			w->delete_button, enabled && !w->calibrate && !w->calibration_stop_pending);
}

/* ---- Correcting the lift angle of a run or snapshot ---- */

/* A run or snapshot measured with the wrong lift angle (another watch chosen)
 * gets the right one: its amplitudes are proportional to the lift angle and are
 * recalculated, exactly; rates and beat errors do not change. The snapshot keeps
 * its amplitude unitless (compute_results), its Trend in degrees (rescaled). */
static void apply_lift_angle(struct output_panel *op, double la)
{
	struct snapshot *s = op->snst;
	double old = s->la;
	s->la = la;
	compute_results(s);
	if(op->trend) trend_rescale_lift_angle(op->trend, la);
	/* TRANSLATORS: line added to the notes of a run or snapshot whose lift angle
	 * was corrected; the numbers are lift angles in degrees */
	gchar *line = g_strdup_printf(_("Lift angle corrected from %.0f\xC2\xB0 to %.0f\xC2\xB0: "
					"amplitudes recalculated."),
		old, la);
	gchar *notes =
		s->notes && *s->notes ? g_strdup_printf("%s\n%s", s->notes, line) : g_strdup(line);
	free(s->notes);
	s->notes = strdup(notes);
	g_free(notes);
	g_free(line);
	gtk_widget_queue_draw(op->panel);
}

static int same_lift_angle(double a, double b)
{
	return fabs(a - b) < 0.05;
}

/* The beat rate a measurement was taken at: the one set, or the one found */
static int measured_bph(const struct snapshot *s)
{
	return s->bph ? s->bph : s->guessed_bph;
}

/* A saved watch fits a measurement if its bph is that of the measurement (or
 * "guess"): only the lift angle can be corrected, a wrong bph cannot */
static int watch_bph_fits(int watch_bph, const struct snapshot *s)
{
	return !watch_bph || !measured_bph(s) || watch_bph == measured_bph(s);
}

/* The dialog of Tools > Correct watch or lift angle */
struct lift_dialog {
	struct main_window *w;
	const struct snapshot *s; // of the selected tab
	GtkWidget *dialog, *watch_combo, *spin, *warning, *session_check;
	int watch_bph; // of the watch chosen, -1 = none (lift angle only)
};

static void lift_dialog_changed(struct lift_dialog *ld)
{
	const char *name = gtk_combo_box_get_active_id(GTK_COMBO_BOX(ld->watch_combo));
	int bph = -1;
	double la = 0;
	if(name && *name && !get_watch(ld->w, name, &bph, &la)) {
		gtk_spin_button_set_value(GTK_SPIN_BUTTON(ld->spin), la);
		gtk_widget_set_sensitive(ld->spin, FALSE);
	} else {
		bph = -1;
		gtk_widget_set_sensitive(ld->spin, TRUE);
	}
	ld->watch_bph = bph;
	int fits = bph < 0 || watch_bph_fits(bph, ld->s);
	gchar *text = fits
		? NULL
		:
		/* TRANSLATORS: Tools > Correct watch or lift angle; the numbers are beat rates */
		g_strdup_printf(
			_("This watch is set to %d bph, but the measurement was taken at %d bph: "
			  "only the lift angle can be corrected. Measure again with the right watch."),
			bph, measured_bph(ld->s));
	gtk_label_set_text(GTK_LABEL(ld->warning), text ? text : "");
	gtk_widget_set_visible(ld->warning, text != NULL);
	g_free(text);
	gtk_widget_set_visible(ld->session_check, bph >= 0);
	gtk_dialog_set_response_sensitive(GTK_DIALOG(ld->dialog), GTK_RESPONSE_ACCEPT, fits);
}

static void handle_lift_angle(GtkMenuItem *m, struct main_window *w)
{
	UNUSED(m);
	GtkWidget *tab = current_measurement_tab(w);
	struct output_panel *op = tab ? g_object_get_data(G_OBJECT(tab), "op-pointer") : NULL;
	if(!op || w->calibrate || w->calibration_stop_pending) return;
	double old = op->snst->la;
	// The other runs and snapshots measured with the same lift angle
	int pages = gtk_notebook_get_n_pages(GTK_NOTEBOOK(w->notebook)), same = 0;
	for(int i = 0; i < pages; i++) {
		GtkWidget *t = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), i);
		struct output_panel *o = g_object_get_data(G_OBJECT(t), "op-pointer");
		if(o && same_lift_angle(o->snst->la, old)) same++;
	}

	struct lift_dialog ld = {.w = w, .s = op->snst, .watch_bph = -1};
	GtkLabel *label = g_object_get_data(G_OBJECT(tab), "tab-label");
	/* TRANSLATORS: title of the dialog of Tools > Correct watch or lift angle */
	ld.dialog = gtk_dialog_new_with_buttons(_("Correct watch or lift angle"),
		GTK_WINDOW(w->window), GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
		_("_Cancel"), GTK_RESPONSE_CANCEL,
		/* TRANSLATORS: button of Tools > Correct watch or lift angle */
		_("_Apply"), GTK_RESPONSE_ACCEPT, NULL);
	gtk_dialog_set_default_response(GTK_DIALOG(ld.dialog), GTK_RESPONSE_ACCEPT);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	gtk_container_set_border_width(GTK_CONTAINER(box), 12);
	gtk_box_pack_start(
		GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(ld.dialog))), box, TRUE, TRUE, 0);

	/* TRANSLATORS: Tools > Correct watch or lift angle; %s is the tab title
	 * ("Run 2"), %d the beat rate, the other number the lift angle in degrees */
	gchar *text =
		g_strdup_printf(_("%s was measured at %d bph with a lift angle of %.0f\xC2\xB0."),
			label ? gtk_label_get_text(label) : "", measured_bph(op->snst), old);
	GtkWidget *l = gtk_label_new(text);
	g_free(text);
	gtk_label_set_xalign(GTK_LABEL(l), 0);
	gtk_box_pack_start(GTK_BOX(box), l, FALSE, FALSE, 0);

	GtkWidget *grid = gtk_grid_new();
	gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
	gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
	gtk_box_pack_start(GTK_BOX(box), grid, FALSE, FALSE, 0);
	/* TRANSLATORS: Tools > Correct watch or lift angle: the saved watch it was measured on */
	l = gtk_label_new(_("Watch"));
	gtk_label_set_xalign(GTK_LABEL(l), 0);
	gtk_grid_attach(GTK_GRID(grid), l, 0, 0, 1, 1);
	ld.watch_combo = gtk_combo_box_text_new();
	/* TRANSLATORS: Tools > Correct watch or lift angle: no saved watch, only the lift angle typed */
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(ld.watch_combo), "", _("(lift angle only)"));
	gchar **names = list_watches(w);
	for(int i = 0; names[i]; i++)
		gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(ld.watch_combo), names[i], names[i]);
	g_strfreev(names);
	gtk_combo_box_set_active_id(GTK_COMBO_BOX(ld.watch_combo), "");
	gtk_grid_attach(GTK_GRID(grid), ld.watch_combo, 1, 0, 1, 1);
	/* TRANSLATORS: Tools > Correct watch or lift angle: the right lift angle, in degrees */
	l = gtk_label_new(_("Correct lift angle (\xC2\xB0)"));
	gtk_label_set_xalign(GTK_LABEL(l), 0);
	gtk_grid_attach(GTK_GRID(grid), l, 0, 1, 1, 1);
	ld.spin = gtk_spin_button_new_with_range(MIN_LA, MAX_LA, 1);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(ld.spin), old);
	gtk_entry_set_activates_default(GTK_ENTRY(ld.spin), TRUE);
	gtk_grid_attach(GTK_GRID(grid), ld.spin, 1, 1, 1, 1);

	ld.warning = gtk_label_new(NULL);
	gtk_label_set_line_wrap(GTK_LABEL(ld.warning), TRUE);
	gtk_label_set_max_width_chars(GTK_LABEL(ld.warning), 55);
	gtk_label_set_xalign(GTK_LABEL(ld.warning), 0);
	gtk_box_pack_start(GTK_BOX(box), ld.warning, FALSE, FALSE, 0);

	GtkWidget *only = NULL, *all = NULL;
	if(same > 1) {
		/* TRANSLATORS: Tools > Correct watch or lift angle: apply to the selected tab only */
		only = gtk_radio_button_new_with_label(NULL, _("Only this run or snapshot"));
		/* TRANSLATORS: Tools > Correct watch or lift angle; %d is how many runs and
		 * snapshots (2 or more), the other number their lift angle in degrees */
		text = g_strdup_printf(
			_("All the %d runs and snapshots measured with %.0f\xC2\xB0"), same, old);
		all = gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON(only), text);
		g_free(text);
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(all), TRUE);
		gtk_box_pack_start(GTK_BOX(box), only, FALSE, FALSE, 0);
		gtk_box_pack_start(GTK_BOX(box), all, FALSE, FALSE, 0);
	}
	/* TRANSLATORS: Tools > Correct watch or lift angle: the watch chosen also
	 * becomes the watch of the session (in the project details and the report) */
	ld.session_check =
		gtk_check_button_new_with_label(_("Also make it the watch of the session"));
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(ld.session_check), TRUE);
	gtk_box_pack_start(GTK_BOX(box), ld.session_check, FALSE, FALSE, 0);

	l = gtk_label_new(_(
		"The amplitudes are recalculated for the new lift angle; rates and beat "
		"errors do not change. An amplitude that falls outside the accepted range becomes "
		"unavailable. A line is added to the notes. The file changes only when you save."));
	gtk_label_set_line_wrap(GTK_LABEL(l), TRUE);
	gtk_label_set_max_width_chars(GTK_LABEL(l), 55);
	gtk_label_set_xalign(GTK_LABEL(l), 0);
	gtk_box_pack_start(GTK_BOX(box), l, FALSE, FALSE, 0);
	gtk_widget_show_all(ld.dialog);
	g_signal_connect_swapped(ld.watch_combo, "changed", G_CALLBACK(lift_dialog_changed), &ld);
	lift_dialog_changed(&ld);

	int r = gtk_dialog_run(GTK_DIALOG(ld.dialog));
	double la = gtk_spin_button_get_value(GTK_SPIN_BUTTON(ld.spin));
	int every = all && gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(all));
	gchar *watch = ld.watch_bph >= 0 &&
			gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(ld.session_check))
		? g_strdup(gtk_combo_box_get_active_id(GTK_COMBO_BOX(ld.watch_combo)))
		: NULL;
	int watch_bph = ld.watch_bph;
	gtk_widget_destroy(ld.dialog);
	// Tabs stay valid during the dialog, but it may have been closed meanwhile
	if(r != GTK_RESPONSE_ACCEPT || current_measurement_tab(w) != tab) {
		g_free(watch);
		return;
	}

	int changed = 0;
	if(!same_lift_angle(la, old)) {
		pages = gtk_notebook_get_n_pages(GTK_NOTEBOOK(w->notebook));
		for(int i = 0; i < pages; i++) {
			GtkWidget *t = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), i);
			struct output_panel *o = g_object_get_data(G_OBJECT(t), "op-pointer");
			if(!o || (o != op && !(every && same_lift_angle(o->snst->la, old))))
				continue;
			// Those of another beat rate were measured on another watch
			if(watch_bph >= 0 && !watch_bph_fits(watch_bph, o->snst)) continue;
			apply_lift_angle(o, la);
			changed = 1;
		}
		gtk_spin_button_set_value(
			GTK_SPIN_BUTTON(w->la_spin_button), la); // the tab's, shown
	}
	if(watch && g_strcmp0(watch, w->project.watch_label)) {
		session_set_watch_label(w, watch);
		changed = 1;
	}
	g_free(watch);
	if(!changed) return;
	session_mark_changed(w);
	notes_refresh_snapshot(w);
	positional_window_update(w, 1);
	gtk_widget_queue_draw(w->notebook);
}

/* Which tabs go when `tab` is deleted: itself and, for a run, its
 * snapshots. Returns how many (0 if tab is not a run or snapshot tab); the
 * list is to be freed with g_free(). */
static int delete_targets(struct main_window *w, GtkWidget *tab, GtkWidget ***targets)
{
	GtkWidget **tabs;
	const struct snapshot **snaps;
	int n = session_tabs(w, &tabs, &snaps);
	int index = -1;
	for(int i = 0; i < n; i++)
		if(tabs[i] == tab) index = i;
	unsigned char *deleted = g_new0(unsigned char, n + 1);
	int count = index >= 0 ? session_delete_marks(snaps, n, index, deleted) : 0;
	*targets = g_new0(GtkWidget *, count + 1);
	int k = 0;
	for(int i = 0; i < n; i++)
		if(deleted[i] && i != index) (*targets)[k++] = tabs[i];
	if(count) (*targets)[k++] = tab; // the run itself last, after its snapshots
	g_free(deleted);
	g_free(tabs);
	g_free(snaps);
	return count;
}

/* Delete the run or snapshot of `tab`, after asking. A run goes with the
 * snapshots taken in it. Nothing is renumbered, and the file on disk is
 * only changed by the next Save. The close button of a tab, the delete
 * button of the top bar and File > Delete… all come here. */
static void delete_tab_ask(struct main_window *w, GtkWidget *tab)
{
	if(w->calibrate || w->calibration_stop_pending) return;
	struct output_panel *op = tab ? g_object_get_data(G_OBJECT(tab), "op-pointer") : NULL;
	if(!op) return; // the real-time tab (the run being recorded)
	int is_run = op->snst->saved_state;
	gchar *title = measurement_title(op->snst, g_object_get_data(G_OBJECT(tab), "tab-name"));
	GtkWidget **targets;
	int count = delete_targets(w, tab, &targets);
	g_free(targets);
	int snapshots = count - 1;

	gchar *question = is_run
		?
		/* TRANSLATORS: question before deleting a run; %s is its title, "Run 2 name" */
		g_strdup_printf(_("Delete the run \"%s\"?"), title)
		:
		/* TRANSLATORS: question before deleting a snapshot; %s is its title, "2.3 name (DU)" */
		g_strdup_printf(_("Delete the snapshot \"%s\"?"), title);
	gchar *detail;
	const char *file_note = _("The session file is not changed until it is saved.");
	if(!is_run)
		detail = g_strdup(file_note);
	else if(snapshots == 0)
		detail = g_strdup_printf("%s %s", _("It has no snapshots."), file_note);
	else if(snapshots == 1)
		detail = g_strdup_printf("%s %s", _("Its snapshot is deleted with it."), file_note);
	else {
		/* TRANSLATORS: before deleting a run; %d is the number of its snapshots, 2 or more */
		gchar *n = g_strdup_printf(_("Its %d snapshots are deleted with it."), snapshots);
		detail = g_strdup_printf("%s %s", n, file_note);
		g_free(n);
	}
	g_free(title);

	GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(w->window),
		GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_QUESTION,
		GTK_BUTTONS_NONE, "%s", question);
	gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d), "%s", detail);
	gtk_dialog_add_button(GTK_DIALOG(d), _("_Cancel"), GTK_RESPONSE_CANCEL);
	/* TRANSLATORS: button of the question before deleting a run or snapshot */
	GtkWidget *yes = gtk_dialog_add_button(GTK_DIALOG(d), _("_Delete"), GTK_RESPONSE_ACCEPT);
	gtk_style_context_add_class(gtk_widget_get_style_context(yes), "destructive-action");
	gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_CANCEL);
	int response = gtk_dialog_run(GTK_DIALOG(d));
	gtk_widget_destroy(d);
	g_free(question);
	g_free(detail);
	if(response != GTK_RESPONSE_ACCEPT) return;

	/* The dialog ran the main loop: look the tabs up again (the end of a
	 * recording may have closed a run into a new tab meanwhile). A snapshot
	 * of the run being recorded may be deleted; the run itself is not a tab. */
	if(gtk_notebook_page_num(GTK_NOTEBOOK(w->notebook), tab) < 0) return;
	count = delete_targets(w, tab, &targets);
	// Each tab, once removed, forgets its notes and marks the session
	// changed (handle_tab_closed)
	for(int i = 0; i < count; i++)
		gtk_widget_destroy(targets[i]);
	g_free(targets);
	tabs_reorder(w);
	update_export_item(w);
	notes_refresh_snapshot(w);
	delete_update(w);
}

/* The delete button of the top bar and File > Delete…: the tab shown */
static void handle_delete(GtkWidget *widget, struct main_window *w)
{
	UNUSED(widget);
	delete_tab_ask(w, current_measurement_tab(w));
}

/* When the last closed run ended, 0 if unknown */
static int64_t last_run_end(struct main_window *w)
{
	int64_t end = 0;
	int pages = gtk_notebook_get_n_pages(GTK_NOTEBOOK(w->notebook));
	for(int i = 0; i < pages; i++) {
		GtkWidget *tab = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), i);
		struct output_panel *op = g_object_get_data(G_OBJECT(tab), "op-pointer");
		if(op && op->snst->saved_state && op->snst->wall_time > end)
			end = op->snst->wall_time;
	}
	return end;
}

/* The Record / Pause button and the title of the real-time tab */
static void record_update(struct main_window *w)
{
	if(w->record_button) {
		gtk_button_set_label(GTK_BUTTON(w->record_button),
			/* TRANSLATORS: button: stop recording the current run. Short */
			w->recording ? _("Pause") :
				     /* TRANSLATORS: button: start recording a new run. Short */
				_("Record"));
		GtkWidget *image = gtk_image_new_from_icon_name(
			w->recording ? "media-playback-pause-symbolic" : "media-record-symbolic",
			GTK_ICON_SIZE_BUTTON);
		gtk_button_set_image(GTK_BUTTON(w->record_button), image);
		gtk_button_set_always_show_image(GTK_BUTTON(w->record_button), TRUE);
		gtk_widget_set_tooltip_text(w->record_button,
			w->recording ? _("Stop recording.\n"
					 "The run ends and is\n"
					 "kept in its own tab.")
				     : _("Start recording a\n"
					 "new run. Its Trend\n"
					 "starts from zero."));
	}
	if(w->live_tab_label) {
		/* TRANSLATORS: title of the real-time tab: "Real time ● Run 2" while
		 * recording, "Real time ❚❚ paused" while not */
		gchar *run = run_title(w->run_number);
		gchar *text = w->recording
			? g_strdup_printf("%s \xE2\x97\x8F %s", _("Real time"), run)
			: g_strdup_printf(
				  "%s \xE2\x9D\x9A\xE2\x9D\x9A %s", _("Real time"), _("paused"));
		gtk_label_set_text(GTK_LABEL(w->live_tab_label), text);
		g_free(text);
		g_free(run);
	}
	w->active_panel->paused = !w->recording;
	gtk_widget_queue_draw(w->active_panel->trend_drawing_area);
	correlations_queue_draw(w->active_panel);
}

/* A run recorded from a WAV or FLAC file is named after the file and its
 * notes say so, as their first line (session_recording_run_name/_note).
 * Without a recording as the input, the run has no name. */
static void run_name_from_recording(struct main_window *w)
{
	free(w->run_name);
	w->run_name = NULL;
	const struct audio_file_info *info = audio_file_get_info();
	if(!info || !info->path) return;
	w->run_name = session_recording_run_name(info->path);

	gchar *origin = session_recording_note(info->path);
	// Notes kept from before (see run_start_new) may already say it
	if(!w->run_notes || !g_str_has_prefix(w->run_notes, origin)) {
		gchar *notes = w->run_notes && *w->run_notes
			? g_strdup_printf("%s\n%s", origin, w->run_notes)
			: g_strdup(origin);
		free(w->run_notes);
		w->run_notes = strdup(notes);
		g_free(notes);
	}
	g_free(origin);
}

/* Start recording a new run: its Trend starts from zero */
static void run_start_new(struct main_window *w, int number)
{
	w->recording = 1;
	w->guided_hold = 0;
	w->run_number = number;
	if(number > w->run_number_used) w->run_number_used = number;
	w->run_start = g_get_real_time() / G_USEC_PER_SEC;
	w->run_last_snap = 0;
	// w->run_notes is kept: empty after a Pause that closed a run, or the
	// notes written in a run that had nothing to keep, which are not lost
	run_name_from_recording(w);
	if(w->last_live) {
		snapshot_destroy(w->last_live);
		w->last_live = NULL;
	}
	w->last_live_us = 0;
	trend_reset(w->active_panel->trend);
	trend_start_settling(w->active_panel->trend, w->settling_seconds);
	op_update_settling_status(w->active_panel);
	record_update(w);
	update_export_item(w);
	notes_refresh_snapshot(w);
}

/* Pause: the current run ends and goes to its own tab, kept as it is. A
 * run without any waveform has nothing to keep and leaves no tab. */
static void run_close(struct main_window *w)
{
	struct snapshot *s = session_current_run(w);
	if(s) {
		struct output_panel *op = add_new_tab(s, w->run_name, w);
		op->trend = trend_clone(w->active_panel->trend);
		op_update_trend_pages(op);
		tab_keep(op);
		update_tab_label(op->panel);
		tabs_reorder(w);
		session_mark_changed(w);
		// Its notes went with it to its tab
		free(w->run_notes);
		w->run_notes = NULL;
	}
	// The name belongs to this run only
	free(w->run_name);
	w->run_name = NULL;
	w->recording = 0;
	w->guided_hold = 0;
	if(w->last_live) {
		snapshot_destroy(w->last_live);
		w->last_live = NULL;
	}
	trend_reset(w->active_panel->trend);
	op_update_settling_status(w->active_panel);
	record_update(w);
	update_export_item(w);
	gtk_widget_set_sensitive(w->snapshot_button, FALSE);
	notes_refresh_snapshot(w);
}

static void handle_record(GtkButton *b, struct main_window *w)
{
	UNUSED(b);
	if(w->calibrate || w->calibration_stop_pending || guided_window_active(w)) return;
	if(w->recording) {
		run_close(w);
		return;
	}
	// A new run; after a long break, say how long it was: the runs are
	// separate measurements and are not joined
	int64_t end = last_run_end(w);
	run_start_new(w, next_run_number(w));
	int64_t gap = w->run_start - end;
	if(end > 0 && gap > 600 && w->session_bar) {
		char d[32];
		format_duration(d, sizeof(d), (double)gap);
		/* TRANSLATORS: notice when a new run starts; %s is a duration such as 3:10:00 */
		gchar *text = g_strdup_printf(
			_("The last run ended %s ago. The new run is a separate measurement: its Trend starts from zero."),
			d);
		gtk_info_bar_set_message_type(GTK_INFO_BAR(w->session_bar), GTK_MESSAGE_INFO);
		gtk_label_set_text(GTK_LABEL(w->session_bar_label), text);
		gtk_widget_set_visible(w->session_bar_use, FALSE);
		gtk_widget_show(w->session_bar);
		g_free(text);
	}
}

/* ---- What the guided measurement (TG-11, guided_dialog.c) asks ---- */

int interface_guided_prepare_run(struct main_window *w, const char *note)
{
	int empty = w->recording &&
		guided_run_is_empty(w->active_panel->trend->count, w->run_last_snap, w->run_notes);
	if(!empty) {
		if(w->recording) run_close(w);
		run_start_new(w, next_run_number(w));
	}
	if(note && *note) {
		gchar *notes = w->run_notes && *w->run_notes
			? g_strdup_printf("%s\n%s", note, w->run_notes)
			: g_strdup(note);
		free(w->run_notes);
		w->run_notes = strdup(notes);
		g_free(notes);
		notes_refresh_snapshot(w);
		session_mark_changed(w);
	}
	return w->run_number;
}

/* The position of the real-time tab, shown in the selector if it is the
 * selected tab; the caller starts the settling */
void interface_set_live_position(struct main_window *w, int position)
{
	if(position < POS_NONE || position >= POS_COUNT) position = POS_NONE;
	w->live_position = position;
	int p = gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook));
	GtkWidget *panel = p >= 0 ? gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), p) : NULL;
	if(panel && !g_object_get_data(G_OBJECT(panel), "op-pointer")) show_position(w, position);
}

/* Select the real-time tab (the only one without an output panel of its own) */
void interface_select_live_tab(struct main_window *w)
{
	int pages = gtk_notebook_get_n_pages(GTK_NOTEBOOK(w->notebook));
	for(int i = 0; i < pages; i++) {
		GtkWidget *panel = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), i);
		if(!g_object_get_data(G_OBJECT(panel), "op-pointer")) {
			gtk_notebook_set_current_page(GTK_NOTEBOOK(w->notebook), i);
			return;
		}
	}
}

void interface_close_run(struct main_window *w)
{
	w->guided_hold = 0;
	if(w->recording) run_close(w);
}

struct session_contents {
	struct snapshot **s;
	char **names;
	struct trend **trends;
	uint64_t count;
	const struct project_metadata *meta;
};

static int session_writer(FILE *f, void *data)
{
	struct session_contents *c = data;
	return write_file(f, c->s, c->names, c->trends, c->count, c->meta);
}

/* Write the whole session to path, safely. 0 on success. */
static int session_write(struct main_window *w, const char *path)
{
	int pages = gtk_notebook_get_n_pages(GTK_NOTEBOOK(w->notebook));
	struct snapshot **s = g_new0(struct snapshot *, pages + 1);
	char **names = g_new0(char *, pages + 1);
	struct trend **trends = g_new0(struct trend *, pages + 1);
	uint64_t n = 0;
	for(int i = 0; i < pages; i++) {
		GtkWidget *tab = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), i);
		struct output_panel *op = g_object_get_data(G_OBJECT(tab), "op-pointer");
		if(!op) continue; // the real-time tab: the current run, written last
		s[n] = op->snst;
		trends[n] = op->trend;
		names[n] = g_object_get_data(G_OBJECT(tab), "tab-name");
		n++;
	}
	// The run in progress, copied here in the GUI thread so that it is
	// coherent while the measurement goes on. Saving again writes it again
	// with the same number: it is not duplicated.
	struct snapshot *live = session_current_run(w);
	if(live) {
		s[n] = live;
		trends[n] = w->active_panel->trend;
		// Named after its recording, if it is one; otherwise it has no name
		// yet: the file gets its title ("Run 3") for older programs
		names[n++] = w->run_name;
	}
	struct session_contents c = {s, names, trends, n, &w->project};
	int failed = session_write_file_safely(path, session_writer, &c);
	if(live) snapshot_destroy(live);
	g_free(s);
	g_free(names);
	g_free(trends);
	return failed;
}

static int session_save_to(struct main_window *w, const char *path)
{
	if(session_write(w, path)) {
		session_message(w, GTK_MESSAGE_ERROR,
			_("The session could not be saved. The previous file, if any, was not changed."),
			path);
		return 0;
	}
	if(w->session_path != path) {
		g_free(w->session_path);
		w->session_path = g_strdup(path);
	}
	add_recent_file(path);
	session_mark_saved(w);
	session_remember(w, path); // Save and Save as
	return 1;
}

/* "YYYY-MM-DD <project name>.tgj", or the watch label without a project name */
static char *session_suggested_name(struct main_window *w)
{
	GDateTime *now = g_date_time_new_now_local();
	char *date = now ? g_date_time_format(now, "%Y-%m-%d") : NULL;
	if(now) g_date_time_unref(now);
	const char *name = text_set(w->project.title) ? w->project.title : w->project.watch_label;
	char *s = session_suggest_filename(date ? date : "", name);
	g_free(date);
	return s;
}

static int session_save_as(struct main_window *w)
{
	char *suggestion = session_suggested_name(w);
	char *path = choose_path_for_save(w, _("Save session"), suggestion, ".tgj");
	g_free(suggestion);
	if(!path) return 0;
	int saved = session_save_to(w, path);
	g_free(path);
	return saved;
}

static int session_save(struct main_window *w)
{
	return w->session_path ? session_save_to(w, w->session_path) : session_save_as(w);
}

/* Before the session is replaced or the program closed: 1 to go on, 0 to stop */
static int session_confirm_discard(struct main_window *w)
{
	if(!session_is_modified(w)) return 1;
	GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(w->window),
		GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_QUESTION,
		GTK_BUTTONS_NONE, "%s", _("Save the changes to the current session?"));
	gtk_message_dialog_format_secondary_text(
		GTK_MESSAGE_DIALOG(d), "%s", _("If you do not save them, they will be lost."));
	gtk_dialog_add_buttons(GTK_DIALOG(d), _("_Cancel"), GTK_RESPONSE_CANCEL, _("_Discard"),
		GTK_RESPONSE_REJECT, _("_Save"), GTK_RESPONSE_ACCEPT, NULL);
	gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_ACCEPT);
	int r = gtk_dialog_run(GTK_DIALOG(d));
	gtk_widget_destroy(d);
	if(r == GTK_RESPONSE_REJECT) return 1;
	if(r == GTK_RESPONSE_ACCEPT) return session_save(w);
	return 0;
}

static void session_bar_hide(struct main_window *w)
{
	if(w->session_bar) gtk_widget_hide(w->session_bar);
}

/* After opening: say how the watch of the session relates to the saved
 * watches. Nothing is selected, applied, added or changed by itself. */
static void session_show_watch_notice(
	struct main_window *w, int have_ref, int ref_bph, double ref_la)
{
	const char *label = w->project.watch_label;
	if(!w->session_bar || !label) {
		session_bar_hide(w);
		return;
	}
	int bph;
	double la;
	gchar *text = NULL;
	int can_use = 0;
	GtkMessageType type = GTK_MESSAGE_INFO;
	if(get_watch(w, label, &bph, &la)) {
		text = g_strdup_printf(
			_("The watch \"%s\" of this session is not among the saved watches. Nothing was added or changed."),
			label);
	} else if(have_ref && (bph != ref_bph || fabs(la - ref_la) >= 0.05)) {
		gchar *now = bph ? g_strdup_printf("%d bph", bph) : g_strdup(_("bph guess"));
		gchar *then =
			ref_bph ? g_strdup_printf("%d bph", ref_bph) : g_strdup(_("bph guess"));
		type = GTK_MESSAGE_WARNING;
		text = g_strdup_printf(
			_("The saved watch \"%s\" has other settings (%s, lift angle %g\xC2\xB0) than the last measurement of this session (%s, lift angle %g\xC2\xB0). Nothing was changed."),
			label, now, la, then, ref_la);
		g_free(now);
		g_free(then);
	} else if(!g_strcmp0(selected_watch(w), label) && w->bph == bph &&
		fabs(w->la - la) < 0.05) {
		session_bar_hide(w); // already in use
		return;
	} else {
		text = g_strdup_printf(
			_("This session was measured with the watch \"%s\"."), label);
		can_use = 1;
	}
	gtk_info_bar_set_message_type(GTK_INFO_BAR(w->session_bar), type);
	gtk_label_set_text(GTK_LABEL(w->session_bar_label), text);
	gtk_widget_set_visible(w->session_bar_use, can_use);
	gtk_widget_show(w->session_bar);
	g_free(text);
}

/* "Use this watch": select it and apply its bph and lift angle to the live
 * measurement, as if picked in the selector */
static void session_use_watch(struct main_window *w)
{
	const char *label = w->project.watch_label;
	int bph;
	double la;
	if(!label || get_watch(w, label, &bph, &la)) {
		session_bar_hide(w);
		return;
	}
	gtk_notebook_set_current_page(GTK_NOTEBOOK(w->notebook),
		gtk_notebook_page_num(GTK_NOTEBOOK(w->notebook), w->active_panel->panel));
	if(!w->controls_active || w->calibrate || w->calibration_stop_pending) return;
	watch_select(w, label);
	watch_remember(w, label);
	watch_apply(w, bph, la);
	session_bar_hide(w);
}

static void handle_session_bar_response(GtkInfoBar *bar, gint response, struct main_window *w)
{
	UNUSED(bar);
	if(response == GTK_RESPONSE_ACCEPT)
		session_use_watch(w);
	else
		session_bar_hide(w);
}

/* Close the snapshot tabs, empty the project and start the live statistics
 * over. The settings and the live measurement itself are not touched. */
static void session_clear(struct main_window *w)
{
	w->session_updating++;
	int i = 0;
	while(i < gtk_notebook_get_n_pages(GTK_NOTEBOOK(w->notebook))) {
		GtkWidget *tab = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), i);
		if(!g_object_get_data(G_OBJECT(tab), "op-pointer")) { // the real-time tab
			i++;
			continue;
		}
		gtk_widget_destroy(tab);
	}
	w->session_updating--;
	project_metadata_free(&w->project);
	notes_panel_show_project(w->notes);
	g_free(w->session_path);
	w->session_path = NULL;
	// The live readings and notes so far belong to the previous session
	free(w->run_notes);
	w->run_notes = NULL;
	w->run_last_snap = 0;
	w->run_number_used = 0; // the numbers start again in the next session
	if(w->last_live) {
		snapshot_destroy(w->last_live);
		w->last_live = NULL;
	}
	trend_reset(w->active_panel->trend);
	trend_start_settling(w->active_panel->trend, w->settling_seconds);
	op_update_settling_status(w->active_panel);
	session_bar_hide(w);
	update_export_item(w);
	gtk_widget_queue_draw(w->notebook);
}

/* A new session records at once, as when the program starts */
static int session_new(struct main_window *w)
{
	if(!session_confirm_discard(w)) return 0;
	session_clear(w);
	session_set_watch_label(w, selected_watch(w));
	run_start_new(w, 1);
	session_mark_saved(w);
	return 1;
}

/* ---- File > Open recent (TG-36) ---- */

static int session_open(struct main_window *w, const char *path);

static void handle_open_recent(GtkMenuItem *item, struct main_window *w)
{
	// Copied: opening the session rebuilds this menu
	gchar *path = g_strdup(g_object_get_data(G_OBJECT(item), "path"));
	if(!path) return;
	if(!g_file_test(path, G_FILE_TEST_IS_REGULAR)) {
		// The session in use stays as it is
		session_message(w, GTK_MESSAGE_ERROR,
			_("The session file cannot be found. It may have been moved, renamed or deleted, or be on a drive that is not connected."),
			path);
	} else
		session_open(w, path); // asks first about unsaved changes
	g_free(path);
}

/* gtk_widget_destroy() cannot be given to gtk_container_foreach() directly:
 * its type is not that of a GtkCallback, and calling a function through a
 * pointer of another type is undefined behaviour */
static void destroy_child(GtkWidget *child, gpointer data)
{
	UNUSED(data);
	gtk_widget_destroy(child);
}

void container_clear(GtkContainer *container)
{
	gtk_container_foreach(container, destroy_child, NULL);
}

/* The entries of File > Open recent, from the settings: the file name,
 * with the whole path as tooltip */
static void recent_menu_update(struct main_window *w)
{
	if(!w->recent_menu) return;
	container_clear(GTK_CONTAINER(w->recent_menu));
	gchar **list = session_recent_read(w->config_file, RECENT_SESSIONS_MAX);
	int n = 0;
	for(; list[n]; n++) {
		gchar *base = g_path_get_basename(list[n]);
		// Numbered, without mnemonics: a file name may contain "_"
		gchar *label = g_strdup_printf("%d. %s", n + 1, base);
		GtkWidget *item = gtk_menu_item_new_with_label(label);
		gtk_widget_set_tooltip_text(item, list[n]);
		g_object_set_data_full(G_OBJECT(item), "path", g_strdup(list[n]), g_free);
		g_signal_connect(item, "activate", G_CALLBACK(handle_open_recent), w);
		gtk_menu_shell_append(GTK_MENU_SHELL(w->recent_menu), item);
		gtk_widget_show(item);
		g_free(label);
		g_free(base);
	}
	g_strfreev(list);
	g_object_set_data(G_OBJECT(w->recent_item), "has-entries", GINT_TO_POINTER(n > 0));
	gtk_widget_set_sensitive(
		w->recent_item, n > 0 && !w->calibrate && !w->calibration_stop_pending);
}

/* A session file opened or saved: first in File > Open recent, kept in the settings */
static void session_remember(struct main_window *w, const char *path)
{
	if(!w->config_file || !path) return;
	gchar **old = session_recent_read(w->config_file, RECENT_SESSIONS_MAX);
	gchar **list = session_recent_add((const gchar *const *)old, path, RECENT_SESSIONS_MAX);
	session_recent_write(w->config_file, (const gchar *const *)list);
	g_strfreev(old);
	g_strfreev(list);
	save_config(w);
	recent_menu_update(w);
}

static int session_open(struct main_window *w, const char *path)
{
	if(!session_confirm_discard(w)) return 0;
	FILE *f = fopen_check((char *)path, "rb", w);
	if(!f) return 0;
	struct snapshot **s;
	char **names;
	struct trend **trends;
	uint64_t cnt;
	struct project_metadata meta;
	int failed = read_file(f, &s, &names, &trends, &cnt, &meta);
	fclose(f);
	gchar *base = g_path_get_basename(path);
	if(failed) {
		GtkWidget *dialog = gtk_message_dialog_new(GTK_WINDOW(w->window), 0,
			GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE, _("Error reading file: %s"), base);
		gtk_dialog_run(GTK_DIALOG(dialog));
		gtk_widget_destroy(dialog);
		g_free(base);
		return 0;
	}
	// Snapshots without a name (older files) are named after the file
	size_t len = strlen(base);
	if(len > 4 && !g_ascii_strcasecmp(".tgj", base + len - 4)) base[len - 4] = 0;

	session_clear(w);
	w->session_updating++;
	w->project = meta; // owned by the session from now on
	notes_panel_show_project(w->notes);
	int have_ref = cnt > 0;
	int ref_bph = cnt ? s[cnt - 1]->bph : 0;
	double ref_la = cnt ? s[cnt - 1]->la : 0;
	// Runs without a number (files of 0.11.x before runs) are numbered in order
	int next = 1;
	for(uint64_t i = 0; i < cnt; i++)
		if(s[i]->saved_state && s[i]->run >= next) next = s[i]->run + 1;
	for(uint64_t i = 0; i < cnt; i++)
		if(s[i]->saved_state && s[i]->run <= 0) s[i]->run = next++;
	// Snapshots of a run without a number (files before "snap") are numbered
	// in the order they were taken, which is their order in the file
	for(uint64_t i = 0; i < cnt; i++) {
		if(s[i]->saved_state || s[i]->run <= 0 || s[i]->snap > 0) continue;
		int max = 0;
		for(uint64_t j = 0; j < cnt; j++)
			if(!s[j]->saved_state && s[j]->run == s[i]->run && s[j]->snap > max)
				max = s[j]->snap;
		s[i]->snap = max + 1;
	}
	for(uint64_t i = 0; i < cnt; i++) {
		// A snapshot without a name or numbers (older files) is named after the file
		int numbered = s[i]->saved_state || (s[i]->run > 0 && s[i]->snap > 0);
		struct output_panel *op = add_new_tab(s[i],
			names[i]	   ? names[i]
				: numbered ? NULL
					   : base,
			w);
		// Runs have a Trend; snapshots of older files may have one too, kept
		op->trend = trends[i];
		op_update_trend_pages(op);
		tab_keep(op); // measurements in the file are kept
		update_tab_label(op->panel);
		free(names[i]);
	}
	free(s);
	free(names);
	free(trends);
	g_free(base);
	tabs_reorder(w);
	w->session_path = g_strdup(path);
	w->session_updating--;
	// An opened session is paused: Record starts its next run
	w->recording = 0;
	w->run_number = next_run_number(w);
	// Its runs keep their numbers even if they are deleted before Record
	w->run_number_used = w->run_number - 1;
	record_update(w);
	notes_refresh_snapshot(w);
	add_recent_file(path);
	session_remember(w, path);
	update_export_item(w);
	session_mark_saved(w);
	session_show_watch_notice(w, have_ref, ref_bph, ref_la);
	return 1;
}

/* The user picked another watch in the selector (name NULL: none). With
 * measurements in the session, ask whether to start a new session or to
 * associate this one with that watch; the measurements keep their names
 * and settings either way. Returns 0 if cancelled: the selection is put
 * back to the watch of the session. */
static int session_watch_change_allowed(struct main_window *w, const char *name)
{
	const char *current = w->project.watch_label;
	if(!g_strcmp0(name, current)) return 1;
	if(!session_snapshot_count(w) && !w->session_path) {
		session_set_watch_label(w, name); // nothing measured yet
		return 1;
	}
	gchar *chosen = g_strdup(name);
	gchar *question = chosen
		? g_strdup_printf(_("Use the watch \"%s\" for this session?"), chosen)
		: g_strdup(_("Remove the watch from this session?"));
	GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(w->window),
		GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_QUESTION,
		GTK_BUTTONS_NONE, "%s", question);
	gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d), "%s",
		_("The session already has measurements. Start a new session for the other watch, or associate this session with it. The measurements keep their own settings and names."));
	gtk_dialog_add_buttons(GTK_DIALOG(d), _("_Cancel"), GTK_RESPONSE_CANCEL, _("_New session"),
		1, _("_Associate"), 2, NULL);
	gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_CANCEL);
	int r = gtk_dialog_run(GTK_DIALOG(d));
	gtk_widget_destroy(d);
	g_free(question);

	int allowed = 0;
	if(r == 1 && session_new(w)) {
		session_set_watch_label(w, chosen);
		watch_select(w, chosen); // closing the tabs may have restored another one
		allowed = 1;
	} else if(r == 2) {
		session_set_watch_label(w, chosen);
		session_mark_changed(w);
		allowed = 1;
	}
	if(!allowed) watch_select(w, w->project.watch_label);
	g_free(chosen);
	return allowed;
}

static void handle_new_session(GtkMenuItem *m, struct main_window *w)
{
	UNUSED(m);
	session_new(w);
}

static void handle_save(GtkMenuItem *m, struct main_window *w)
{
	UNUSED(m);
	session_save(w);
}

static void handle_save_as(GtkMenuItem *m, struct main_window *w)
{
	UNUSED(m);
	session_save_as(w);
}

static gboolean localized_csv_available(void)
{
	const char *msgid = "Localized CSV (semicolon, decimal comma)";
	return strcmp(_(msgid), msgid) != 0;
}

static char *csv_suggested_name(struct main_window *w)
{
	int page = gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook));
	GtkWidget *tab =
		page >= 0 ? gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), page) : NULL;
	if(!tab) return NULL;

	struct output_panel *op = g_object_get_data(G_OBJECT(tab), "op-pointer");
	const char *clock_name =
		op ? g_object_get_data(G_OBJECT(tab), "tab-name") : selected_watch(w);
	GDateTime *now = g_date_time_new_now_local();
	if(!now) return NULL;
	char *timestamp = g_date_time_format(now, "%Y-%m-%d %H-%M");
	g_date_time_unref(now);
	if(!timestamp) return NULL;

	char *safe_name = clock_name ? g_strdup(clock_name) : NULL;
	if(safe_name) {
		g_strstrip(safe_name);
		for(char *p = safe_name; *p; p++)
			if((guchar)*p < 0x20 || strchr("\\/:*?\"<>|", *p)) *p = '_';
		size_t length = strlen(safe_name);
		while(length && (safe_name[length - 1] == ' ' || safe_name[length - 1] == '.'))
			safe_name[--length] = '_';
		if(!length) {
			g_free(safe_name);
			safe_name = NULL;
		}
	}

	char *suggestion = safe_name ? g_strdup_printf("%s %s.csv", timestamp, safe_name)
				     : g_strconcat(timestamp, ".csv", NULL);
	g_free(safe_name);
	g_free(timestamp);
	return suggestion;
}

static void export_trend_csv(GtkMenuItem *m, struct main_window *w)
{
	UNUSED(m);
	struct trend *trend = current_trend(w, NULL);
	if(!trend || !trend->count) return;

	char *suggestion = csv_suggested_name(w);
	if(!suggestion) {
		GtkWidget *dialog =
			gtk_message_dialog_new(GTK_WINDOW(w->window), 0, GTK_MESSAGE_ERROR,
				GTK_BUTTONS_CLOSE, _("Could not create the export filename."));
		gtk_dialog_run(GTK_DIALOG(dialog));
		gtk_widget_destroy(dialog);
		return;
	}

	GtkWidget *format_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	GtkWidget *format_label = gtk_label_new(_("CSV format"));
	gtk_box_pack_start(GTK_BOX(format_box), format_label, FALSE, FALSE, 0);
	GtkWidget *format_combo = gtk_combo_box_text_new();
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(format_combo), "portable",
		_("Portable CSV (comma, decimal point)"));
	gboolean has_localized_format = localized_csv_available();
	if(has_localized_format)
		gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(format_combo), "localized",
			_("Localized CSV (semicolon, decimal comma)"));
	gtk_combo_box_set_active(GTK_COMBO_BOX(format_combo),
		w->csv_format == CSV_FORMAT_LOCALIZED && has_localized_format ? 1 : 0);
	gtk_box_pack_start(GTK_BOX(format_box), format_combo, FALSE, FALSE, 0);

	int format = w->csv_format;
	FILE *f = choose_file_for_save_with_options(w, _("Export Trend as CSV"), suggestion, ".csv",
		format_box, format_combo, &format, 1);
	g_free(suggestion);
	if(format != w->csv_format) {
		w->csv_format = format;
		save_config(w);
	}
	if(!f) return;

	char separator, decimal;
	if(format == CSV_FORMAT_PORTABLE) {
		separator = ',';
		decimal = '.';
	} else if(format == CSV_FORMAT_LOCALIZED && has_localized_format) {
		separator = ';';
		decimal = ',';
	} else {
		fclose(f);
		GtkWidget *dialog = gtk_message_dialog_new(GTK_WINDOW(w->window), 0,
			GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE, _("Invalid CSV format."));
		gtk_dialog_run(GTK_DIALOG(dialog));
		gtk_widget_destroy(dialog);
		return;
	}

	int write_error = write_trend_csv(f, trend, separator, decimal);
	if(fclose(f)) write_error = 1;
	if(write_error) {
		GtkWidget *dialog = gtk_message_dialog_new(GTK_WINDOW(w->window), 0,
			GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE, _("Error writing file"));
		gtk_dialog_run(GTK_DIALOG(dialog));
		gtk_widget_destroy(dialog);
	}
}

static void handle_open_session(GtkMenuItem *m, struct main_window *w)
{
	UNUSED(m);
	GtkWidget *dialog = gtk_file_chooser_dialog_new(_("Open session"), GTK_WINDOW(w->window),
		GTK_FILE_CHOOSER_ACTION_OPEN, _("Cancel"), GTK_RESPONSE_CANCEL, _("Open"),
		GTK_RESPONSE_ACCEPT, NULL);
	GtkFileChooser *chooser = GTK_FILE_CHOOSER(dialog);

	chooser_set_filters(chooser, ".tgj");

	if(w->session_path) {
		gchar *dir = g_path_get_dirname(w->session_path);
		gtk_file_chooser_set_current_folder(chooser, dir);
		g_free(dir);
	}

	char *filename = NULL;
	if(GTK_RESPONSE_ACCEPT == gtk_dialog_run(GTK_DIALOG(dialog))) {
		GFile *gf = gtk_file_chooser_get_file(chooser);
		if(gf) {
			filename = g_file_get_path(gf);
			g_object_unref(gf);
		}
	}
	gtk_widget_destroy(dialog);

	if(filename) {
		session_open(w, filename);
		g_free(filename);
	}
}

/* Recordings (TG-07) */

static GtkWidget *dialog_grid_row(GtkWidget *grid, int row, const char *title, GtkWidget *value)
{
	GtkWidget *label = gtk_label_new(title);
	gtk_widget_set_halign(label, GTK_ALIGN_END);
	gtk_grid_attach(GTK_GRID(grid), label, 0, row, 1, 1);
	if(GTK_IS_LABEL(value)) gtk_label_set_xalign(GTK_LABEL(value), 0);
	gtk_widget_set_hexpand(value, TRUE);
	gtk_grid_attach(GTK_GRID(grid), value, 1, row, 1, 1);
	return value;
}

/* The watch fields of the recording dialog: a saved watch fills in its beat
 * rate and lift angle, and editing those drops the watch */
struct recording_watch {
	struct main_window *w;
	GtkWidget *watch, *bph, *la;
	int updating;
};

static void recording_watch_changed(GtkComboBox *combo, struct recording_watch *r)
{
	const gchar *name = gtk_combo_box_get_active_id(combo);
	int bph;
	double la;
	if(r->updating || !name || !*name || get_watch(r->w, name, &bph, &la)) return;
	r->updating++;
	bph_combo_show(r->bph, bph);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(r->la), la);
	r->updating--;
}

static void recording_values_changed(GtkWidget *widget, struct recording_watch *r)
{
	UNUSED(widget);
	if(r->updating) return;
	const gchar *name = gtk_combo_box_get_active_id(GTK_COMBO_BOX(r->watch));
	if(name && *name &&
		!watch_matches(r->w, name, bph_combo_value(r->bph),
			gtk_spin_button_get_value(GTK_SPIN_BUTTON(r->la)))) {
		r->updating++;
		gtk_combo_box_set_active_id(GTK_COMBO_BOX(r->watch), "");
		r->updating--;
	}
}

/* The watch, beat rate and lift angle chosen for a recording, set as if
 * chosen in the top bar. Returns 0 if the user cancels the change of the
 * watch of the session. */
static int recording_use_watch(struct main_window *w, const char *watch, int bph, double la)
{
	if(g_strcmp0(watch, selected_watch(w))) {
		watch_select(w, watch);
		if(!session_watch_change_allowed(w, watch)) return 0;
		watch_remember(w, watch);
	}
	watch_apply(w, bph, la);
	watch_sync_selection(w);
	return 1;
}

/* What the recording is, and the channel, watch and calibration to use with it */
static void recording_options_dialog(struct main_window *w, const char *path)
{
	struct audio_file_info info = {0};
	char *message = NULL;
	if(audio_file_probe(path, &info, &message)) {
		error("%s", message ? message : _("The recording could not be opened."));
		g_free(message);
		return;
	}

	/* TRANSLATORS: a WAV or FLAC file used as the audio input: it is imported,
	 * it is not a session file that is opened */
	GtkWidget *dialog = gtk_dialog_new_with_buttons(_("Import recording"),
		GTK_WINDOW(w->window), GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
		/* TRANSLATORS: button of the Import recording dialog */
		_("_Cancel"), GTK_RESPONSE_CANCEL, _("_Import"), GTK_RESPONSE_ACCEPT, NULL);
	gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_ACCEPT);
	gtk_window_set_resizable(GTK_WINDOW(dialog), FALSE);

	GtkWidget *grid = gtk_grid_new();
	gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
	gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
	gtk_container_set_border_width(GTK_CONTAINER(grid), 12);
	gtk_container_add(GTK_CONTAINER(gtk_dialog_get_content_area(GTK_DIALOG(dialog))), grid);

	int row = 0;
	gchar *name = g_path_get_basename(info.path);
	GtkWidget *name_label = gtk_label_new(name);
	gtk_label_set_ellipsize(GTK_LABEL(name_label), PANGO_ELLIPSIZE_MIDDLE);
	gtk_label_set_max_width_chars(GTK_LABEL(name_label), 50);
	gtk_widget_set_tooltip_text(name_label, info.path);
	dialog_grid_row(grid, row++, _("File"), name_label);
	g_free(name);

	gchar *text = g_strdup_printf("%g kHz", info.sample_rate / 1000.0);
	dialog_grid_row(grid, row++, _("Sample rate"), gtk_label_new(text));
	g_free(text);

	char duration[32];
	format_duration(duration, sizeof(duration), info.duration);
	dialog_grid_row(grid, row++, _("Duration"), gtk_label_new(duration));

	GtkWidget *channel_combo = NULL;
	if(info.channels > 1) {
		channel_combo = gtk_combo_box_text_new();
		gtk_combo_box_text_append(
			GTK_COMBO_BOX_TEXT(channel_combo), "-1", _("All channels mixed"));
		for(int i = 0; i < info.channels; i++) {
			char id[16];
			snprintf(id, sizeof(id), "%d", i);
			/* TRANSLATORS: one channel of a recording; %d is its number, from 1 */
			gchar *label = g_strdup_printf(_("Channel %d"), i + 1);
			gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(channel_combo), id, label);
			g_free(label);
		}
		gtk_combo_box_set_active(GTK_COMBO_BOX(channel_combo), 0);
		gtk_widget_set_tooltip_text(channel_combo,
			_("Use one channel when only it has the microphone,\n"
			  "or when the other one is noisier."));
		dialog_grid_row(grid, row++, _("Channel"), channel_combo);
	}

	// The watch in the recording: a wrong beat rate gives no results at all
	struct recording_watch r = {.w = w, .updating = 1};
	r.watch = gtk_combo_box_text_new();
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(r.watch), "", _(WATCH_NONE_LABEL));
	gchar **names = list_watches(w);
	for(int i = 0; names[i]; i++)
		gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(r.watch), names[i], names[i]);
	g_strfreev(names);
	const char *current_watch = selected_watch(w);
	if(!current_watch || !gtk_combo_box_set_active_id(GTK_COMBO_BOX(r.watch), current_watch))
		gtk_combo_box_set_active_id(GTK_COMBO_BOX(r.watch), "");
	gtk_widget_set_tooltip_text(r.watch, _("Saved watches (bph and lift angle)"));
	dialog_grid_row(grid, row++, _("Watch"), r.watch);

	r.bph = bph_combo_new();
	bph_combo_show(r.bph, w->bph);
	gtk_widget_set_halign(r.bph, GTK_ALIGN_START);
	gtk_widget_set_tooltip_text(r.bph,
		_("The beat rate of the watch in the recording,\n"
		  "or \"guess\" to detect it."));
	dialog_grid_row(grid, row++, _("Beats per hour (bph)"), r.bph);

	r.la = gtk_spin_button_new_with_range(MIN_LA, MAX_LA, 1);
	gtk_entry_set_width_chars(GTK_ENTRY(r.la), 4);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(r.la), w->la);
	gtk_widget_set_halign(r.la, GTK_ALIGN_START);
	dialog_grid_row(grid, row++, _("Lift angle (degrees)"), r.la);
	r.updating = 0;
	g_signal_connect(r.watch, "changed", G_CALLBACK(recording_watch_changed), &r);
	g_signal_connect(r.bph, "changed", G_CALLBACK(recording_values_changed), &r);
	g_signal_connect(r.la, "value-changed", G_CALLBACK(recording_values_changed), &r);

	GtkWidget *cal_spin = gtk_spin_button_new_with_range(MIN_CAL, MAX_CAL, 1);
	gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(cal_spin), FALSE);
	gtk_entry_set_width_chars(GTK_ENTRY(cal_spin), 6);
	g_signal_connect(cal_spin, "output", G_CALLBACK(output_cal), NULL);
	g_signal_connect(cal_spin, "input", G_CALLBACK(input_cal), NULL);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(cal_spin), w->cal);
	dialog_grid_row(grid, row++, _("Calibration (s/d)"), cal_spin);
	gtk_widget_set_halign(cal_spin, GTK_ALIGN_START);

	GtkWidget *help = gtk_label_new(
		_("The calibration of the sound card the recording was made with. "
		  "It is used while the recording is the input; the input device keeps its own."));
	gtk_label_set_xalign(GTK_LABEL(help), 0);
	gtk_label_set_line_wrap(GTK_LABEL(help), TRUE);
	gtk_label_set_max_width_chars(GTK_LABEL(help), 50);
	gtk_grid_attach(GTK_GRID(grid), help, 0, row++, 2, 1);

	gtk_widget_show_all(dialog);
	int response = gtk_dialog_run(GTK_DIALOG(dialog));
	int channel = AUDIO_FILE_MIX;
	if(channel_combo) {
		const gchar *id = gtk_combo_box_get_active_id(GTK_COMBO_BOX(channel_combo));
		if(id) channel = atoi(id);
	}
	gtk_spin_button_update(GTK_SPIN_BUTTON(cal_spin));
	int cal = (int)gtk_spin_button_get_value(GTK_SPIN_BUTTON(cal_spin));
	gchar *watch = g_strdup(gtk_combo_box_get_active_id(GTK_COMBO_BOX(r.watch)));
	int bph = bph_combo_value(r.bph);
	if(bph < 0) bph = 0;
	gtk_spin_button_update(GTK_SPIN_BUTTON(r.la));
	double la = gtk_spin_button_get_value(GTK_SPIN_BUTTON(r.la));
	gtk_widget_destroy(dialog);

	if(response == GTK_RESPONSE_ACCEPT &&
		recording_use_watch(w, watch && *watch ? watch : NULL, bph, la) &&
		request_audio_file(w, info.path, channel, cal))
		error("%s", _("The recording cannot be opened now."));
	g_free(watch);
	audio_file_info_clear(&info);
}

/* File > Import recording…, and "Audio file…" in the audio settings */
void open_recording_dialog(struct main_window *w)
{
	static gchar *folder = NULL; // where the last recording was chosen
	if(w->calibrate || w->calibration_stop_pending || w->restart_audio || w->restart_algorithm)
		return;
	GtkWidget *dialog = gtk_file_chooser_dialog_new(_("Import recording"),
		GTK_WINDOW(w->window), GTK_FILE_CHOOSER_ACTION_OPEN, _("Cancel"),
		GTK_RESPONSE_CANCEL, _("_Import"), GTK_RESPONSE_ACCEPT, NULL);
	GtkFileChooser *chooser = GTK_FILE_CHOOSER(dialog);

	GtkFileFilter *filter = gtk_file_filter_new();
	/* TRANSLATORS: file type in the file chooser */
	gtk_file_filter_set_name(filter, _("Recordings (WAV, FLAC)"));
	gtk_file_filter_add_pattern(filter, "*.wav");
	gtk_file_filter_add_pattern(filter, "*.WAV");
	gtk_file_filter_add_pattern(filter, "*.flac");
	gtk_file_filter_add_pattern(filter, "*.FLAC");
	gtk_file_chooser_add_filter(chooser, filter);
	GtkFileFilter *all_filter = gtk_file_filter_new();
	gtk_file_filter_set_name(all_filter, _("All files"));
	gtk_file_filter_add_pattern(all_filter, "*");
	gtk_file_chooser_add_filter(chooser, all_filter);
	gtk_file_chooser_set_filter(chooser, filter);
	if(folder) gtk_file_chooser_set_current_folder(chooser, folder);

	gchar *path = NULL;
	if(gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
		GFile *gf = gtk_file_chooser_get_file(chooser);
		if(gf) {
			path = g_file_get_path(gf);
			g_object_unref(gf);
		}
	}
	gtk_widget_destroy(dialog);
	if(!path) return;

	g_free(folder);
	folder = g_path_get_dirname(path);
	gchar *utf8 = g_filename_to_utf8(path, -1, NULL, NULL, NULL);
	if(utf8) recording_options_dialog(w, utf8);
	g_free(utf8);
	g_free(path);
}

/* The recording again from its start, in a new run, with the same channel and cal */
static void file_restart(struct main_window *w)
{
	const struct audio_file_info *info = audio_file_get_info();
	if(!info) return;
	gchar *path = g_strdup(info->path);
	request_audio_file(w, path, info->channel, w->cal);
	g_free(path);
}

static void handle_file_play(GtkButton *b, struct main_window *w)
{
	UNUSED(b);
	switch(audio_file_get_state()) {
	case AUDIO_FILE_PLAYING: audio_file_pause(); break;
	case AUDIO_FILE_PAUSED: audio_file_play(); break;
	case AUDIO_FILE_FINISHED: file_restart(w); break;
	default: break;
	}
	file_player_update(w);
}

static void handle_file_restart(GtkButton *b, struct main_window *w)
{
	UNUSED(b);
	file_restart(w);
}

static void handle_file_speed(GtkToggleButton *b, struct main_window *w)
{
	if(w->file_updating) return;
	audio_file_set_max_speed(gtk_toggle_button_get_active(b));
}

/* Back to the input device of the audio settings */
static void handle_file_close(GtkButton *b, struct main_window *w)
{
	UNUSED(b);
	request_audio_restart(
		w, w->pending_audio_api, w->pending_audio_device, w->pending_audio_rate);
}

static void set_button_icon(GtkWidget *button, const char *icon)
{
	const gchar *current = NULL;
	GtkWidget *image = gtk_button_get_image(GTK_BUTTON(button));
	if(image && GTK_IS_IMAGE(image)) gtk_image_get_icon_name(GTK_IMAGE(image), &current, NULL);
	if(!current || strcmp(current, icon))
		gtk_button_set_image(GTK_BUTTON(button),
			gtk_image_new_from_icon_name(icon, GTK_ICON_SIZE_BUTTON));
}

/* The recording player: shown only while a recording is the input */
static void file_player_update(struct main_window *w)
{
	if(!w->file_player) return;
	const struct audio_file_info *info = audio_file_get_info();
	int show = info != NULL;
	if(gtk_widget_get_visible(w->file_player) != show) {
		if(show) {
			gtk_widget_show(w->file_player);
		} else {
			// Shown again where the user left it
			int x, y;
			gtk_window_get_position(GTK_WINDOW(w->file_player), &x, &y);
			g_object_set_data(G_OBJECT(w->file_player), "placed", GINT_TO_POINTER(1));
			g_object_set_data(G_OBJECT(w->file_player), "x", GINT_TO_POINTER(x));
			g_object_set_data(G_OBJECT(w->file_player), "y", GINT_TO_POINTER(y));
			gtk_widget_hide(w->file_player);
		}
	}
	if(!show) return;

	gchar *name = g_path_get_basename(info->path);
	if(g_strcmp0(gtk_label_get_text(GTK_LABEL(w->file_name_label)), name)) {
		gtk_label_set_text(GTK_LABEL(w->file_name_label), name);
		gtk_widget_set_tooltip_text(w->file_name_label, info->path);
	}
	g_free(name);

	enum audio_file_state state = audio_file_get_state();
	int locked = w->calibrate || w->calibration_stop_pending || w->restart_algorithm ||
		w->restart_audio;
	// Calibration measures in real time: the recording is analysed at 1x meanwhile
	if((w->calibrate || w->calibration_stop_pending) && audio_file_get_max_speed())
		audio_file_set_max_speed(0);
	const char *label;
	if(state == AUDIO_FILE_PLAYING) {
		set_button_icon(w->file_play_button, "media-playback-pause-symbolic");
		/* TRANSLATORS: button of the recording player: stop playing the recording for now */
		label = _("Pause");
		gtk_widget_set_tooltip_text(w->file_play_button,
			_("Pause the playback of the recording.\n"
			  "The run goes on when it plays again."));
	} else {
		set_button_icon(w->file_play_button, "media-playback-start-symbolic");
		/* TRANSLATORS: button of the recording player */
		label = _("Play");
		gtk_widget_set_tooltip_text(w->file_play_button,
			state == AUDIO_FILE_FINISHED
				? _("Play the recording again from its start, in a new run.")
				: _("Play the recording."));
	}
	if(g_strcmp0(gtk_button_get_label(GTK_BUTTON(w->file_play_button)), label))
		gtk_button_set_label(GTK_BUTTON(w->file_play_button), label);
	gtk_widget_set_sensitive(w->file_play_button,
		!locked || state == AUDIO_FILE_PLAYING ||
			(state == AUDIO_FILE_PAUSED && !w->restart_audio));
	gtk_widget_set_sensitive(w->file_restart_button, !locked);
	// Maximum speed is of no use at the end, and calibration needs real time
	gtk_widget_set_sensitive(w->file_speed_button, !locked && state != AUDIO_FILE_FINISHED);
	gtk_widget_set_sensitive(w->file_close_button, !locked && w->controls_active);

	double duration = info->duration;
	double position = audio_file_position();
	if(position > duration) position = duration;
	gtk_progress_bar_set_fraction(
		GTK_PROGRESS_BAR(w->file_progress), duration > 0 ? position / duration : 0);
	char a[32], b[32], text[80];
	format_duration(a, sizeof(a), position);
	format_duration(b, sizeof(b), duration);
	snprintf(text, sizeof(text), "%s / %s", a, b);
	gtk_progress_bar_set_text(GTK_PROGRESS_BAR(w->file_progress), text);

	w->file_updating = 1;
	gtk_toggle_button_set_active(
		GTK_TOGGLE_BUTTON(w->file_speed_button), audio_file_get_max_speed());
	w->file_updating = 0;
}

/* Closing the player closes the recording, as its Close button does */
static gboolean file_player_delete(GtkWidget *widget, GdkEvent *event, struct main_window *w)
{
	UNUSED(widget);
	UNUSED(event);
	if(gtk_widget_get_sensitive(w->file_close_button)) handle_file_close(NULL, w);
	return TRUE;
}

static void file_player_map(GtkWidget *player, struct main_window *w)
{
	UNUSED(w);
	if(g_object_get_data(G_OBJECT(player), "placed"))
		gtk_window_move(GTK_WINDOW(player),
			GPOINTER_TO_INT(g_object_get_data(G_OBJECT(player), "x")),
			GPOINTER_TO_INT(g_object_get_data(G_OBJECT(player), "y")));
}

/* A small window of its own, over the main window, so that its controls are
 * not taken for those of the run (Pause, Snapshot) */
static void make_file_player(struct main_window *w)
{
	GtkWidget *player = gtk_window_new(GTK_WINDOW_TOPLEVEL);
	w->file_player = player;
	/* TRANSLATORS: title of the window with the controls of a recording used as input */
	gtk_window_set_title(GTK_WINDOW(player), _("Recording player"));
	gtk_window_set_transient_for(GTK_WINDOW(player), GTK_WINDOW(w->window));
	gtk_window_set_destroy_with_parent(GTK_WINDOW(player), TRUE);
	gtk_window_set_type_hint(GTK_WINDOW(player), GDK_WINDOW_TYPE_HINT_UTILITY);
	gtk_window_set_skip_taskbar_hint(GTK_WINDOW(player), TRUE);
	gtk_window_set_resizable(GTK_WINDOW(player), FALSE);
	gtk_window_set_position(GTK_WINDOW(player), GTK_WIN_POS_CENTER_ON_PARENT);
	// The keyboard stays with the main window (Ctrl+Space, ...)
	gtk_window_set_focus_on_map(GTK_WINDOW(player), FALSE);
	g_signal_connect(player, "delete-event", G_CALLBACK(file_player_delete), w);
	g_signal_connect(player, "map", G_CALLBACK(file_player_map), w);
	g_signal_connect(player, "destroy", G_CALLBACK(gtk_widget_destroyed), &w->file_player);

	GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	gtk_container_set_border_width(GTK_CONTAINER(vbox), 8);
	gtk_container_add(GTK_CONTAINER(player), vbox);

	w->file_name_label = gtk_label_new(NULL);
	gtk_label_set_xalign(GTK_LABEL(w->file_name_label), 0);
	gtk_label_set_ellipsize(GTK_LABEL(w->file_name_label), PANGO_ELLIPSIZE_MIDDLE);
	gtk_label_set_max_width_chars(GTK_LABEL(w->file_name_label), 45);
	gtk_box_pack_start(GTK_BOX(vbox), w->file_name_label, FALSE, FALSE, 0);

	w->file_progress = gtk_progress_bar_new();
	gtk_progress_bar_set_show_text(GTK_PROGRESS_BAR(w->file_progress), TRUE);
	gtk_widget_set_size_request(w->file_progress, 320, -1);
	gtk_widget_set_tooltip_text(
		w->file_progress, _("Position in the recording and its length."));
	gtk_box_pack_start(GTK_BOX(vbox), w->file_progress, FALSE, FALSE, 0);

	GtkWidget *hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_box_pack_start(GTK_BOX(vbox), hbox, FALSE, FALSE, 0);

	w->file_play_button = gtk_button_new_with_label(_("Play"));
	gtk_button_set_always_show_image(GTK_BUTTON(w->file_play_button), TRUE);
	set_button_icon(w->file_play_button, "media-playback-start-symbolic");
	gtk_box_pack_start(GTK_BOX(hbox), w->file_play_button, FALSE, FALSE, 0);
	g_signal_connect(w->file_play_button, "clicked", G_CALLBACK(handle_file_play), w);

	w->file_restart_button =
		gtk_button_new_from_icon_name("media-skip-backward-symbolic", GTK_ICON_SIZE_BUTTON);
	gtk_widget_set_tooltip_text(w->file_restart_button,
		_("Start the recording again\n"
		  "from its beginning, in a\n"
		  "new run."));
	gtk_box_pack_start(GTK_BOX(hbox), w->file_restart_button, FALSE, FALSE, 0);
	g_signal_connect(w->file_restart_button, "clicked", G_CALLBACK(handle_file_restart), w);

	/* TRANSLATORS: toggle button: analyze the recording as fast as possible
	 * instead of in real time. Short */
	w->file_speed_button = gtk_toggle_button_new_with_label(_("Max speed"));
	gtk_widget_set_tooltip_text(w->file_speed_button,
		_("Analyze the recording as fast\n"
		  "as the computer can, instead\n"
		  "of in real time. The results\n"
		  "are the same; there is no\n"
		  "live listening."));
	gtk_box_pack_start(GTK_BOX(hbox), w->file_speed_button, FALSE, FALSE, 0);
	g_signal_connect(w->file_speed_button, "toggled", G_CALLBACK(handle_file_speed), w);

	/* TRANSLATORS: button of the recording player: stop using the recording
	 * and go back to the input device */
	w->file_close_button = gtk_button_new_with_label(_("Close"));
	gtk_widget_set_tooltip_text(w->file_close_button,
		_("Close the recording and go\n"
		  "back to the input device."));
	gtk_box_pack_end(GTK_BOX(hbox), w->file_close_button, FALSE, FALSE, 0);
	g_signal_connect(w->file_close_button, "clicked", G_CALLBACK(handle_file_close), w);

	gtk_widget_show_all(vbox);
}

/* The top bar is three bars (watch, audio and snapshot) in a flow box: side
 * by side when the window is wide, wrapping to more rows when it is narrow. */
static GtkWidget *make_bar(struct main_window *w)
{
	GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
	gtk_container_set_border_width(GTK_CONTAINER(bar), 4);

	gtk_container_add(GTK_CONTAINER(w->bar_flow), bar);
	return bar;
}

/* Compact +/- buttons for the spin buttons of the top bar (class "compact"):
 * the default ones are much taller and wider than the number they change */
static void apply_compact_css(void)
{
	static const gchar css[] =
		"spinbutton.compact button { min-width: 14px; min-height: 0px; padding: 0px 2px; }";
	GtkCssProvider *provider = gtk_css_provider_new();
	gtk_css_provider_load_from_data(provider, css, -1, NULL);
	gtk_style_context_add_provider_for_screen(gdk_screen_get_default(),
		GTK_STYLE_PROVIDER(provider), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	g_object_unref(provider);
}

/* A top-level entry of the menu bar (label with a mnemonic) and its menu */
static GtkWidget *menu_bar_add(GtkWidget *menu_bar, const char *label)
{
	GtkWidget *item = gtk_menu_item_new_with_mnemonic(label);
	GtkWidget *menu = gtk_menu_new();
	gtk_menu_item_set_submenu(GTK_MENU_ITEM(item), menu);
	gtk_menu_shell_append(GTK_MENU_SHELL(menu_bar), item);
	return menu;
}

#define PROJECT_URL "https://github.com/jefebus/tg-expert"

/* The program icon at the given size, or NULL. From the icon theme when it is
 * installed there (make install, the Windows installer); otherwise from the
 * hicolor folders of the data directories, or from the source tree in debug
 * builds started there. Free with g_object_unref(). */
/* The folder of the executable (on Windows the installation folder, or the
 * folder above bin/), or NULL. Free with g_free(). */
static gchar *program_folder(void)
{
#ifdef _WIN32
	return g_win32_get_package_installation_directory_of_module(NULL);
#else
	gchar *exe = g_file_read_link("/proc/self/exe", NULL);
	gchar *dir = exe ? g_path_get_dirname(exe) : NULL;
	g_free(exe);
	return dir;
#endif
}

GdkPixbuf *program_icon(int size)
{
	GdkPixbuf *p =
		gtk_icon_theme_load_icon(gtk_icon_theme_get_default(), ICON_NAME, size, 0, NULL);
	if(p) return p;
	gchar *rel = g_strdup_printf("%dx%d/apps/" ICON_NAME ".png", size, size);
	// Installed: share/icons/hicolor under the system data folders
	const gchar *const *dirs = g_get_system_data_dirs();
	for(int i = 0; !p && dirs[i]; i++) {
		gchar *path = g_build_filename(dirs[i], "icons", "hicolor", rel, NULL);
		p = gdk_pixbuf_new_from_file(path, NULL);
		g_free(path);
	}
	// Next to the executable: share/icons/hicolor (as the Windows installer
	// lays it out), or icons/ (the source tree, for a program built there)
	gchar *base = program_folder();
	if(!p && base) {
		gchar *path = g_build_filename(base, "share", "icons", "hicolor", rel, NULL);
		p = gdk_pixbuf_new_from_file(path, NULL);
		g_free(path);
	}
	if(!p && base) {
		gchar *path = g_build_filename(base, "icons", rel, NULL);
		p = gdk_pixbuf_new_from_file(path, NULL);
		g_free(path);
	}
	g_free(base);
	// The current folder, when started from the source tree
	if(!p) {
		gchar *path = g_build_filename("icons", rel, NULL);
		p = gdk_pixbuf_new_from_file(path, NULL);
		g_free(path);
	}
	g_free(rel);
	return p;
}

static void handle_about(GtkMenuItem *m, struct main_window *w)
{
	UNUSED(m);
	/* All the texts are the program's own, so that they follow its translation.
	 * The licence, authors and credits pages of GtkAboutDialog are not used:
	 * their texts come from GTK's catalogue, which may be incomplete or missing
	 * (the dialog then mixes languages). */
	gchar *comments = g_strdup_printf("%s\n\n%s",
		_("Timegrapher for mechanical watches, using a microphone and the computer's sound card."),
		_("Free software under the GNU General Public License, version 2. It comes with absolutely no warranty."));
	gchar *title = g_strdup(_("About tg-expert"));
	// Without the icon GTK would show its "missing image" picture
	GdkPixbuf *logo = program_icon(128);
	gtk_show_about_dialog(GTK_WINDOW(w->window), "title", title, "program-name", PROGRAM_NAME,
		"version", VERSION, "logo", logo, "comments", comments, "copyright",
		"\xC2\xA9 2015 Marcello Mamino (tg)\n\xC2\xA9 2026 jefebus (tg-expert)", "website",
		PROJECT_URL, "website-label", _("Source code and releases on GitHub"), NULL);
	if(logo) g_object_unref(logo);
	g_free(title);
	g_free(comments);
}

/* Set up the main window and populate with widgets */
static void init_main_window(struct main_window *w)
{
	apply_compact_css();
	w->window = gtk_application_window_new(w->app);

	gtk_widget_set_size_request(w->window, 950, 700);

	g_signal_connect(w->window, "delete_event", G_CALLBACK(delete_event), w);
	g_signal_connect(w->window, "key-press-event", G_CALLBACK(handle_key_press), w);

	gtk_window_set_title(GTK_WINDOW(w->window), PROGRAM_NAME " " VERSION);
	gtk_window_set_icon_name(GTK_WINDOW(w->window), ICON_NAME);

	// The menu bar runs along the top edge; the rest keeps a 10 px border
	GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_container_add(GTK_CONTAINER(w->window), outer);
	GtkWidget *menu_bar = gtk_menu_bar_new();
	gtk_box_pack_start(GTK_BOX(outer), menu_bar, FALSE, FALSE, 0);
	// Keyboard shortcuts of the menu entries, shown next to them. They only work
	// while the entry is available, so the calibration locks apply to them too.
	GtkAccelGroup *accel = gtk_accel_group_new();
	gtk_window_add_accel_group(GTK_WINDOW(w->window), accel);
	g_object_unref(accel);

	GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
	gtk_container_set_border_width(GTK_CONTAINER(vbox), 10);
	gtk_box_pack_start(GTK_BOX(outer), vbox, TRUE, TRUE, 0);

	// Top strip: the bars (watch, audio, snapshot)
	GtkWidget *top_strip = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
	gtk_box_pack_start(GTK_BOX(vbox), top_strip, FALSE, FALSE, 0);

	w->bar_flow = gtk_flow_box_new();
	gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(w->bar_flow), GTK_SELECTION_NONE);
	gtk_flow_box_set_homogeneous(GTK_FLOW_BOX(w->bar_flow), FALSE);
	gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(w->bar_flow), 16);
	gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(w->bar_flow), 6);
	gtk_box_pack_start(GTK_BOX(top_strip), w->bar_flow, TRUE, TRUE, 0);

	// Watch bar
	GtkWidget *hbox = make_bar(w);

	// Saved watch selector (populated once bph and lift angle widgets exist)
	GtkWidget *label = NULL;
	w->watch_combo_box = gtk_combo_box_text_new();
	gtk_widget_set_tooltip_text(w->watch_combo_box, _("Saved watches (bph and lift angle)"));
	gtk_box_pack_start(GTK_BOX(hbox), w->watch_combo_box, FALSE, FALSE, 0);
	w->watch_save_button =
		gtk_button_new_from_icon_name("document-save-symbolic", GTK_ICON_SIZE_BUTTON);
	gtk_widget_set_tooltip_text(
		w->watch_save_button, _("Save the current bph and lift angle as a watch"));
	gtk_box_pack_start(GTK_BOX(hbox), w->watch_save_button, FALSE, FALSE, 0);
	w->watch_delete_button =
		gtk_button_new_from_icon_name("edit-delete-symbolic", GTK_ICON_SIZE_BUTTON);
	gtk_widget_set_tooltip_text(w->watch_delete_button, _("Delete the selected watch"));
	gtk_box_pack_start(GTK_BOX(hbox), w->watch_delete_button, FALSE, FALSE, 0);

	// BPH label
	label = gtk_label_new("BEAT");
	gtk_widget_set_tooltip_text(label, _("Beats per hour (bph)"));
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);

	// BPH combo box
	w->bph_combo_box = bph_combo_new();
	gtk_box_pack_start(GTK_BOX(hbox), w->bph_combo_box, FALSE, FALSE, 0);
	bph_combo_show(w->bph_combo_box, w->bph);
	g_signal_connect(w->bph_combo_box, "changed", G_CALLBACK(handle_bph_change), w);

	// Lift angle label
	label = gtk_label_new("L.A.");
	gtk_widget_set_tooltip_text(label, _("Lift angle (degrees)"));
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);

	// Lift angle spin button
	w->la_spin_button = gtk_spin_button_new_with_range(MIN_LA, MAX_LA, 1);
	gtk_entry_set_width_chars(GTK_ENTRY(w->la_spin_button), 3);
	gtk_style_context_add_class(gtk_widget_get_style_context(w->la_spin_button), "compact");
	gtk_box_pack_start(GTK_BOX(hbox), w->la_spin_button, FALSE, FALSE, 0);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->la_spin_button), w->la);
	g_signal_connect(w->la_spin_button, "value_changed", G_CALLBACK(handle_la_change), w);

	// Fill the saved watch selector and hook it up
	g_signal_connect(w->watch_combo_box, "changed", G_CALLBACK(handle_watch_change), w);
	g_signal_connect(w->watch_save_button, "clicked", G_CALLBACK(handle_watch_save), w);
	g_signal_connect(w->watch_delete_button, "clicked", G_CALLBACK(handle_watch_delete), w);
	watch_populate(w, NULL);
	watch_restore(w);

	// Audio bar
	hbox = make_bar(w);

	// Audio input in use (device, audio system, rate): opens the audio settings dialog
	w->audio_button = gtk_button_new();
	gtk_button_set_relief(GTK_BUTTON(w->audio_button), GTK_RELIEF_NONE);
	w->audio_button_label = gtk_label_new("");
	gtk_label_set_max_width_chars(GTK_LABEL(w->audio_button_label), 40);
	gtk_label_set_ellipsize(GTK_LABEL(w->audio_button_label), PANGO_ELLIPSIZE_END);
	gtk_container_add(GTK_CONTAINER(w->audio_button), w->audio_button_label);
	gtk_box_pack_start(GTK_BOX(hbox), w->audio_button, FALSE, FALSE, 0);
	g_signal_connect_swapped(w->audio_button, "clicked", G_CALLBACK(audio_settings_open), w);

	w->listen_button = gtk_toggle_button_new_with_label(_("Listen LIVE"));
	gtk_widget_set_tooltip_text(w->listen_button,
		_("Listen to the live input through headphones. Speakers can feed back into the microphone."));
	gtk_box_pack_start(GTK_BOX(hbox), w->listen_button, FALSE, FALSE, 0);
	g_signal_connect(w->listen_button, "toggled", G_CALLBACK(handle_listen_toggled), w);

	// Calibration label
	label = gtk_label_new("cal");
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 0);

	// Calibration spin button
	w->cal_spin_button = gtk_spin_button_new_with_range(MIN_CAL, MAX_CAL, 1);
	gtk_box_pack_start(GTK_BOX(hbox), w->cal_spin_button, FALSE, FALSE, 0);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->cal_spin_button), w->cal);
	gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(w->cal_spin_button), FALSE);
	gtk_entry_set_width_chars(GTK_ENTRY(w->cal_spin_button), 5);
	gtk_style_context_add_class(gtk_widget_get_style_context(w->cal_spin_button), "compact");
	g_signal_connect(w->cal_spin_button, "value_changed", G_CALLBACK(handle_cal_change), w);
	g_signal_connect(w->cal_spin_button, "output", G_CALLBACK(output_cal), NULL);
	g_signal_connect(w->cal_spin_button, "input", G_CALLBACK(input_cal), NULL);

	// Snapshot bar
	hbox = make_bar(w);

	// Watch position: on the real-time tab it is used for the next snapshot,
	// on a snapshot tab it edits that snapshot (shown in the tab title, saved with it)
	w->snapshot_position_combo = gtk_combo_box_text_new();
	int pos;
	for(pos = POS_NONE; pos < POS_COUNT; pos++)
		gtk_combo_box_text_append_text(
			GTK_COMBO_BOX_TEXT(w->snapshot_position_combo), _(position_labels[pos]));
	gtk_combo_box_set_active(GTK_COMBO_BOX(w->snapshot_position_combo), w->live_position);
	gtk_widget_set_tooltip_text(w->snapshot_position_combo,
		_("Position of the watch.\n"
		  "\n"
		  "Real time: applied to\n"
		  "the next snapshot.\n"
		  "Snapshot: changes the\n"
		  "position of this one.\n"
		  "\n"
		  "Shown in the tab title\n"
		  "and saved with the\n"
		  "snapshot."));
	gtk_box_pack_start(GTK_BOX(hbox), w->snapshot_position_combo, FALSE, FALSE, 0);
	g_signal_connect(
		w->snapshot_position_combo, "changed", G_CALLBACK(handle_position_change), w);

	// Record / Pause: the session is recorded in runs (no keyboard shortcut)
	w->record_button = gtk_button_new_with_label("");
	gtk_box_pack_start(GTK_BOX(hbox), w->record_button, FALSE, FALSE, 0);
	g_signal_connect(w->record_button, "clicked", G_CALLBACK(handle_record), w);

	// Snapshot button
	w->snapshot_button = gtk_button_new_with_label(_("Take Snapshot"));
	gtk_widget_set_tooltip_text(w->snapshot_button,
		_("Keep the current\n"
		  "measurement in a\n"
		  "new tab.\n"
		  "\n"
		  "Shortcut: Ctrl+Space"));
	gtk_box_pack_start(GTK_BOX(hbox), w->snapshot_button, FALSE, FALSE, 0);
	gtk_widget_set_sensitive(w->snapshot_button, FALSE);
	g_signal_connect(w->snapshot_button, "clicked", G_CALLBACK(handle_snapshot), w);

	// Snapshot name field
	GtkWidget *name_label = gtk_label_new(_("Current snapshot:"));
	w->snapshot_name_entry = gtk_entry_new();
	w->snapshot_name = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
	gtk_box_pack_start(GTK_BOX(w->snapshot_name), name_label, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(w->snapshot_name), w->snapshot_name_entry, FALSE, FALSE, 0);
	// Delete the run or snapshot shown (TG-35), next to its name
	w->delete_button =
		gtk_button_new_from_icon_name("edit-delete-symbolic", GTK_ICON_SIZE_BUTTON);
	gtk_widget_set_tooltip_text(w->delete_button,
		_("Delete this run or snapshot from the session.\n"
		  "A run is deleted with its snapshots."));
	gtk_box_pack_start(GTK_BOX(w->snapshot_name), w->delete_button, FALSE, FALSE, 0);
	g_signal_connect(w->delete_button, "clicked", G_CALLBACK(handle_delete), w);
	gtk_box_pack_start(GTK_BOX(hbox), w->snapshot_name, FALSE, FALSE, 0);
	g_signal_connect(w->snapshot_name_entry, "changed", G_CALLBACK(handle_name_change), w);
	g_object_set_data(G_OBJECT(w->snapshot_name_entry), "name-label",
		name_label); // "Current run:" on runs

	make_file_player(w);
	// Menu bar: File, Settings, Tools, Help
	GtkWidget *file_menu = menu_bar_add(menu_bar, _("_File"));
	GtkWidget *settings_menu = menu_bar_add(menu_bar, _("_Settings"));
	GtkWidget *tools_menu = menu_bar_add(menu_bar, _("_Tools"));
	GtkWidget *help_menu = menu_bar_add(menu_bar, _("_Help"));

	// File: the session (one document with the project, the runs and the
	// snapshots), the data export and Quit
	w->new_session_item = gtk_menu_item_new_with_label(_("New session"));
	gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), w->new_session_item);
	g_signal_connect(w->new_session_item, "activate", G_CALLBACK(handle_new_session), w);
	gtk_widget_add_accelerator(w->new_session_item, "activate", accel, GDK_KEY_n,
		GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);

	w->open_item = gtk_menu_item_new_with_label(_("Open session…"));
	gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), w->open_item);
	g_signal_connect(w->open_item, "activate", G_CALLBACK(handle_open_session), w);
	gtk_widget_add_accelerator(
		w->open_item, "activate", accel, GDK_KEY_o, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);

	// The last sessions opened or saved (TG-36), the newest first
	w->recent_item = gtk_menu_item_new_with_label(_("Open recent"));
	w->recent_menu = gtk_menu_new();
	gtk_menu_item_set_submenu(GTK_MENU_ITEM(w->recent_item), w->recent_menu);
	gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), w->recent_item);
	recent_menu_update(w);

	// A WAV or FLAC recording as the audio input (TG-07)
	w->open_recording_item = gtk_menu_item_new_with_label(_("Import recording…"));
	gtk_widget_set_tooltip_text(w->open_recording_item,
		_("Analyze a WAV or FLAC recording instead of the live input."));
	gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), w->open_recording_item);
	g_signal_connect_swapped(
		w->open_recording_item, "activate", G_CALLBACK(open_recording_dialog), w);
	w->save_item = gtk_menu_item_new_with_label(_("Save"));
	gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), w->save_item);
	g_signal_connect(w->save_item, "activate", G_CALLBACK(handle_save), w);
	gtk_widget_add_accelerator(
		w->save_item, "activate", accel, GDK_KEY_s, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);

	w->save_as_item = gtk_menu_item_new_with_label(_("Save as…"));
	gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), w->save_as_item);
	g_signal_connect(w->save_as_item, "activate", G_CALLBACK(handle_save_as), w);
	gtk_widget_add_accelerator(w->save_as_item, "activate", accel, GDK_KEY_s,
		GDK_CONTROL_MASK | GDK_SHIFT_MASK, GTK_ACCEL_VISIBLE);

	gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), gtk_separator_menu_item_new());

	// The run or snapshot of the selected tab (TG-35). No shortcut: Delete
	// keys belong to the text entries.
	w->delete_item = gtk_menu_item_new_with_label(_("Delete run or snapshot…"));
	gtk_widget_set_tooltip_text(w->delete_item,
		_("Delete the run or snapshot of the selected tab. A run is deleted with its snapshots."));
	gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), w->delete_item);
	g_signal_connect(w->delete_item, "activate", G_CALLBACK(handle_delete), w);
	set_menu_item_enabled(w, w->delete_item, FALSE);

	gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), gtk_separator_menu_item_new());

	// The Trend of the selected tab, as CSV (TG-02)
	w->export_item = gtk_menu_item_new_with_label(_("Export data…"));
	gtk_widget_set_tooltip_text(
		w->export_item, _("Export the Trend of the selected tab as CSV."));
	gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), w->export_item);
	g_signal_connect(w->export_item, "activate", G_CALLBACK(export_trend_csv), w);
	gtk_widget_add_accelerator(
		w->export_item, "activate", accel, GDK_KEY_e, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);
	set_menu_item_enabled(w, w->export_item, FALSE);

	// The PDF report of the session (TG-16)
	w->report_item = gtk_menu_item_new_with_label(_("Export report…"));
	gtk_widget_set_tooltip_text(w->report_item, _("Write a PDF report of the session."));
	gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), w->report_item);
	g_signal_connect_swapped(w->report_item, "activate", G_CALLBACK(report_dialog_open), w);
	gtk_widget_add_accelerator(
		w->report_item, "activate", accel, GDK_KEY_p, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);

	gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), gtk_separator_menu_item_new());

	GtkWidget *quit_item = gtk_menu_item_new_with_label(_("Quit"));
	gtk_menu_shell_append(GTK_MENU_SHELL(file_menu), quit_item);
	g_signal_connect(quit_item, "activate", G_CALLBACK(handle_quit), w);
	gtk_widget_add_accelerator(
		quit_item, "activate", accel, GDK_KEY_q, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);

	// Settings: audio system, input device and rate; algorithm parameters
	GtkWidget *audio_settings_item = gtk_menu_item_new_with_label(_("Audio settings…"));
	gtk_menu_shell_append(GTK_MENU_SHELL(settings_menu), audio_settings_item);
	g_signal_connect_swapped(
		audio_settings_item, "activate", G_CALLBACK(audio_settings_open), w);

	w->algorithm_item = gtk_menu_item_new_with_label(_("Algorithm configuration…"));
	gtk_menu_shell_append(GTK_MENU_SHELL(settings_menu), w->algorithm_item);
	g_signal_connect_swapped(
		w->algorithm_item, "activate", G_CALLBACK(algorithm_settings_open), w);

	// Tools: Start / Stop calibration (label switches with the state)
	w->cal_button = gtk_menu_item_new_with_label(_("Start calibration"));
	gtk_widget_set_tooltip_text(w->cal_button,
		_("Measures the error of\n"
		  "your sound card clock,\n"
		  "using a quartz watch\n"
		  "ticking once per second\n"
		  "as reference.\n"
		  "\n"
		  "Takes about 15 minutes\n"
		  "with default settings.\n"
		  "The result is stored\n"
		  "in the cal field."));
	gtk_menu_shell_append(GTK_MENU_SHELL(tools_menu), w->cal_button);
	g_signal_connect(w->cal_button, "activate", G_CALLBACK(handle_calibrate), w);

	// Tools: show or hide the project and notes panel (connected once it exists)
	GtkWidget *notes_item = gtk_check_menu_item_new_with_label(_("Project and notes panel"));
	gtk_menu_shell_append(GTK_MENU_SHELL(tools_menu), notes_item);

	// Tools: the positions of the selected Trend against the COSC criteria (TG-43)
	GtkWidget *positional_item = gtk_menu_item_new_with_label(_("Positional evaluation…"));
	gtk_widget_set_tooltip_text(positional_item,
		_("Check the rates of the positions in the Trend of the selected tab against the "
		  "COSC chronometer criteria, for orientation."));
	gtk_menu_shell_append(GTK_MENU_SHELL(tools_menu), positional_item);
	g_signal_connect_swapped(
		positional_item, "activate", G_CALLBACK(positional_window_open), w);

	// Tools: a preset sequence of positions measured in one run (TG-11)
	w->guided_item = gtk_menu_item_new_with_label(_("Guided measurement…"));
	gtk_widget_set_tooltip_text(w->guided_item,
		_("Measure the watch in a sequence of positions, one after the other, "
		  "with the settling and the time chosen, in one run."));
	gtk_menu_shell_append(GTK_MENU_SHELL(tools_menu), w->guided_item);
	g_signal_connect_swapped(w->guided_item, "activate", G_CALLBACK(guided_window_open), w);

	// A run or snapshot measured with the wrong watch: its watch and lift angle
	// corrected, its amplitudes rescaled
	w->lift_angle_item = gtk_menu_item_new_with_label(_("Correct watch or lift angle…"));
	gtk_widget_set_tooltip_text(w->lift_angle_item,
		_("Give the run or snapshot of the selected tab the watch or the lift angle it should "
		  "have been measured with: its amplitudes are recalculated."));
	gtk_menu_shell_append(GTK_MENU_SHELL(tools_menu), w->lift_angle_item);
	g_signal_connect(w->lift_angle_item, "activate", G_CALLBACK(handle_lift_angle), w);
	set_menu_item_enabled(w, w->lift_angle_item, FALSE);

	// Help: user manual and About
	GtkWidget *manual_item = gtk_menu_item_new_with_label(_("User manual"));
	gtk_widget_set_tooltip_text(manual_item, _("Open the user manual (PDF)."));
	gtk_menu_shell_append(GTK_MENU_SHELL(help_menu), manual_item);
	g_signal_connect(manual_item, "activate", G_CALLBACK(handle_manual), w);
	gtk_widget_add_accelerator(
		manual_item, "activate", accel, GDK_KEY_F1, 0, GTK_ACCEL_VISIBLE);

	gtk_menu_shell_append(GTK_MENU_SHELL(help_menu), gtk_separator_menu_item_new());

	GtkWidget *about_item = gtk_menu_item_new_with_label(_("About tg-expert"));
	gtk_menu_shell_append(GTK_MENU_SHELL(help_menu), about_item);
	g_signal_connect(about_item, "activate", G_CALLBACK(handle_about), w);

	gtk_widget_show_all(menu_bar);

	// Notice about the watch of an opened session, hidden until then
	w->session_bar = gtk_info_bar_new();
	gtk_info_bar_set_show_close_button(GTK_INFO_BAR(w->session_bar), TRUE);
	w->session_bar_label = gtk_label_new("");
	gtk_label_set_line_wrap(GTK_LABEL(w->session_bar_label), TRUE);
	gtk_label_set_xalign(GTK_LABEL(w->session_bar_label), 0);
	gtk_container_add(
		GTK_CONTAINER(gtk_info_bar_get_content_area(GTK_INFO_BAR(w->session_bar))),
		w->session_bar_label);
	gtk_widget_show(w->session_bar_label);
	w->session_bar_use = gtk_info_bar_add_button(
		GTK_INFO_BAR(w->session_bar), _("Use this watch"), GTK_RESPONSE_ACCEPT);
	gtk_widget_set_tooltip_text(w->session_bar_use,
		_("Selects the watch and applies its bph and lift angle to new measurements."));
	g_signal_connect(w->session_bar, "response", G_CALLBACK(handle_session_bar_response), w);
	gtk_widget_set_no_show_all(w->session_bar, TRUE);
	gtk_box_pack_start(GTK_BOX(vbox), w->session_bar, FALSE, FALSE, 0);

	// The tabs, and the project and notes panel floating over their right
	// part: it covers them only partly and does not change their layout
	GtkWidget *overlay = gtk_overlay_new();
	gtk_box_pack_start(GTK_BOX(vbox), overlay, TRUE, TRUE, 0);
	w->notebook = gtk_notebook_new();
	gtk_container_add(GTK_CONTAINER(overlay), w->notebook);
	w->notes = notes_panel_new(w);
	gtk_overlay_add_overlay(GTK_OVERLAY(overlay), notes_panel_widget(w->notes));
	notes_panel_attach_toggle(w->notes, notes_item);
	gtk_notebook_set_scrollable(GTK_NOTEBOOK(w->notebook), TRUE);
	gtk_notebook_set_show_tabs(GTK_NOTEBOOK(w->notebook), FALSE);
	gtk_notebook_set_show_border(GTK_NOTEBOOK(w->notebook), FALSE);
	g_signal_connect(w->notebook, "page-removed", G_CALLBACK(handle_tab_closed), w);
	g_signal_connect_after(w->notebook, "switch-page", G_CALLBACK(handle_tab_changed), w);

	// The main tab
	GtkWidget *tab_label = make_tab_label(NULL, NULL);
	// Its title shows whether a run is being recorded
	GList *children = gtk_container_get_children(GTK_CONTAINER(tab_label));
	w->live_tab_label = children ? children->data : NULL;
	g_list_free(children);
	gtk_notebook_append_page(GTK_NOTEBOOK(w->notebook), w->active_panel->panel, tab_label);

	gtk_window_maximize(GTK_WINDOW(w->window));
	gtk_widget_show_all(w->window);
	gtk_widget_hide(w->snapshot_name);
	file_player_update(w);
	notes_panel_set_visible(w->notes, notes_panel_remembered_visible(w));
	gtk_window_set_focus(GTK_WINDOW(w->window), NULL);

	// A new, empty session for the watch selected at startup, recording run 1
	session_set_watch_label(w, selected_watch(w));
	record_update(w);
	session_mark_saved(w);
}

guint save_on_change_timer(struct main_window *w)
{
	save_on_change(w);
	return TRUE;
}

guint refresh(struct main_window *w)
{
	if(!w->computer) return FALSE;
	lock_computer(w->computer);
	uint64_t cycle = w->computer->cycles_done;
	GSList *readings = NULL; // Trend readings, newest first
	struct snapshot *reading;
	while((reading = computer_take_reading(w->computer)))
		readings = g_slist_prepend(readings, reading);
	struct snapshot *s = w->computer->curr;
	if(s) {
		double trace_centering = w->active_snapshot->trace_centering;
		double trace_zoom = w->active_snapshot->trace_zoom;
		snapshot_destroy(w->active_snapshot);
		w->active_snapshot = s;
		w->computer->curr = NULL;
		s->trace_centering = trace_centering;
		s->trace_zoom = trace_zoom > 0 ? trace_zoom : 1.0;
		if(w->computer->clear_trace && !s->calibrate) {
			memset(s->events, 0, s->events_count * sizeof(uint64_t));
			memset(s->events_tictoc, 0, s->events_count * sizeof(unsigned char));
			memset(s->amps, 0, s->amps_count * sizeof(*s->amps));
			memset(s->amps_time, 0, s->amps_count * sizeof(*s->amps_time));
		}
		if(s->calibrate && s->cal_state == 1 && s->cal_result != w->cal) {
			w->cal = s->cal_result;
			gtk_spin_button_set_value(
				GTK_SPIN_BUTTON(w->cal_spin_button), s->cal_result);
		}
	}
	unlock_computer(w->computer);
	refresh_results(w);
	// Only a run in progress records; while paused the display still updates
	readings = g_slist_reverse(readings);
	for(GSList *l = readings; l; l = l->next) {
		struct snapshot *r = l->data;
		// On hold (guided measurement, between positions), the run gets no readings
		if(w->recording && !w->guided_hold) {
			r->bph = w->bph;
			r->la = w->la;
			r->cal = w->cal;
			compute_results(r);
			trend_update(w->active_panel->trend, r, w->live_position);
			// The reading that completes a position puts the run on hold at once
			guided_window_update(w);
		}
		snapshot_destroy(r);
	}
	g_slist_free(readings);
	guided_window_update(w);
	positional_window_update(w, 0);
	if(w->recording) {
		// Keep, every 2 s, the last live state with a waveform: the end of
		// the run, if the signal is lost before Pause or Save
		struct snapshot *a = w->active_snapshot;
		gint64 now = audio_clock_us();
		if(a->pb && !a->calibrate && !a->is_old &&
			now - w->last_live_us >= TREND_INTERVAL_S * G_USEC_PER_SEC) {
			if(w->last_live) snapshot_destroy(w->last_live);
			w->last_live = snapshot_clone(a);
			w->last_live_us = now;
		}
	}
	update_export_item(w);
	op_set_snapshot(w->active_panel, w->active_snapshot);

	int p = gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook));
	GtkWidget *panel = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), p);
	int photogenic = 0;
	if(!g_object_get_data(G_OBJECT(panel), "op-pointer")) {
		photogenic = !w->active_snapshot->calibrate && w->active_snapshot->pb;
		gtk_widget_queue_draw(w->notebook);
	}
	// A snapshot belongs to a run: none while paused
	gtk_widget_set_sensitive(w->snapshot_button, photogenic && w->recording);
	// New live readings are changes of a session in use (shown with * in the title)
	if(session_is_modified(w) != w->title_dirty_shown) session_update_title(w);

	if(w->calibration_stop_pending && !w->active_snapshot->calibrate) {
		w->calibration_stop_pending = 0;
		if(w->active_snapshot->cal_state == 1) {
			apply_calibration_value(w, w->active_snapshot->cal_result, FALSE);
			save_on_change(w);
		} else if(w->active_snapshot->cal_state == 0 &&
			w->active_snapshot->cal_estimate_available &&
			confirm_provisional_calibration(w, w->active_snapshot)) {
			apply_calibration_value(w, w->active_snapshot->cal_estimate_result, TRUE);
		}
		update_sensitivity(w);
	}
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
	gdk_threads_add_idle((GSourceFunc)refresh, w);
}

static void start_interface(GApplication *app, void *p)
{
	UNUSED(p);
	double real_sr;

	initialize_palette();

	struct main_window *w = tg_malloc(sizeof(struct main_window));
	w->app = GTK_APPLICATION(app);

	w->zombie = 0;
	w->controls_active = 1;
	w->positional_window = NULL;
	w->positional_box = NULL;
	w->positional_trend = NULL;
	w->positional_count = 0;
	w->guided_item = NULL;
	w->guided_ui = NULL;
	w->guided_hold = 0;
	w->guided_preset = GUIDED_PRESET_5;
	w->guided_minutes = GUIDED_DEFAULT_MINUTES;
	w->cal = MIN_CAL - 1;
	w->bph = 0;
	w->la = DEFAULT_LA;
	w->calibrate = 0;
	w->calibration_stop_pending = 0;
	w->is_light = 0;
	w->paperstrip_tick_seconds = 10.0;
	w->paperstrip_window_seconds = 60.0;
	w->settling_seconds = 0;
	w->csv_format = CSV_FORMAT_PORTABLE;
	w->nominal_sr = PA_SAMPLE_RATE;
	w->audio_device = AUDIO_DEVICE_DEFAULT;
	w->restart_audio = 0;
	w->restart_algorithm = 0;
	w->pending_audio_device = AUDIO_DEVICE_DEFAULT;
	w->pending_audio_rate = PA_SAMPLE_RATE;
	w->audio_api = AUDIO_API_DEFAULT;
	w->pending_audio_api = AUDIO_API_DEFAULT;
	w->audio_device_name = NULL;
	w->audio_output_device_name = NULL;
	w->listen_volume = 0.15;
	w->listen_active = 0;
	w->listen_updating = 0;
	w->listen_warning_shown = 0;
	w->audio_message = NULL;
	w->audio_ok = 0;
	w->pending_audio_file = NULL;
	w->pending_audio_file_channel = AUDIO_FILE_MIX;
	w->pending_audio_file_cal = 0;
	w->device_cal = 0;
	w->open_recording_item = NULL;
	w->file_player = NULL;
	w->file_name_label = NULL;
	w->file_play_button = NULL;
	w->file_restart_button = NULL;
	w->file_progress = NULL;
	w->file_speed_button = NULL;
	w->file_close_button = NULL;
	w->file_updating = 0;
	w->file_end_pending = 0;
	w->file_end_handled = 0;
	w->audio_button = NULL;
	w->audio_button_label = NULL;
	w->listen_button = NULL;
	w->audio_settings = NULL;
	w->algorithm_dialog = NULL;
	w->watch_updating = 0;
	w->position_updating = 0;
	w->live_position = POS_NONE;
	w->window = NULL;
	w->notebook = NULL;
	w->snapshot_position_combo = NULL;
	w->new_session_item = NULL;
	w->save_as_item = NULL;
	w->export_item = NULL;
	w->report_item = NULL;
	w->session_bar = NULL;
	w->session_bar_label = NULL;
	w->session_bar_use = NULL;
	project_metadata_init(&w->project);
	w->session_path = NULL;
	w->session_dirty = 0;
	w->session_updating = 0;
	w->saved_trend_count = 0;
	w->saved_trend_start_us = 0;
	w->title_dirty_shown = -1;
	w->notes = NULL;
	// The program starts recording run 1
	w->record_button = NULL;
	w->live_tab_label = NULL;
	w->recording = 1;
	w->run_number = 1;
	w->run_start = g_get_real_time() / G_USEC_PER_SEC;
	w->last_live = NULL;
	w->last_live_us = 0;
	w->run_notes = NULL;
	w->run_name = NULL;
	w->run_last_snap = 0;
	w->run_number_used = 0;
	w->delete_item = NULL;
	w->lift_angle_item = NULL;
	w->delete_button = NULL;
	w->recent_item = NULL;
	w->recent_menu = NULL;

	load_config(w);
	set_audio_output_device_name(w->audio_output_device_name);
	algorithm_settings_load(w);
	if(!isfinite(w->listen_volume) || w->listen_volume < 0 || w->listen_volume > 0.5)
		w->listen_volume = 0.15;
	set_audio_monitor_volume(w->listen_volume);
	if(w->settling_seconds < 0 || w->settling_seconds > TREND_MAX_SETTLING_S)
		w->settling_seconds = 0;
	if(w->guided_preset < 0 || w->guided_preset >= GUIDED_PRESETS)
		w->guided_preset = GUIDED_PRESET_5;
	if(w->guided_minutes < GUIDED_MIN_MINUTES || w->guided_minutes > GUIDED_MAX_MINUTES)
		w->guided_minutes = GUIDED_DEFAULT_MINUTES;
	if(w->csv_format != CSV_FORMAT_PORTABLE && w->csv_format != CSV_FORMAT_LOCALIZED)
		w->csv_format = CSV_FORMAT_PORTABLE;
	if(!isfinite(w->paperstrip_tick_seconds) || w->paperstrip_tick_seconds < 0.01 ||
		w->paperstrip_tick_seconds > 3600.0)
		w->paperstrip_tick_seconds = 10.0;
	if(!isfinite(w->paperstrip_window_seconds) || w->paperstrip_window_seconds < 10.0 ||
		w->paperstrip_window_seconds > 86400.0)
		w->paperstrip_window_seconds = 60.0;
	/* Only use rates the analysis buffers can hold (a saved 96 kHz would overflow them) */
	if(!sample_rate_valid(w->nominal_sr)) w->nominal_sr = PA_SAMPLE_RATE;
	w->pending_audio_api = w->audio_api;
	set_audio_api(w->audio_api);

	/* Reopen the saved input by name, since device numbers change between
	 * sessions: first at the saved rate, then at the default rate. If that
	 * fails, do the same with the default input. */
	int saved_rate = w->nominal_sr;
	int have_name = w->audio_device_name && *w->audio_device_name;
	int audio_failed = 1;
	set_audio_errors_quiet(1);
	for(int attempt = 0; attempt < 4 && audio_failed; attempt++) {
		int use_name = attempt < 2;
		int rate = attempt % 2 ? (int)PA_SAMPLE_RATE : saved_rate;
		if(use_name && !have_name) continue;
		if(attempt % 2 && saved_rate == PA_SAMPLE_RATE) continue;
		set_audio_input_device_name(use_name ? w->audio_device_name : NULL);
		audio_failed = open_audio(AUDIO_DEVICE_DEFAULT, rate, &real_sr);
	}
	set_audio_input_device_name(NULL);
	if(!w->audio_output_device_name && get_audio_output_device() >= 0) {
		set_audio_output_device(get_audio_output_device());
		w->audio_output_device_name = g_strdup(get_audio_output_device_name());
	}
	set_audio_errors_quiet(0);

	w->audio_ok = !audio_failed;
	if(audio_failed) {
		/* PortAudio stays initialized so that devices can still be listed */
		w->audio_device = AUDIO_DEVICE_DEFAULT;
		w->nominal_sr = PA_SAMPLE_RATE;
		real_sr = w->nominal_sr;
	} else {
		w->audio_device = get_audio_input_device();
		w->nominal_sr = get_audio_sample_rate();
		/* The saved name is kept, so the input is used again once it is back */
		const char *name = get_audio_input_device_name();
		if(have_name && (!name || strcmp(name, w->audio_device_name)))
			w->audio_message =
				_("The saved input was not found; using the default input.");
		else if(w->nominal_sr != saved_rate)
			w->audio_message =
				_("The saved rate is not available; using the default rate.");
	}
	w->pending_audio_device = w->audio_device;
	w->pending_audio_rate = w->nominal_sr;

	if(w->la < MIN_LA || w->la > MAX_LA) w->la = DEFAULT_LA;
	if(w->bph < MIN_BPH || w->bph > MAX_BPH) w->bph = 0;
	if(w->cal < MIN_CAL || w->cal > MAX_CAL)
		w->cal = (real_sr - w->nominal_sr) * (3600 * 24) / w->nominal_sr;

	w->computer_timeout = 0;

	w->computer = start_computer(w->nominal_sr, w->bph, w->la, w->cal, w->is_light);
	if(!w->computer) {
		error(_("Error starting computation thread"));
		g_application_quit(app);
		return;
	}
	w->computer->callback = computer_callback;
	w->computer->callback_data = w;
	audio_file_set_cycle_trigger(file_cycle_trigger, w);

	w->active_snapshot = w->computer->curr;
	w->computer->curr = NULL;
	compute_results(w->active_snapshot);

	w->active_panel = init_output_panel(w->computer, w->active_snapshot, 0);
	op_set_paperstrip_settings(
		w->active_panel, w->paperstrip_tick_seconds, w->paperstrip_window_seconds);
	op_set_paperstrip_settings_callback(w->active_panel, handle_paperstrip_settings_changed, w);
	op_set_settling_setting(
		w->active_panel, w->settling_seconds, handle_settling_setting_changed, w);
	trend_start_settling(w->active_panel->trend, w->settling_seconds);

	init_main_window(w);
	audio_settings_update(w);
#ifdef DEBUG
	if(!testing)
#endif
		if(audio_failed) startup_audio_warning(w);

	w->kick_timeout =
		g_timeout_add_full(G_PRIORITY_LOW, 100, (GSourceFunc)kick_computer, w, NULL);
	w->save_timeout = g_timeout_add_full(
		G_PRIORITY_LOW, 10000, (GSourceFunc)save_on_change_timer, w, NULL);
#ifdef DEBUG
	if(testing) g_timeout_add_full(G_PRIORITY_LOW, 3000, (GSourceFunc)quit, w, NULL);
#endif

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
			if(session_open(w, path))
				gtk_notebook_set_current_page(GTK_NOTEBOOK(w->notebook), -1);
		}
		g_free(path);
		if(cnt > 1)
			session_message(w, GTK_MESSAGE_INFO,
				_("Only the first file was opened: a session is one file."), NULL);
	}
}

/* Folder with translations for the user's languages, or NULL. Debug builds
 * prefer po/locale, followed by LOCALEDIR and the system data folders. */
static gchar *find_locale_dir(void)
{
	const gchar *const *langs = g_get_language_names();
	const gchar *const *data_dirs = g_get_system_data_dirs();
	int n = 0;
	while(data_dirs[n])
		n++;
	gchar **dirs = g_new0(gchar *, n + 3);
	int k = 0;
#ifdef DEBUG
	dirs[k++] = g_strdup("po/locale"); // built by make in the source tree
#endif
	dirs[k++] = g_strdup(LOCALEDIR);
	for(int i = 0; i < n; i++)
		dirs[k++] = g_build_filename(data_dirs[i], "locale", NULL);
	gchar *found = NULL;
	for(int d = 0; d < k && !found; d++) {
		if(!dirs[d][0]) continue;
		for(const gchar *const *l = langs; *l && !found; l++) {
			gchar *mo = g_strconcat(PACKAGE, ".mo", NULL);
			gchar *path = g_build_filename(dirs[d], *l, "LC_MESSAGES", mo, NULL);
			if(g_file_test(path, G_FILE_TEST_IS_REGULAR)) found = g_strdup(dirs[d]);
			g_free(path);
			g_free(mo);
		}
	}
	g_strfreev(dirs);
	return found;
}

/* Interface text in the system language. Only the message category follows
 * the system: numbers keep the C locale, so the decimal separator is always
 * '.', on screen and in the .tgj files, which are parsed with scanf. That is
 * also why GTK is told not to set the locale itself. */
static void setup_translations(void)
{
	gtk_disable_setlocale();
	setlocale(LC_MESSAGES, "");
	gchar *dir = find_locale_dir();
	if(dir) {
		bindtextdomain(PACKAGE, dir);
		bind_textdomain_codeset(PACKAGE, "UTF-8");
		textdomain(PACKAGE);
		debug("Translations from %s\n", dir);
		g_free(dir);
	}
}

int main(int argc, char **argv)
{
	setup_translations();

#ifdef DEBUG
	if(argc > 1 && !strcmp("test", argv[1])) {
		testing = 1;
		argv++;
		argc--;
	}
#endif
	/* --max-speed: recordings given on the command line are analysed as
	 * fast as possible instead of in real time (TG-07) */
	for(int i = 1; i < argc; i++) {
		if(!strcmp(argv[i], "--max-speed")) {
			audio_file_set_max_speed(1);
			memmove(argv + i, argv + i + 1, (argc - i) * sizeof(*argv));
			argc--;
			break;
		}
	}

	GtkApplication *app = gtk_application_new("li.ciovil.tg", G_APPLICATION_HANDLES_OPEN);
	g_signal_connect(app, "startup", G_CALLBACK(start_interface), NULL);
	g_signal_connect(app, "activate", G_CALLBACK(handle_activate), NULL);
	g_signal_connect(app, "open", G_CALLBACK(handle_open), NULL);
	g_signal_connect(app, "shutdown", G_CALLBACK(on_shutdown), NULL);
	int ret = g_application_run(G_APPLICATION(app), argc, argv);
	g_object_unref(app);

	debug("Interface exited with status %d\n", ret);

	return ret;
}
