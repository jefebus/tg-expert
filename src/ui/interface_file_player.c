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
	if(computed && show) gdk_threads_add_idle((GSourceFunc)refresh, w);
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
	struct audio_file_info info = o->info; // a copy to read; o owns its strings

	/* TRANSLATORS: a WAV or FLAC file used as the audio input: it is imported,
	 * it is not a session file that is opened */
	GtkWidget *dialog = gtk_dialog_new_with_buttons(_("Import recording"),
		GTK_WINDOW(w->window), GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
		/* TRANSLATORS: button of the Import recording dialog */
		_("_Cancel"), GTK_RESPONSE_CANCEL, _("_Import"), GTK_RESPONSE_ACCEPT, NULL);
	gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_ACCEPT);
	tg_mark_response(dialog, GTK_RESPONSE_ACCEPT, TG_CLASS_SUGGESTED);
	gtk_window_set_resizable(GTK_WINDOW(dialog), FALSE);

	// What the recording is, then the watch in it and the calibration
	GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, TG_SPACE_SM);
	gtk_container_set_border_width(GTK_CONTAINER(content), TG_SPACE_LG);
	gtk_container_add(GTK_CONTAINER(gtk_dialog_get_content_area(GTK_DIALOG(dialog))), content);
	GtkWidget *grid = tg_boxed_list_new();
	gtk_box_pack_start(GTK_BOX(content), grid, FALSE, FALSE, 0);
	gchar *name = g_path_get_basename(info.path);
	GtkWidget *name_label = gtk_label_new(name);
	gtk_label_set_ellipsize(GTK_LABEL(name_label), PANGO_ELLIPSIZE_MIDDLE);
	gtk_label_set_max_width_chars(GTK_LABEL(name_label), 50);
	gtk_widget_set_tooltip_text(name_label, info.path);
	dialog_row(grid, _("File"), name_label);
	g_free(name);

	gchar *text = g_strdup_printf("%g kHz", info.sample_rate / 1000.0);
	dialog_row(grid, _("Sample rate"), gtk_label_new(text));
	g_free(text);

	char duration[32];
	format_duration(duration, sizeof(duration), info.duration);
	dialog_row(grid, _("Duration"), gtk_label_new(duration));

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
		dialog_row(grid, _("Channel"), channel_combo);
	}

	// The watch in the recording: a wrong beat rate gives no results at all
	GtkWidget *heading = tg_heading_new(_("Watch"));
	gtk_widget_set_margin_top(heading, TG_SPACE_MD);
	gtk_box_pack_start(GTK_BOX(content), heading, FALSE, FALSE, 0);
	grid = tg_boxed_list_new();
	gtk_box_pack_start(GTK_BOX(content), grid, FALSE, FALSE, 0);
	struct recording_watch *r = &o->r;
	r->w = w;
	r->updating = 1;
	r->watch = gtk_combo_box_text_new();
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(r->watch), "", _(WATCH_NONE_LABEL));
	gchar **names = list_watches(w);
	for(int i = 0; names[i]; i++)
		gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(r->watch), names[i], names[i]);
	g_strfreev(names);
	const char *current_watch = selected_watch(w);
	if(!current_watch || !gtk_combo_box_set_active_id(GTK_COMBO_BOX(r->watch), current_watch))
		gtk_combo_box_set_active_id(GTK_COMBO_BOX(r->watch), "");
	gtk_widget_set_tooltip_text(r->watch, _("Saved watches (bph and lift angle)"));
	dialog_row(grid, _("Watch"), r->watch);

	r->bph = bph_combo_new();
	bph_combo_show(r->bph, w->bph);
	gtk_widget_set_tooltip_text(r->bph,
		_("The beat rate of the watch in the recording,\n"
		  "or \"guess\" to detect it."));
	dialog_row(grid, _("Beats per hour (bph)"), r->bph);

	r->la = gtk_spin_button_new_with_range(MIN_LA, MAX_LA, 1);
	gtk_entry_set_width_chars(GTK_ENTRY(r->la), 4);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(r->la), w->la);
	dialog_row(grid, _("Lift angle (degrees)"), r->la);
	r->updating = 0;
	g_signal_connect(r->watch, "changed", G_CALLBACK(recording_watch_changed), r);
	g_signal_connect(r->bph, "changed", G_CALLBACK(recording_values_changed), r);
	g_signal_connect(r->la, "value-changed", G_CALLBACK(recording_values_changed), r);

	GtkWidget *cal_spin = gtk_spin_button_new_with_range(MIN_CAL, MAX_CAL, 1);
	gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(cal_spin), FALSE);
	gtk_entry_set_width_chars(GTK_ENTRY(cal_spin), 6);
	g_signal_connect(cal_spin, "output", G_CALLBACK(output_cal), NULL);
	g_signal_connect(cal_spin, "input", G_CALLBACK(input_cal), NULL);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(cal_spin), w->cal);
	dialog_row(grid, _("Calibration (s/d)"), cal_spin);

	GtkWidget *help = tg_help_label_new(
		_("The calibration of the sound card the recording was made with. "
		  "It is used while the recording is the input; the input device keeps its own."));
	gtk_label_set_max_width_chars(GTK_LABEL(help), 50);
	gtk_widget_set_margin_top(help, TG_SPACE_XS);
	gtk_box_pack_start(GTK_BOX(content), help, FALSE, FALSE, 0);

	o->channel_combo = channel_combo;
	o->cal_spin = cal_spin;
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
	if(recording_folder) gtk_file_chooser_set_current_folder(chooser, recording_folder);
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
void file_player_update(struct main_window *w)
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
void make_file_player(struct main_window *w)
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
