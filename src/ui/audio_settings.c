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

/* Audio settings dialog: audio system, input/output devices and sample rate.
 *
 * The dialog is not modal, so the paperstrip and the output panels keep
 * updating behind it. Every change is applied at once (audio restarts),
 * and the choices below the changed one go back to a default:
 *   audio system -> its default input, default rate and output device list
 *   input device -> the current rate if the device has it, else the default
 * Only the rates the selected device accepts are offered.
 *
 * The input level is that of the peaks (input_level.c): a bar that falls back
 * quickly, and on it a mark at the highest peak, which stays a moment and then
 * falls slowly; the figure beside is that mark; under it the highest since the
 * dialog opened, and a light for clipping. Under
 * it, the level of the input in the operating system (input_volume.c), when the
 * device can be found there, and Adjust, which moves it until the peaks of the
 * ticks are around LEVEL_TARGET_DB. */

#include "tg.h"
#include "input_volume.h"

#define LEVEL_UPDATE_MS 100
#define VOLUME_POLL_S 1.0      // the level in the system is read again, if changed elsewhere
#define AUDIO_DEVICE_FILE -100 // "Audio file…" in the input device list (TG-07)

struct audio_settings {
	struct main_window *w;
	GtkWidget *dialog;
	GtkWidget *api_combo;
	GtkWidget *device_combo;
	GtkWidget *rate_combo;
	GtkWidget *output_combo;
	GtkWidget *volume_scale;
	GtkWidget *listen_help;
	GtkWidget *level_bar;
	GtkWidget *level_label;
	GtkWidget *clip_label;	 // "CLIP", lit while the input clips
	GtkWidget *level_detail; // the highest peak and the clipped samples
	GtkWidget *volume_box;	 // the level in the system and Adjust
	GtkWidget *system_scale;
	GtkWidget *adjust_button;
	GtkWidget *volume_note; // why there is no level, or how Adjust went
	GtkWidget *status_label;
	guint level_timeout;
	int updating; // set while the combos are filled programmatically
	struct level_meter meter;
	int meter_live;		       // the meter shows the input: else it is empty
	double last_update, last_poll; // seconds, monotonic
	char *volume_device;	       // the device whose level is open, "" for none
	int adjusting;
	struct level_adjust adjust;
	double adjust_volume, adjust_from; // the level Adjust set last, and the one before
	float window_peak;		   // the highest peak of the window of Adjust
	unsigned window_clips;
	double window_start;
};

static void open_system_volume(struct audio_settings *as);

static int monitor_change_allowed(struct main_window *w)
{
	return !w->calibrate && !w->calibration_stop_pending && !w->restart_audio &&
		!w->restart_algorithm;
}

static int audio_change_allowed(struct main_window *w)
{
	return w->controls_active && !w->calibrate && !w->calibration_stop_pending &&
		!w->restart_audio && !w->restart_algorithm;
}

static gchar *rate_label(int rate)
{
	return g_strdup_printf("%g kHz", rate / 1000.0);
}

/* The rate to use with a device: preferred if the device accepts it,
 * else the default rate, else the lowest rate it accepts */
static int pick_rate(int device, int preferred)
{
	int rates[16];
	int n = list_supported_sample_rates(device, rates, 16);
	if(!n) return preferred;
	int has_default = 0;
	for(int i = 0; i < n; i++) {
		if(rates[i] == preferred) return preferred;
		if(rates[i] == (int)PA_SAMPLE_RATE) has_default = 1;
	}
	return has_default ? (int)PA_SAMPLE_RATE : rates[0];
}

static int combo_active_int(GtkWidget *combo, int *value)
{
	const gchar *id = gtk_combo_box_get_active_id(GTK_COMBO_BOX(combo));
	if(!id) return 0;
	char *end = NULL;
	long v = strtol(id, &end, 10);
	if(!end || *end) return 0;
	*value = (int)v;
	return 1;
}

static void combo_append_int(GtkWidget *combo, int id, const char *text)
{
	char s[32];
	snprintf(s, sizeof(s), "%d", id);
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(combo), s, text);
}

static void combo_set_active_int(GtkWidget *combo, int id)
{
	char s[32];
	snprintf(s, sizeof(s), "%d", id);
	if(!gtk_combo_box_set_active_id(GTK_COMBO_BOX(combo), s))
		gtk_combo_box_set_active(GTK_COMBO_BOX(combo), -1);
}

/* Text for the top bar button and the dialog: device, audio system, rate */
static gchar *audio_summary(struct main_window *w)
{
	if(w->restart_audio) return g_strdup(_("Opening audio input…"));
	const struct audio_file_info *file = audio_file_get_info();
	if(file) {
		gchar *name = g_path_get_basename(file->path);
		gchar *rate = rate_label(file->sample_rate);
		gchar *s = g_strdup_printf(_("Recording: %s · %s"), name, rate);
		g_free(rate);
		g_free(name);
		return s;
	}
	const char *device = get_audio_input_device_name();
	if(!w->audio_ok || !device) return g_strdup(_("No audio input"));
	const char *api = get_audio_api_name();
	gchar *rate = rate_label(w->nominal_sr);
	gchar *s = g_strdup_printf("%s · %s · %s", device, api ? api : "?", rate);
	g_free(rate);
	return s;
}

static void fill_api_combo(struct audio_settings *as)
{
	gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(as->api_combo));
	int *types = NULL;
	char **names = NULL;
	int count = 0;
	int current = AUDIO_API_DEFAULT;
	if(!list_audio_apis(&types, &names, &count, &current)) {
		for(int i = 0; i < count; i++)
			combo_append_int(as->api_combo, types[i], names[i]);
		free_audio_apis(types, names, count);
	}
	combo_set_active_int(as->api_combo, current);
}

static void fill_device_combo(struct audio_settings *as)
{
	struct main_window *w = as->w;
	gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(as->device_combo));
	int *devices = NULL;
	char **names = NULL;
	int count = 0;
	int default_device = AUDIO_DEVICE_DEFAULT;
	if(!list_audio_input_devices(&devices, &names, &count, &default_device)) {
		for(int i = 0; i < count; i++) {
			/* TRANSLATORS: %s is the name of the audio input device that the system uses by default */
			gchar *text = devices[i] == default_device
				? g_strdup_printf(_("%s (default)"), names[i])
				: g_strdup(names[i]);
			combo_append_int(as->device_combo, devices[i], text);
			g_free(text);
		}
		free_audio_input_devices(devices, names, count);
	}
	/* A recording as the input: its name while it is, else an entry to choose one */
	const struct audio_file_info *file = audio_file_get_info();
	if(file) {
		gchar *name = g_path_get_basename(file->path);
		/* TRANSLATORS: input device list entry; %s is the file name of the recording in use */
		gchar *text = g_strdup_printf(_("Recording: %s"), name);
		combo_append_int(as->device_combo, AUDIO_DEVICE_FILE, text);
		g_free(text);
		g_free(name);
	} else {
		/* TRANSLATORS: input device list entry: choose a WAV or FLAC recording as the input */
		combo_append_int(as->device_combo, AUDIO_DEVICE_FILE, _("Audio file…"));
	}
	/* Nothing is selected when no input is open */
	combo_set_active_int(as->device_combo,
		file ? AUDIO_DEVICE_FILE
			: w->audio_ok ? w->audio_device
				      : AUDIO_DEVICE_DEFAULT);
}

static void fill_rate_combo(struct audio_settings *as)
{
	struct main_window *w = as->w;
	gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(as->rate_combo));
	if(!w->audio_ok || audio_file_is_open()) return;
	int rates[16];
	int n = list_supported_sample_rates(w->audio_device, rates, 16);
	for(int i = 0; i < n; i++) {
		gchar *text = rate_label(rates[i]);
		combo_append_int(as->rate_combo, rates[i], text);
		g_free(text);
	}
	combo_set_active_int(as->rate_combo, w->nominal_sr);
}

static int fill_output_combo(struct audio_settings *as)
{
	gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(as->output_combo));
	int *devices = NULL;
	char **names = NULL;
	int count = 0, default_device = AUDIO_DEVICE_DEFAULT;
	int selected = get_audio_output_device();
	if(list_audio_output_devices(&devices, &names, &count, &default_device)) return 0;
	for(int i = 0; i < count; i++) {
		gchar *text = devices[i] == default_device
			? g_strdup_printf(_("%s (system default)"), names[i])
			: g_strdup(names[i]);
		combo_append_int(as->output_combo, devices[i], text);
		g_free(text);
	}
	free_audio_output_devices(devices, names, count);
	combo_set_active_int(as->output_combo, selected);
	return count > 0;
}

static void update_status(struct audio_settings *as)
{
	struct main_window *w = as->w;
	gchar *summary = audio_summary(w);
	const char *note = NULL;
	if(w->calibrate)
		note = _("Audio settings are locked during calibration.");
	else if(w->audio_message && !w->restart_audio)
		note = w->audio_message;
	else if(!w->controls_active)
		note = _(
			"Input settings are locked on snapshot tabs; live listening still uses the current input.");

	gchar *text = note ? g_strconcat(summary, "\n", note, NULL) : g_strdup(summary);
	if(w->listen_active) {
		gchar *with_listening = g_strconcat(text, "\n",
			_("Live listening is active. Use headphones to avoid acoustic feedback."),
			NULL);
		g_free(text);
		text = with_listening;
	}
	gtk_label_set_text(GTK_LABEL(as->status_label), text);
	g_free(text);
	g_free(summary);
}

static void refresh(struct audio_settings *as)
{
	int allowed = audio_change_allowed(as->w);
	int monitor_allowed = monitor_change_allowed(as->w);
	as->updating = 1;
	fill_api_combo(as);
	fill_device_combo(as);
	fill_rate_combo(as);
	int have_outputs = fill_output_combo(as);
	gtk_range_set_value(GTK_RANGE(as->volume_scale), as->w->listen_volume * 100);
	as->updating = 0;
	gtk_widget_set_sensitive(as->api_combo, allowed);
	gtk_widget_set_sensitive(as->device_combo, allowed);
	gtk_widget_set_sensitive(
		as->rate_combo, allowed && as->w->audio_ok && !audio_file_is_open());
	gtk_widget_set_sensitive(as->output_combo, monitor_allowed && have_outputs);
	gtk_widget_set_sensitive(as->volume_scale, monitor_allowed);
	open_system_volume(as);
	update_status(as);
}

static void handle_api_changed(GtkComboBox *combo, struct audio_settings *as)
{
	UNUSED(combo);
	struct main_window *w = as->w;
	int type;
	if(as->updating || !audio_change_allowed(w) || !combo_active_int(as->api_combo, &type))
		return;
	if(type == get_audio_api()) return;
	/* Resolve the new system's default input and rate after PortAudio restarts. */
	request_audio_restart(w, type, AUDIO_DEVICE_DEFAULT, AUDIO_SAMPLE_RATE_AUTOMATIC);
}

static void handle_device_changed(GtkComboBox *combo, struct audio_settings *as)
{
	UNUSED(combo);
	struct main_window *w = as->w;
	int device;
	if(as->updating || !audio_change_allowed(w) || !combo_active_int(as->device_combo, &device))
		return;
	if(device == AUDIO_DEVICE_FILE) {
		open_recording_dialog(w);
		// Back to the input in use, if nothing was opened
		if(w->audio_settings == as) refresh(as);
		return;
	}
	int file = audio_file_is_open();
	if(w->audio_ok && !file && device == w->audio_device) return;
	/* Keep the current rate if the new device has it (the device's rate, for a recording) */
	request_audio_restart(w, w->audio_api, device,
		pick_rate(device, file ? w->pending_audio_rate : w->nominal_sr));
}

static void handle_rate_changed(GtkComboBox *combo, struct audio_settings *as)
{
	UNUSED(combo);
	struct main_window *w = as->w;
	int rate;
	if(as->updating || !audio_change_allowed(w) || !combo_active_int(as->rate_combo, &rate))
		return;
	if(rate == w->nominal_sr) return;
	request_audio_restart(w, w->audio_api, w->audio_device, rate);
}

static void handle_output_changed(GtkComboBox *combo, struct audio_settings *as)
{
	UNUSED(combo);
	struct main_window *w = as->w;
	int device;
	if(as->updating || !monitor_change_allowed(w) ||
		!combo_active_int(as->output_combo, &device) || device == get_audio_output_device())
		return;

	int restart = w->listen_active;
	stop_audio_monitor();
	if(restart) {
		w->listen_active = 0;
	}
	set_audio_output_device(device);
	g_free(w->audio_output_device_name);
	w->audio_output_device_name = g_strdup(get_audio_output_device_name());
	save_on_change(w);

	if(restart) {
		char *message = NULL;
		if(start_audio_monitor(device, w->listen_volume, &message)) {
			w->audio_message = _(
				"The selected output could not be opened; live listening is off.");
			error("%s", message ? message : w->audio_message);
			g_free(message);
		} else {
			w->listen_active = 1;
			w->audio_message = NULL;
		}
	}
	audio_settings_update(w);
}

static void handle_volume_changed(GtkRange *range, struct audio_settings *as)
{
	struct main_window *w = as->w;
	if(as->updating) return;
	w->listen_volume = gtk_range_get_value(range) / 100;
	set_audio_monitor_volume(w->listen_volume);
}

static double now_s(void)
{
	return g_get_monotonic_time() / 1e6;
}

/* "−12 dBFS", with a true minus sign */
static gchar *db_text(double db)
{
	if(db <= LEVEL_FLOOR_DB) return g_strdup_printf("< \xE2\x88\x92%.0f dBFS", -LEVEL_FLOOR_DB);
	if(db > -0.5) return g_strdup("0 dBFS");
	return g_strdup_printf("\xE2\x88\x92%.0f dBFS", -db);
}

/* Where a level falls on the bar, 0 to 1 */
static double bar_fraction(double db)
{
	double f = (db - LEVEL_FLOOR_DB) / -LEVEL_FLOOR_DB;
	return f < 0 ? 0 : f > 1 ? 1
				 : f;
}

/* The colour of a level: green, amber over LEVEL_LOW_DB, red over LEVEL_HIGH_DB */
static void level_color(cairo_t *cr, double db)
{
	if(db > LEVEL_HIGH_DB)
		cairo_set_source_rgb(cr, 0.85, 0.2, 0.18);
	else if(db > LEVEL_LOW_DB)
		cairo_set_source_rgb(cr, 0.95, 0.68, 0.1);
	else
		cairo_set_source_rgb(cr, 0.3, 0.69, 0.31);
}

/* The bar of the peaks in its colours, and the mark of the highest one */
static void draw_level(GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer data)
{
	UNUSED(area);
	struct audio_settings *as = data;
	const struct level_meter *m = &as->meter;
	cairo_set_source_rgba(cr, 0.5, 0.5, 0.5, 0.25);
	cairo_rectangle(cr, 0, 0, width, height);
	cairo_fill(cr);
	if(!as->meter_live) return;
	// The bar, in its three zones
	const double edges[] = {LEVEL_FLOOR_DB, LEVEL_LOW_DB, LEVEL_HIGH_DB, 0};
	double top = bar_fraction(m->peak_db) * width;
	for(int i = 0; i < 3; i++) {
		double x0 = bar_fraction(edges[i]) * width, x1 = bar_fraction(edges[i + 1]) * width;
		if(x1 > top) x1 = top;
		if(x1 <= x0) break;
		level_color(cr, (edges[i] + edges[i + 1]) / 2);
		cairo_rectangle(cr, x0, 0, x1 - x0, height);
		cairo_fill(cr);
	}
	// The mark of the highest peak, two pixels wide
	if(m->hold_db > LEVEL_FLOOR_DB) {
		double x = bar_fraction(m->hold_db) * width;
		level_color(cr, m->hold_db);
		cairo_rectangle(cr, x < 2 ? 0 : x - 2, 0, 2, height);
		cairo_fill(cr);
	}
}

static void show_meter(struct audio_settings *as, int live, double now)
{
	const struct level_meter *m = &as->meter;
	as->meter_live = live;
	gtk_widget_queue_draw(as->level_bar);
	gchar *hold = live ? db_text(m->hold_db) : g_strdup("\xE2\x80\x94");
	gtk_label_set_text(GTK_LABEL(as->level_label), hold);
	g_free(hold);
	gtk_widget_set_opacity(as->clip_label, live && level_meter_clipping(m, now) ? 1 : 0.15);
	unsigned clips;
	gchar *max = db_text(level_meter_recent(m, now, &clips));
	/* TRANSLATORS: Audio settings, under the input level: the highest peak of the last
	 * seconds (%d, 5; %s is "−14 dBFS") and how many samples reached full scale in them */
	gchar *detail = g_strdup_printf(_("Last %d s: highest %s \xC2\xB7 clipped samples: %u"),
		LEVEL_RECENT_S, max, clips);
	gtk_label_set_text(GTK_LABEL(as->level_detail), detail);
	g_free(detail);
	g_free(max);
}

static void set_volume_note(struct audio_settings *as, const char *text)
{
	gtk_label_set_text(GTK_LABEL(as->volume_note), text ? text : "");
	gtk_widget_set_visible(as->volume_note, text && *text);
}

/* The level in the system on the scale, without setting it again */
static void show_system_volume(struct audio_settings *as)
{
	double v;
	if(!input_volume_available() || input_volume_get(&v)) return;
	if(fabs(gtk_range_get_value(GTK_RANGE(as->system_scale)) - v * 100) < 0.5) return;
	as->updating = 1;
	gtk_range_set_value(GTK_RANGE(as->system_scale), v * 100);
	as->updating = 0;
}

static const char *adjust_result(int state)
{
	switch(state) {
	case LEVEL_ADJUST_DONE:
		/* TRANSLATORS: Audio settings: Adjust ended well */
		return _("Adjusted: the peaks of the ticks reach about \xE2\x88\x92"
			 "12 dBFS, with room for louder positions.");
	case LEVEL_ADJUST_TOO_LOW:
		return _("The level is at its highest and the ticks are still weak: bring the "
			 "microphone closer to the watch, or use a preamplifier.");
	case LEVEL_ADJUST_SILENT:
		return _("No ticks heard, even at the highest level: is the watch on the "
			 "microphone, and the right input chosen?");
	case LEVEL_ADJUST_TOO_HIGH:
		return _("Even at the lowest level the peaks are too high: move the microphone "
			 "away a little, or lower the gain of the preamplifier.");
	default:
		return _("The peaks jump between two close levels: the noise may come and go. "
			 "Try again in silence.");
	}
}

static void stop_adjust(struct audio_settings *as, int state)
{
	as->adjusting = 0;
	/* TRANSLATORS: Audio settings: the button that sets the level of the input by itself */
	gtk_button_set_label(GTK_BUTTON(as->adjust_button), _("_Adjust"));
	gtk_widget_set_sensitive(as->system_scale, TRUE);
	set_volume_note(as, state >= 0 ? adjust_result(state) : NULL);
}

/* Adjust: the peaks of a window, then a step */
/* "Adjusting: step 3 · peaks −20 dBFS at 35 %" */
static void show_adjust_progress(struct audio_settings *as, double peak_db, unsigned clips)
{
	gchar *peak = db_text(peak_db);
	gchar *text = clips
		/* TRANSLATORS: Audio settings: Adjust is running; %d is the step, %.0f the level of the system in % */
		? g_strdup_printf(_("Adjusting, step %d: it clipped at %.0f %%; trying %.0f %%."),
			  as->adjust.steps, as->adjust_from * 100, as->adjust_volume * 100)
		/* TRANSLATORS: Audio settings: Adjust is running; %d is the step, %s a peak in dBFS, %.0f levels in % */
		: g_strdup_printf(_("Adjusting, step %d: peaks %s at %.0f %%; trying %.0f %%."),
			  as->adjust.steps, peak, as->adjust_from * 100, as->adjust_volume * 100);
	set_volume_note(as, text);
	g_free(text);
	g_free(peak);
}

/* Adjust: the peaks of a window, then a step. What comes while the last step
 * settles is left out. */
static void adjust_window(struct audio_settings *as, float peak, unsigned clips, double now)
{
	if(now - as->window_start < 0) return;
	if(peak > as->window_peak) as->window_peak = peak;
	as->window_clips += clips;
	if(now - as->window_start < LEVEL_ADJUST_WINDOW_S) return;
	double peak_db = level_db(as->window_peak);
	unsigned window_clips = as->window_clips;
	as->adjust_from = as->adjust_volume;
	int state = level_adjust_step(&as->adjust, peak_db, window_clips, &as->adjust_volume);
	if(as->adjust_volume != as->adjust_from && input_volume_set(as->adjust_volume))
		state = LEVEL_ADJUST_GAVE_UP;
	as->window_peak = 0;
	as->window_clips = 0;
	as->window_start = now + LEVEL_ADJUST_SETTLE_S;
	show_system_volume(as);
	if(state != LEVEL_ADJUST_RUNNING)
		stop_adjust(as, state);
	else
		show_adjust_progress(as, peak_db, window_clips);
}

/* The level of the peaks: what came since the last time, every LEVEL_UPDATE_MS */
static gboolean update_level(struct audio_settings *as)
{
	int live = as->w->audio_ok && !as->w->restart_audio;
	float peak = 0;
	unsigned clips = 0;
	if(live) get_audio_peak(&peak, &clips);
	double now = now_s();
	double dt = as->last_update > 0 ? now - as->last_update : LEVEL_UPDATE_MS / 1000.0;
	as->last_update = now;
	level_meter_update(&as->meter, peak, clips, now, dt);
	show_meter(as, live, now);
	if(as->adjusting) adjust_window(as, peak, clips, now);
	if(!as->adjusting && now - as->last_poll >= VOLUME_POLL_S) {
		as->last_poll = now;
		show_system_volume(as);
	}
	return TRUE;
}

/* The level in the system of the input in use, found again when the input changes */
static void open_system_volume(struct audio_settings *as)
{
	struct main_window *w = as->w;
	int file = audio_file_is_open();
	const char *name = w->audio_ok && !file ? get_audio_input_device_name() : NULL;
	if(!g_strcmp0(as->volume_device, name ? name : "")) return;
	if(as->adjusting) stop_adjust(as, -1);
	g_free(as->volume_device);
	as->volume_device = g_strdup(name ? name : "");
	const char *backend = input_volume_backend_name();
	int ok = name && !input_volume_open(name, w->audio_device == get_default_audio_input_device());
	gtk_widget_set_sensitive(as->volume_box, ok);
	if(ok) {
		set_volume_note(as, NULL);
		show_system_volume(as);
	} else if(!backend)
		set_volume_note(as, _("This build cannot change the level of the input: use the "
				      "sound settings of the system."));
	else if(file)
		set_volume_note(as, _("A recording is the input: it has no level to change."));
	else
		set_volume_note(as, _("The level of this input cannot be changed from here: use "
				      "the sound settings of the system."));
}

static void handle_system_volume(GtkRange *range, struct audio_settings *as)
{
	if(as->updating || as->adjusting) return;
	input_volume_set(gtk_range_get_value(range) / 100);
}

static void handle_adjust(GtkButton *button, struct audio_settings *as)
{
	UNUSED(button);
	if(as->adjusting) {
		stop_adjust(as, -1);
		return;
	}
	if(!input_volume_available()) return;
	// Always from the same level, whatever it was: the same watch ends at the same one
	as->adjust_volume = level_adjust_start(&as->adjust);
	if(input_volume_set(as->adjust_volume)) return;
	as->adjusting = 1;
	show_system_volume(as);
	as->window_peak = 0;
	as->window_clips = 0;
	as->window_start = now_s() + LEVEL_ADJUST_SETTLE_S;
	/* TRANSLATORS: Audio settings: Adjust is running; the button stops it */
	gtk_button_set_label(GTK_BUTTON(as->adjust_button), _("_Stop"));
	gtk_widget_set_sensitive(as->system_scale, FALSE);
	set_volume_note(as, _("Adjusting: let the watch tick on the microphone, in silence."));
}

static void handle_destroy(GtkWidget *dialog, struct audio_settings *as)
{
	UNUSED(dialog);
	if(as->level_timeout) g_source_remove(as->level_timeout);
	input_volume_close();
	g_free(as->volume_device);
	as->w->audio_settings = NULL;
	free(as);
}

static void handle_response(GtkDialog *dialog, gint response, struct audio_settings *as)
{
	UNUSED(response);
	UNUSED(as);
	tg_window_destroy(GTK_WIDGET(dialog));
}

/* The audio system, the input device and its rate */
static void add_input_rows(struct audio_settings *as, GtkWidget *input)
{
	as->api_combo = gtk_combo_box_text_new();
	gtk_widget_set_tooltip_text(as->api_combo,
		_("The sound system used for recording and live listening.\n"
		  "Choosing another one selects its\n"
		  "default input and the default rate."));
	gtk_widget_set_size_request(as->api_combo, 260, -1);
	tg_list_row(input, _("Audio system"), as->api_combo);

	as->device_combo = gtk_combo_box_text_new();
	gtk_widget_set_size_request(as->device_combo, 260, -1);
	tg_list_row(input, _("Input device"), as->device_combo);

	as->rate_combo = gtk_combo_box_text_new();
	gtk_widget_set_tooltip_text(
		as->rate_combo, _("Only the rates the input device accepts are listed."));
	gtk_widget_set_size_request(as->rate_combo, 260, -1);
	tg_list_row(input, _("Sample rate"), as->rate_combo);
}

/* The meter of the input: a bar, the highest peak and the clipping light */
static void add_level_meter(struct audio_settings *as, GtkWidget *content, GtkWidget *input)
{
	GtkWidget *level = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, TG_SPACE_SM);
	// The bar turns amber over −12 dBFS and red over −6 dBFS
	as->level_bar = gtk_drawing_area_new();
	gtk_widget_set_size_request(as->level_bar, 150, 10);
	gtk_widget_set_valign(as->level_bar, GTK_ALIGN_CENTER);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(as->level_bar), draw_level, as, NULL);
	tg_box_pack(GTK_BOX(level), as->level_bar, TRUE, TRUE, 0);
	as->level_label = gtk_label_new("");
	gtk_label_set_width_chars(GTK_LABEL(as->level_label), 10);
	gtk_label_set_xalign(GTK_LABEL(as->level_label), 1);
	gtk_widget_set_tooltip_text(as->level_label,
		_("The highest peak of the last moments. The ticks are best with peaks "
		  "between \xE2\x88\x92"
		  "18 and \xE2\x88\x92"
		  "12 dBFS: in amber there is little room left for a louder position, in red "
		  "it may clip."));
	tg_box_pack(GTK_BOX(level), as->level_label, FALSE, FALSE, 0);
	/* TRANSLATORS: Audio settings: lit while the input clips. Short, in capitals */
	as->clip_label = gtk_label_new(_("CLIP"));
	gtk_widget_add_css_class(as->clip_label, "error");
	gtk_widget_set_tooltip_text(as->clip_label,
		_("Lit for a few seconds when a sample reaches full scale: the tops of the "
		  "ticks are cut, and the measurement can go wrong. Lower the level."));
	tg_box_pack(GTK_BOX(level), as->clip_label, FALSE, FALSE, 0);
	tg_list_row(input, _("Input level"), level);
	as->level_detail = tg_help_label_new("");
	gtk_widget_set_margin_start(as->level_detail, TG_SPACE_SM);
	tg_box_pack(GTK_BOX(content), as->level_detail, FALSE, FALSE, 0);
}

/* The level of the input in the system, and Adjust */
static void add_system_volume(struct audio_settings *as, GtkWidget *content, GtkWidget *input)
{
	as->volume_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, TG_SPACE_SM);
	as->system_scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 100, 1);
	gtk_scale_set_draw_value(GTK_SCALE(as->system_scale), TRUE);
	gtk_scale_set_value_pos(GTK_SCALE(as->system_scale), GTK_POS_RIGHT);
	gtk_widget_set_size_request(as->system_scale, 170, -1);
	gtk_widget_set_tooltip_text(as->system_scale,
		_("The input volume of the microphone in the sound settings of the system. "
		  "A change also applies to other programs."));
	tg_box_pack(GTK_BOX(as->volume_box), as->system_scale, TRUE, TRUE, 0);
	as->adjust_button = gtk_button_new_with_mnemonic(_("_Adjust"));
	gtk_widget_set_tooltip_text(as->adjust_button,
		_("Moves the level until the peaks of the ticks reach \xE2\x88\x92"
		  "12 dBFS, leaving room for louder positions. Takes about fifteen seconds; "
		  "best done in the position where the ticks sound loudest."));
	tg_box_pack(GTK_BOX(as->volume_box), as->adjust_button, FALSE, FALSE, 0);
	/* TRANSLATORS: Audio settings: the input volume in the sound settings of the system (%) */
	tg_list_row(input, _("System input level (%)"), as->volume_box);
	as->volume_note = tg_help_label_new("");
	gtk_label_set_max_width_chars(GTK_LABEL(as->volume_note), 60);
	gtk_widget_set_margin_start(as->volume_note, TG_SPACE_SM);
	tg_box_pack(GTK_BOX(content), as->volume_note, FALSE, FALSE, 0);
}

static void add_listening_group(struct audio_settings *as, GtkWidget *content)
{
	/* TRANSLATORS: Audio settings: heading of the live listening settings (output, volume) */
	GtkWidget *heading = tg_heading_new(_("Listening"));
	gtk_widget_set_margin_top(heading, TG_SPACE_MD);
	tg_box_pack(GTK_BOX(content), heading, FALSE, FALSE, 0);
	GtkWidget *listening = tg_boxed_list_new();
	tg_box_pack(GTK_BOX(content), listening, FALSE, FALSE, 0);

	as->output_combo = gtk_combo_box_text_new();
	gtk_widget_set_size_request(as->output_combo, 260, -1);
	gtk_widget_set_tooltip_text(as->output_combo,
		_("Only output devices from the selected audio system are listed."));
	tg_list_row(listening, _("Output device"), as->output_combo);

	as->volume_scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 50, 1);
	gtk_scale_set_draw_value(GTK_SCALE(as->volume_scale), TRUE);
	gtk_scale_set_value_pos(GTK_SCALE(as->volume_scale), GTK_POS_RIGHT);
	gtk_widget_set_size_request(as->volume_scale, 260, -1);
	gtk_widget_set_tooltip_text(as->volume_scale,
		_("Independent of input gain. Raising headphone volume does not improve the measurement signal."));
	tg_list_row(listening, _("Listening volume (%)"), as->volume_scale);

	as->listen_help = tg_help_label_new(_(
		"Use headphones; speakers can feed back into the microphone. Listen for clock ticks versus room noise, "
		"try different pickup positions and contact pressure, and notice knocks, cable rubbing, or possible clipping. "
		"Compare clipping with the input level meter. Listening volume does not change input gain, and the sound "
		"does not provide an automatic mechanical diagnosis."));
	gtk_label_set_max_width_chars(GTK_LABEL(as->listen_help), 60);
	gtk_widget_set_margin_top(as->listen_help, TG_SPACE_XS);
	tg_box_pack(GTK_BOX(content), as->listen_help, FALSE, FALSE, 0);
}

static void connect_controls(struct audio_settings *as)
{
	g_signal_connect(as->api_combo, "changed", G_CALLBACK(handle_api_changed), as);
	g_signal_connect(as->device_combo, "changed", G_CALLBACK(handle_device_changed), as);
	g_signal_connect(as->rate_combo, "changed", G_CALLBACK(handle_rate_changed), as);
	g_signal_connect(as->output_combo, "changed", G_CALLBACK(handle_output_changed), as);
	g_signal_connect(as->volume_scale, "value-changed", G_CALLBACK(handle_volume_changed), as);
	g_signal_connect(as->system_scale, "value-changed", G_CALLBACK(handle_system_volume), as);
	g_signal_connect(as->adjust_button, "clicked", G_CALLBACK(handle_adjust), as);
	g_signal_connect(as->dialog, "response", G_CALLBACK(handle_response), as);
	g_signal_connect(as->dialog, "destroy", G_CALLBACK(handle_destroy), as);
}

void audio_settings_open(struct main_window *w)
{
	if(w->audio_settings) {
		gtk_window_present(GTK_WINDOW(w->audio_settings->dialog));
		return;
	}

	struct audio_settings *as = calloc(1, sizeof(*as));
	if(!as) return;
	as->w = w;
	w->audio_settings = as;
	level_meter_reset(&as->meter);

	/* Transient for the main window, so it stays on top of it, but not modal */
	as->dialog = gtk_dialog_new_with_buttons(_("Audio settings"), GTK_WINDOW(w->window),
		GTK_DIALOG_DESTROY_WITH_PARENT, _("_Close"), GTK_RESPONSE_CLOSE, NULL);
	gtk_window_set_resizable(GTK_WINDOW(as->dialog), FALSE);

	// Two groups of settings, input and listening, one setting per row
	GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, TG_SPACE_SM);
	tg_set_margin(content, TG_SPACE_LG);
	tg_container_add(gtk_dialog_get_content_area(GTK_DIALOG(as->dialog)), content);

	/* TRANSLATORS: Audio settings: heading of the input settings (system, device, rate, level) */
	tg_box_pack(GTK_BOX(content), tg_heading_new(_("Input")), FALSE, FALSE, 0);
	GtkWidget *input = tg_boxed_list_new();
	tg_box_pack(GTK_BOX(content), input, FALSE, FALSE, 0);
	add_input_rows(as, input);
	add_level_meter(as, content, input);
	add_system_volume(as, content, input);
	add_listening_group(as, content);

	as->status_label = tg_help_label_new("");
	gtk_label_set_max_width_chars(GTK_LABEL(as->status_label), 50);
	gtk_label_set_selectable(GTK_LABEL(as->status_label), TRUE);
	gtk_widget_set_margin_top(as->status_label, TG_SPACE_SM);
	tg_box_pack(GTK_BOX(content), as->status_label, FALSE, FALSE, 0);

	refresh(as);
	connect_controls(as);

	as->level_timeout = g_timeout_add(LEVEL_UPDATE_MS, (GSourceFunc)update_level, as);
	update_level(as);

	tg_show_all(as->dialog);
	gtk_window_present(GTK_WINDOW(as->dialog));
}

/* Show the current audio state in the Listen LIVE button and, if open, the dialog */
void audio_settings_update(struct main_window *w)
{
	if(w->listen_button) {
		w->listen_updating = 1;
		tg_toggle_set(GTK_WIDGET(w->listen_button), w->listen_active);
		tg_button_set_icon_label(w->listen_button, "audio-headphones-symbolic",
			w->listen_active ? _("Listening LIVE") : _("Listen LIVE"));
		if(w->listen_active)
			gtk_widget_add_css_class(w->listen_button, "suggested-action");
		else
			gtk_widget_remove_css_class(w->listen_button, "suggested-action");
		w->listen_updating = 0;
	}
	if(w->audio_button_label) {
		gchar *summary = audio_summary(w);
		gtk_label_set_text(GTK_LABEL(w->audio_button_label), summary);
		gchar *tip =
			g_strconcat(summary, "\n", _("Click to change the audio settings."), NULL);
		gtk_widget_set_tooltip_text(w->audio_button, tip);
		g_free(tip);
		g_free(summary);
	}
	if(w->audio_settings) refresh(w->audio_settings);
}

int audio_settings_is_open(struct main_window *w)
{
	return w->audio_settings != NULL;
}
