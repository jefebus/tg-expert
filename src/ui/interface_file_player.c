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

/* A recording as the input: its options dialog and the player.
 * See interface_internal.h for what the files of the window share. */

#include "interface_internal.h"

/* Called by the feeder of a recording at maximum speed (audio_file.c): one
 * more analysis cycle, with the settings last given by recompute(). Returns
 * its number once it has been computed; with show, its results are then
 * shown (refresh() reports it with audio_file_cycle_done()). */
uint64_t file_cycle_trigger(void *data, int show)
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
	if(computed && show) g_idle_add((GSourceFunc)refresh, w);
	return cycle;
}

/* The end of a recording: after one more analysis cycle, so that the last
 * audio is in the results, the run is closed into its own tab */
void file_check_end(struct main_window *w)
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

/* A row of the Import recording dialog: what the recording is (labels,
 * dimmed) or a choice about it (controls) */
static GtkWidget *dialog_row(GtkWidget *list, const char *title, GtkWidget *value)
{
	if(GTK_IS_LABEL(value)) {
		gtk_label_set_xalign(GTK_LABEL(value), 1);
		tg_add_class(value, TG_CLASS_DIM);
	}
	tg_list_row(list, title, value);
	return value;
}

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

/* What Import recording imports, once the watch is settled */
struct recording_choice {
	gchar *path; // UTF-8
	int channel, cal;
	gchar *watch; // NULL for none
	int bph;
	double la;
	int watch_changed;
};

static void recording_choice_free(void *data)
{
	struct recording_choice *c = data;
	g_free(c->path);
	g_free(c->watch);
	g_free(c);
}

/* The watch, beat rate and lift angle chosen for a recording are set as if
 * chosen in the measurement bar, then the recording becomes the input.
 * Nothing happens if the user cancelled the change of the watch of the
 * session (ok 0). */
static void recording_watch_settled(struct main_window *w, int ok, void *data)
{
	struct recording_choice *c = data;
	if(!ok) return;
	if(c->watch_changed) watch_remember(w, c->watch);
	watch_apply(w, c->bph, c->la);
	watch_sync_selection(w);
	if(request_audio_file(w, c->path, c->channel, c->cal))
		error("%s", _("The recording cannot be opened now."));
}

/* The Import recording dialog while it is open, for its answer */
struct recording_options {
	struct main_window *w;
	struct audio_file_info info;
	GtkWidget *channel_combo; // NULL for a mono recording
	GtkWidget *cal_spin;
	struct recording_watch r;
};

static void recording_options_free(void *data)
{
	struct recording_options *o = data;
	audio_file_info_clear(&o->info);
	g_free(o);
}

static void recording_options_answered(GtkWidget *dialog, int response, void *data)
{
	UNUSED(dialog);
	struct recording_options *o = data;
	if(response != GTK_RESPONSE_ACCEPT) return;
	struct main_window *w = o->w;
	int channel = AUDIO_FILE_MIX;
	if(o->channel_combo) {
		const gchar *id = gtk_combo_box_get_active_id(GTK_COMBO_BOX(o->channel_combo));
		if(id) channel = atoi(id);
	}
	gtk_spin_button_update(GTK_SPIN_BUTTON(o->cal_spin));
	int cal = (int)gtk_spin_button_get_value(GTK_SPIN_BUTTON(o->cal_spin));
	gchar *watch = g_strdup(gtk_combo_box_get_active_id(GTK_COMBO_BOX(o->r.watch)));
	int bph = bph_combo_value(o->r.bph);
	if(bph < 0) bph = 0;
	gtk_spin_button_update(GTK_SPIN_BUTTON(o->r.la));
	struct recording_choice *c = g_new0(struct recording_choice, 1);
	c->path = g_strdup(o->info.path);
	c->channel = channel;
	c->cal = cal;
	c->watch = watch && *watch ? watch : NULL;
	if(!c->watch) g_free(watch);
	c->bph = bph;
	c->la = gtk_spin_button_get_value(GTK_SPIN_BUTTON(o->r.la));
	c->watch_changed = g_strcmp0(c->watch, selected_watch(w)) != 0;
	if(c->watch_changed) {
		// Asks first when the session has measurements with another watch
		watch_select(w, c->watch);
		session_watch_change(w, c->watch, recording_watch_settled, c, recording_choice_free);
		return;
	}
	recording_watch_settled(w, 1, c);
	recording_choice_free(c);
}

/* The file, its sample rate and its duration */
static void add_recording_facts(GtkWidget *grid, const struct audio_file_info *info)
{
	gchar *name = g_path_get_basename(info->path);
	GtkWidget *name_label = gtk_label_new(name);
	gtk_label_set_ellipsize(GTK_LABEL(name_label), PANGO_ELLIPSIZE_MIDDLE);
	gtk_label_set_max_width_chars(GTK_LABEL(name_label), 50);
	gtk_widget_set_tooltip_text(name_label, info->path);
	dialog_row(grid, _("File"), name_label);
	g_free(name);

	gchar *text = g_strdup_printf("%g kHz", info->sample_rate / 1000.0);
	dialog_row(grid, _("Sample rate"), gtk_label_new(text));
	g_free(text);

	char duration[32];
	format_duration(duration, sizeof(duration), info->duration);
	dialog_row(grid, _("Duration"), gtk_label_new(duration));
}

static GtkWidget *create_channel_combo(int channels)
{
	GtkWidget *channel_combo = gtk_combo_box_text_new();
	gtk_combo_box_text_append(
		GTK_COMBO_BOX_TEXT(channel_combo), "-1", _("All channels mixed"));
	for(int i = 0; i < channels; i++) {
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
	return channel_combo;
}

/* The saved watches, with the one in use chosen */
static GtkWidget *create_recording_watches(struct main_window *w)
{
	GtkWidget *combo = gtk_combo_box_text_new();
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(combo), "", _(WATCH_NONE_LABEL));
	gchar **names = list_watches(w);
	for(int i = 0; names[i]; i++)
		gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(combo), names[i], names[i]);
	g_strfreev(names);
	const char *current_watch = selected_watch(w);
	if(!current_watch || !gtk_combo_box_set_active_id(GTK_COMBO_BOX(combo), current_watch))
		gtk_combo_box_set_active_id(GTK_COMBO_BOX(combo), "");
	return combo;
}

/* The watch in the recording: a wrong beat rate gives no results at all */
static void add_recording_watch(GtkWidget *grid, struct recording_watch *r)
{
	struct main_window *w = r->w;
	r->updating = 1;
	r->watch = create_recording_watches(w);
	gtk_widget_set_tooltip_text(r->watch, _("Saved watches (bph and lift angle)"));
	dialog_row(grid, _("Watch"), r->watch);

	r->bph = bph_combo_new();
	bph_combo_show(r->bph, w->bph);
	gtk_widget_set_tooltip_text(r->bph,
		_("The beat rate of the watch in the recording,\n"
		  "or \"auto\" to detect it."));
	dialog_row(grid, _("Beats per hour (bph)"), r->bph);

	r->la = gtk_spin_button_new_with_range(MIN_LA, MAX_LA, 1);
	gtk_editable_set_width_chars(GTK_EDITABLE(r->la), 4);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(r->la), w->la);
	dialog_row(grid, _("Lift angle (degrees)"), r->la);
	r->updating = 0;
	g_signal_connect(r->watch, "changed", G_CALLBACK(recording_watch_changed), r);
	g_signal_connect(r->bph, "changed", G_CALLBACK(recording_values_changed), r);
	g_signal_connect(r->la, "value-changed", G_CALLBACK(recording_values_changed), r);
}

static GtkWidget *create_recording_cal(struct main_window *w)
{
	GtkWidget *cal_spin = gtk_spin_button_new_with_range(MIN_CAL, MAX_CAL, 1);
	gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(cal_spin), FALSE);
	gtk_editable_set_width_chars(GTK_EDITABLE(cal_spin), 6);
	g_signal_connect(cal_spin, "output", G_CALLBACK(output_cal), NULL);
	g_signal_connect(cal_spin, "input", G_CALLBACK(input_cal), NULL);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(cal_spin), w->cal);
	return cal_spin;
}

static GtkWidget *create_recording_dialog(struct main_window *w)
{
	/* TRANSLATORS: a WAV or FLAC file used as the audio input: it is imported,
	 * it is not a session file that is opened */
	GtkWidget *dialog = gtk_dialog_new_with_buttons(_("Import recording"),
		GTK_WINDOW(w->window), GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
		/* TRANSLATORS: button of the Import recording dialog */
		_("_Cancel"), GTK_RESPONSE_CANCEL, _("_Import"), GTK_RESPONSE_ACCEPT, NULL);
	gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_ACCEPT);
	tg_mark_response(dialog, GTK_RESPONSE_ACCEPT, TG_CLASS_SUGGESTED);
	gtk_window_set_resizable(GTK_WINDOW(dialog), FALSE);
	return dialog;
}

/* What the recording is, and the channel, watch and calibration to use with it */
static void recording_options_dialog(struct main_window *w, const char *path)
{
	struct recording_options *o = g_new0(struct recording_options, 1);
	o->w = w;
	char *message = NULL;
	if(audio_file_probe(path, &o->info, &message)) {
		error("%s", message ? message : _("The recording could not be opened."));
		g_free(message);
		recording_options_free(o);
		return;
	}

	GtkWidget *dialog = create_recording_dialog(w);
	// What the recording is, then the watch in it and the calibration
	GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, TG_SPACE_SM);
	tg_set_margin(content, TG_SPACE_LG);
	tg_container_add(gtk_dialog_get_content_area(GTK_DIALOG(dialog)), content);
	GtkWidget *grid = tg_boxed_list_new();
	tg_box_pack(GTK_BOX(content), grid, FALSE, FALSE, 0);
	add_recording_facts(grid, &o->info);
	if(o->info.channels > 1) {
		o->channel_combo = create_channel_combo(o->info.channels);
		dialog_row(grid, _("Channel"), o->channel_combo);
	}

	GtkWidget *heading = tg_heading_new(_("Watch"));
	gtk_widget_set_margin_top(heading, TG_SPACE_MD);
	tg_box_pack(GTK_BOX(content), heading, FALSE, FALSE, 0);
	grid = tg_boxed_list_new();
	tg_box_pack(GTK_BOX(content), grid, FALSE, FALSE, 0);
	o->r.w = w;
	add_recording_watch(grid, &o->r);
	o->cal_spin = create_recording_cal(w);
	dialog_row(grid, _("Calibration (s/d)"), o->cal_spin);

	GtkWidget *help = tg_help_label_new(
		_("The calibration of the sound card the recording was made with. "
		  "It is used while the recording is the input; the input device keeps its own."));
	gtk_label_set_max_width_chars(GTK_LABEL(help), 50);
	gtk_widget_set_margin_top(help, TG_SPACE_XS);
	tg_box_pack(GTK_BOX(content), help, FALSE, FALSE, 0);

	tg_dialog_open(dialog, recording_options_answered, o, recording_options_free);
}

static gchar *recording_folder = NULL; // where the last recording was chosen

/* A recording chosen in the file chooser: its options next */
static void recording_chosen(GtkWidget *dialog, int response, void *data)
{
	struct main_window *w = data;
	if(response != GTK_RESPONSE_ACCEPT) return;
	gchar *path = NULL;
	GFile *gf = gtk_file_chooser_get_file(GTK_FILE_CHOOSER(dialog));
	if(gf) {
		path = g_file_get_path(gf);
		g_object_unref(gf);
	}
	if(!path) return;
	g_free(recording_folder);
	recording_folder = g_path_get_dirname(path);
	gchar *utf8 = g_filename_to_utf8(path, -1, NULL, NULL, NULL);
	if(utf8) recording_options_dialog(w, utf8);
	g_free(utf8);
	g_free(path);
}

/* File > Import recording…, and "Audio file…" in the audio settings */
void open_recording_dialog(struct main_window *w)
{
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
	if(recording_folder) tg_chooser_set_folder(chooser, recording_folder);
	tg_dialog_open(dialog, recording_chosen, w, NULL);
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

/* The window of the player is there while a recording is the input */
static void show_file_player(struct main_window *w, int show)
{
	if(gtk_widget_get_visible(w->file_player) == show) return;
	// GTK 4 does not place windows: the system does
	gtk_widget_set_visible(w->file_player, show);
	// The keyboard stays with the main window (Ctrl+Space, the menus...)
	if(show) gtk_window_present(GTK_WINDOW(w->window));
}

static void update_file_name(struct main_window *w, const char *path)
{
	gchar *name = g_path_get_basename(path);
	if(g_strcmp0(gtk_label_get_text(GTK_LABEL(w->file_name_label)), name)) {
		gtk_label_set_text(GTK_LABEL(w->file_name_label), name);
		gtk_widget_set_tooltip_text(w->file_name_label, path);
	}
	g_free(name);
}

/* Play, or Pause while it plays */
static void update_play_button(struct main_window *w, enum audio_file_state state)
{
	const char *label, *icon, *tooltip;
	if(state == AUDIO_FILE_PLAYING) {
		icon = "media-playback-pause-symbolic";
		/* TRANSLATORS: button of the recording player: stop playing the recording for now */
		label = _("Pause");
		tooltip = _("Pause the playback of the recording.\n"
			    "The run goes on when it plays again.");
	} else {
		icon = "media-playback-start-symbolic";
		/* TRANSLATORS: button of the recording player */
		label = _("Play");
		tooltip = state == AUDIO_FILE_FINISHED
			? _("Play the recording again from its start, in a new run.")
			: _("Play the recording.");
	}
	gtk_widget_set_tooltip_text(w->file_play_button, tooltip);
	tg_button_set_icon_label(w->file_play_button, icon, label);
}

static void update_file_sensitivity(
	struct main_window *w, enum audio_file_state state, int calibrating)
{
	int locked = calibrating || w->restart_algorithm || w->restart_audio;
	gtk_widget_set_sensitive(w->file_play_button,
		!locked || state == AUDIO_FILE_PLAYING ||
			(state == AUDIO_FILE_PAUSED && !w->restart_audio));
	gtk_widget_set_sensitive(w->file_restart_button, !locked);
	// Maximum speed is of no use at the end, and calibration needs real time
	gtk_widget_set_sensitive(w->file_speed_button, !locked && state != AUDIO_FILE_FINISHED);
	gtk_widget_set_sensitive(w->file_close_button, !locked && w->controls_active);
}

/* "0:12 / 10:00" on the bar */
static void update_file_progress(struct main_window *w, double duration)
{
	double position = audio_file_position();
	if(position > duration) position = duration;
	gtk_progress_bar_set_fraction(
		GTK_PROGRESS_BAR(w->file_progress), duration > 0 ? position / duration : 0);
	char a[32], b[32], text[80];
	format_duration(a, sizeof(a), position);
	format_duration(b, sizeof(b), duration);
	snprintf(text, sizeof(text), "%s / %s", a, b);
	gtk_progress_bar_set_text(GTK_PROGRESS_BAR(w->file_progress), text);
}

/* The recording player: shown only while a recording is the input */
void file_player_update(struct main_window *w)
{
	if(!w->file_player) return;
	const struct audio_file_info *info = audio_file_get_info();
	show_file_player(w, info != NULL);
	if(!info) return;

	update_file_name(w, info->path);
	enum audio_file_state state = audio_file_get_state();
	int calibrating = w->calibrate || w->calibration_stop_pending;
	// Calibration measures in real time: the recording is analysed at 1x meanwhile
	if(calibrating && audio_file_get_max_speed()) audio_file_set_max_speed(0);
	update_play_button(w, state);
	update_file_sensitivity(w, state, calibrating);
	update_file_progress(w, info->duration);

	w->file_updating = 1;
	gtk_toggle_button_set_active(
		GTK_TOGGLE_BUTTON(w->file_speed_button), audio_file_get_max_speed());
	w->file_updating = 0;
}

/* Closing the player closes the recording, as its Close button does */
static gboolean file_player_delete(GtkWindow *window, struct main_window *w)
{
	UNUSED(window);
	if(gtk_widget_get_sensitive(w->file_close_button)) handle_file_close(NULL, w);
	return TRUE;
}

/* A small window of its own, over the main window, so that its controls are
 * not taken for those of the run (Pause, Snapshot) */
void make_file_player(struct main_window *w)
{
	GtkWidget *player = gtk_window_new();
	w->file_player = player;
	/* TRANSLATORS: title of the window with the controls of a recording used as input */
	gtk_window_set_title(GTK_WINDOW(player), _("Recording player"));
	gtk_window_set_transient_for(GTK_WINDOW(player), GTK_WINDOW(w->window));
	gtk_window_set_destroy_with_parent(GTK_WINDOW(player), TRUE);
	gtk_window_set_resizable(GTK_WINDOW(player), FALSE);
	g_signal_connect(player, "close-request", G_CALLBACK(file_player_delete), w);
	g_object_add_weak_pointer(G_OBJECT(player), (gpointer *)&w->file_player);

	GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	tg_set_margin(vbox, 8);
	tg_container_add(player, vbox);

	w->file_name_label = gtk_label_new(NULL);
	gtk_label_set_xalign(GTK_LABEL(w->file_name_label), 0);
	gtk_label_set_ellipsize(GTK_LABEL(w->file_name_label), PANGO_ELLIPSIZE_MIDDLE);
	gtk_label_set_max_width_chars(GTK_LABEL(w->file_name_label), 45);
	tg_box_pack(GTK_BOX(vbox), w->file_name_label, FALSE, FALSE, 0);

	w->file_progress = gtk_progress_bar_new();
	gtk_progress_bar_set_show_text(GTK_PROGRESS_BAR(w->file_progress), TRUE);
	gtk_widget_set_size_request(w->file_progress, 320, -1);
	gtk_widget_set_tooltip_text(
		w->file_progress, _("Position in the recording and its length."));
	tg_box_pack(GTK_BOX(vbox), w->file_progress, FALSE, FALSE, 0);

	GtkWidget *hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	tg_box_pack(GTK_BOX(vbox), hbox, FALSE, FALSE, 0);

	w->file_play_button = gtk_button_new();
	tg_button_set_icon_label(w->file_play_button, "media-playback-start-symbolic", _("Play"));
	tg_box_pack(GTK_BOX(hbox), w->file_play_button, FALSE, FALSE, 0);
	g_signal_connect(w->file_play_button, "clicked", G_CALLBACK(handle_file_play), w);

	w->file_restart_button =
		gtk_button_new_from_icon_name("media-skip-backward-symbolic");
	gtk_widget_set_tooltip_text(w->file_restart_button,
		_("Start the recording again\n"
		  "from its beginning, in a\n"
		  "new run."));
	tg_box_pack(GTK_BOX(hbox), w->file_restart_button, FALSE, FALSE, 0);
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
	tg_box_pack(GTK_BOX(hbox), w->file_speed_button, FALSE, FALSE, 0);
	g_signal_connect(w->file_speed_button, "toggled", G_CALLBACK(handle_file_speed), w);

	/* TRANSLATORS: button of the recording player: stop using the recording
	 * and go back to the input device */
	w->file_close_button = gtk_button_new_with_label(_("Close"));
	gtk_widget_set_tooltip_text(w->file_close_button,
		_("Close the recording and go\n"
		  "back to the input device."));
	tg_box_pack_end(GTK_BOX(hbox), w->file_close_button, FALSE, FALSE, 0);
	g_signal_connect(w->file_close_button, "clicked", G_CALLBACK(handle_file_close), w);

	tg_show_all(vbox);
}
