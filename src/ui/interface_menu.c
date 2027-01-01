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

/* The menus, the top bar, the About box and the building of the main window.
 * See interface_internal.h for what the files of the window share. */

#include "interface_internal.h"

#ifdef G_OS_WIN32
#include <windows.h>
#include <shellapi.h>
#endif

/* The menus are a GMenu model whose entries activate actions of the window
 * ("win.save"...): an action disabled greys its entry and its shortcut out.
 * GTK 4 builds its menus the same way. */

void action_set_enabled(GSimpleAction *action, int enabled)
{
	if(action) g_simple_action_set_enabled(action, enabled != 0);
}

/* Actions whose availability depends on the program state (e.g. "Export
 * data" only with Trend readings) remember the wanted state here, so that
 * calibration can lock them and later restore them correctly. */
void set_menu_item_enabled(struct main_window *w, GSimpleAction *action, int enabled)
{
	if(!action) return;
	g_object_set_data(G_OBJECT(action), "enabled-wanted", GINT_TO_POINTER(enabled ? 1 : 2));
	action_set_enabled(action, enabled && !w->calibrate && !w->calibration_stop_pending);
}

int menu_item_wanted(GSimpleAction *action)
{
	return GPOINTER_TO_INT(g_object_get_data(G_OBJECT(action), "enabled-wanted")) != 2;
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

#ifdef G_OS_WIN32
/* The file in the program that opens it, as a double click in Explorer does.
 * GLib would give the viewer a file:// URI, quoted, on its command line, and
 * Edge, often the viewer of PDF files, takes the quotes as part of it and goes
 * to the web for "c/Program%20Files/...". */
static int open_file_windows(const char *path)
{
	wchar_t *wide = (wchar_t *)g_utf8_to_utf16(path, -1, NULL, NULL, NULL);
	if(!wide) return 0;
	HINSTANCE r = ShellExecuteW(NULL, L"open", wide, NULL, NULL, SW_SHOWNORMAL);
	g_free(wide);
	return (INT_PTR)r > 32; // ShellExecute: above 32 is success
}
#endif

/* Open the manual in the PDF viewer, or the releases page if it is not installed.
 * On Windows, the file is opened by the shell (open_file_windows); GLib starts a
 * browser for the releases page through gspawn-win64-helper.exe, which the
 * installer ships next to the executable (packaging/tg-expert_resources). */
static void handle_manual(GtkWidget *m, struct main_window *w)
{
	UNUSED(m);
	gchar *path = find_manual();
#ifdef G_OS_WIN32
	if(path && open_file_windows(path)) {
		g_free(path);
		return;
	}
#endif
	gchar *uri = path ? g_filename_to_uri(path, NULL, NULL) : NULL;
	if(!uri) uri = g_strdup(MANUAL_URL);
	UNUSED(w);
	GError *err = NULL;
	if(!g_app_info_launch_default_for_uri(uri, NULL, &err)) {
		error(_("Could not open the manual (%s): %s"), uri,
			err ? err->message : _("unknown error"));
		g_clear_error(&err);
	}
	g_free(uri);
	g_free(path);
}

/* The measurement bar, under the menu bar, is four groups (recording, watch, audio
 * and position) in a flow box: side by side when the window is wide,
 * wrapping to more rows when it is narrow. */
static GtkWidget *make_bar(struct main_window *w)
{
	GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, TG_SPACE_SM);
	tg_container_add(w->bar_flow, bar);
	return bar;
}

/* A short, dimmed label before a control of the measurement bar */
static void bar_label(GtkWidget *bar, const char *text, const char *tooltip)
{
	GtkWidget *label = tg_add_class(gtk_label_new(text), TG_CLASS_DIM);
	if(tooltip) gtk_widget_set_tooltip_text(label, tooltip);
	gtk_widget_set_margin_start(label, TG_SPACE_SM);
	tg_box_pack(GTK_BOX(bar), label, FALSE, FALSE, 0);
}

/* An entry of the main menu (label with a mnemonic) and its submenu */
static GMenu *menu_add(GMenu *main_menu, const char *label)
{
	GMenu *menu = g_menu_new();
	g_menu_append_submenu(main_menu, label, G_MENU_MODEL(menu));
	g_object_unref(menu); // main_menu holds it
	return menu;
}

/* A part of a menu, between separators */
static GMenu *menu_section(GMenu *menu)
{
	GMenu *section = g_menu_new();
	g_menu_append_section(menu, NULL, G_MENU_MODEL(section));
	g_object_unref(section);
	return section;
}

/* An action of the window, "win.<name>", and its entry in @p menu */
static GSimpleAction *menu_action(struct main_window *w, GMenu *menu, const char *name,
	const char *label, GCallback activate)
{
	GSimpleAction *action = g_simple_action_new(name, NULL);
	if(activate) g_signal_connect(action, "activate", activate, w);
	g_action_map_add_action(G_ACTION_MAP(w->window), G_ACTION(action));
	g_object_unref(action); // the window holds it
	if(menu) {
		gchar *detailed = g_strconcat("win.", name, NULL);
		g_menu_append(menu, label, detailed);
		g_free(detailed);
	}
	return action;
}

static void menu_accel(struct main_window *w, const char *action, const char *accel)
{
	const char *accels[] = {accel, NULL};
	gtk_application_set_accels_for_action(w->app, action, accels);
}

/* The activate handlers of the actions: they call the handlers of the
 * window, which do not depend on how they are reached */
#define MENU_HANDLER(name, call)                                             \
	static void act_##name(GSimpleAction *a, GVariant *v, gpointer data) \
	{                                                                    \
		UNUSED(a);                                                   \
		UNUSED(v);                                                   \
		struct main_window *w = data;                                \
		call;                                                        \
	}

static void handle_delete_range(GtkWidget *item, struct main_window *w);
static void handle_about(GtkWidget *m, struct main_window *w);
MENU_HANDLER(new_session, handle_new_session(NULL, w))
MENU_HANDLER(open, handle_open_session(NULL, w))
MENU_HANDLER(import_recording, open_recording_dialog(w))
MENU_HANDLER(save, handle_save(NULL, w))
MENU_HANDLER(save_as, handle_save_as(NULL, w))
MENU_HANDLER(export_data, export_trend_csv(NULL, w))
MENU_HANDLER(export_report, report_dialog_open(w))
MENU_HANDLER(quit, handle_quit(NULL, w))
MENU_HANDLER(delete_range, handle_delete_range(NULL, w))
MENU_HANDLER(delete_tab, handle_delete(NULL, w))
MENU_HANDLER(combine, handle_combine(NULL, w))
MENU_HANDLER(lift_angle, handle_lift_angle(NULL, w))
MENU_HANDLER(audio_settings, audio_settings_open(w))
MENU_HANDLER(algorithm, algorithm_settings_open(w))
MENU_HANDLER(report_letterhead, report_settings_open(w))
MENU_HANDLER(calibration, handle_calibrate(NULL, w))
MENU_HANDLER(guided, guided_window_open(w))
MENU_HANDLER(reserve, reserve_window_open(w))
MENU_HANDLER(compare, compare_window_open(w))
MENU_HANDLER(positional, positional_window_open(w))
MENU_HANDLER(manual, handle_manual(NULL, w))
MENU_HANDLER(about, handle_about(NULL, w))
MENU_HANDLER(snapshot, snapshot_shortcut(w))
MENU_HANDLER(mark, handle_mark(NULL, w))

/* File > Open recent: the entry carries the path of its session */
static void act_open_recent(GSimpleAction *a, GVariant *path, gpointer data)
{
	UNUSED(a);
	open_recent_session(data, g_variant_get_string(path, NULL));
}

/* Tools > Start calibration, or Stop calibration while calibrating */
void calibration_menu_update(struct main_window *w)
{
	if(!w->cal_section) return;
	const char *label = w->calibrate ? _("Stop calibration") : _("Start calibration");
	gchar *current = NULL;
	if(g_menu_model_get_n_items(G_MENU_MODEL(w->cal_section)) > 0)
		g_menu_model_get_item_attribute(
			G_MENU_MODEL(w->cal_section), 0, G_MENU_ATTRIBUTE_LABEL, "s", &current);
	if(g_strcmp0(current, label)) {
		if(current) g_menu_remove(w->cal_section, 0);
		g_menu_append(w->cal_section, label, "win.calibration");
	}
	g_free(current);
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
	GdkPixbuf *p = NULL;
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

static void handle_about(GtkWidget *m, struct main_window *w)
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
	GdkPixbuf *icon = program_icon(128);
	GdkTexture *logo = icon ? gdk_texture_new_for_pixbuf(icon) : NULL;
	if(icon) g_object_unref(icon);
	// The title after the name and version: GTK changes it, in its own language, when they are set
	gtk_show_about_dialog(GTK_WINDOW(w->window), "program-name", PROGRAM_NAME, "version",
		VERSION, "title", title, logo ? "logo" : "logo-icon-name", logo ? (gpointer)logo : (gpointer)ICON_NAME, "comments", comments, "copyright",
		"\xC2\xA9 2015 Marcello Mamino (tg)\n\xC2\xA9 2026 jefebus (tg-expert)", "website",
		PROJECT_URL, "website-label", _("Source code and releases on GitHub"), NULL);
	if(logo) g_object_unref(logo);
	g_free(title);
	g_free(comments);
}

static struct output_panel *selected_output_panel(struct main_window *w)
{
	if(!w->notebook) return w->active_panel;
	int page = gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook));
	GtkWidget *tab =
		page >= 0 ? gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), page) : NULL;
	struct output_panel *op = tab ? g_object_get_data(G_OBJECT(tab), "op-pointer") : NULL;
	return op ? op : w->active_panel;
}

/* Edit > Delete selected range follows the selection of the Trend shown
 * (called with each refresh of the window) */
void delete_range_update(struct main_window *w)
{
	if(!w->delete_range_action) return;
	struct output_panel *op = selected_output_panel(w);
	int enabled = op && op->trend_delete_button &&
		gtk_widget_get_sensitive(op->trend_delete_button);
	if(menu_item_wanted(w->delete_range_action) != enabled)
		set_menu_item_enabled(w, w->delete_range_action, enabled);
}

void follow_trend_selection(struct main_window *w, struct output_panel *op)
{
	if(op->trend_delete_button)
		g_signal_connect_swapped(op->trend_delete_button, "notify::sensitive",
			G_CALLBACK(delete_range_update), w);
}

static void handle_delete_range(GtkWidget *item, struct main_window *w)
{
	UNUSED(item);
	struct output_panel *op = selected_output_panel(w);
	if(op && op->trend_delete_button && gtk_widget_get_sensitive(op->trend_delete_button))
		tg_button_click(op->trend_delete_button);
}

/* Record / Pause and Stop: the session is recorded in runs (no keyboard
 * shortcut). Pause keeps the run open, Stop ends it */
static void add_run_buttons(struct main_window *w, GtkWidget *bar)
{
	GtkWidget *run_box = tg_add_class(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0), TG_CLASS_LINKED);
	tg_box_pack(GTK_BOX(bar), run_box, FALSE, FALSE, 0);
	w->record_button = gtk_button_new_with_label("");
	tg_box_pack(GTK_BOX(run_box), w->record_button, FALSE, FALSE, 0);
	g_signal_connect(w->record_button, "clicked", G_CALLBACK(handle_record), w);
	w->stop_button = gtk_button_new();
	/* TRANSLATORS: button: end the run being recorded. Short */
	tg_button_set_icon_label(w->stop_button, "media-playback-stop-symbolic", _("Stop"));
	gtk_widget_set_tooltip_text(w->stop_button,
		_("End the run.\n"
		  "It is kept in its own\n"
		  "tab, and Record starts\n"
		  "a new run."));
	tg_box_pack(GTK_BOX(run_box), w->stop_button, FALSE, FALSE, 0);
	g_signal_connect(w->stop_button, "clicked", G_CALLBACK(handle_stop), w);
}

/* Recording group: the buttons used all the time */
static void add_recording_bar(struct main_window *w)
{
	GtkWidget *bar = make_bar(w);
	add_run_buttons(w, bar);

	w->snapshot_button = gtk_button_new();
	tg_button_set_icon_label(w->snapshot_button, "camera-photo-symbolic", _("Take Snapshot"));
	gtk_widget_set_tooltip_text(w->snapshot_button,
		_("Keep the current\n"
		  "measurement in a\n"
		  "new tab.\n"
		  "\n"
		  "Shortcut: Ctrl+Space"));
	tg_box_pack(GTK_BOX(bar), w->snapshot_button, FALSE, FALSE, 0);
	gtk_widget_set_sensitive(w->snapshot_button, FALSE);
	g_signal_connect(w->snapshot_button, "clicked", G_CALLBACK(handle_snapshot), w);

	w->listen_button = gtk_toggle_button_new();
	tg_button_set_icon_label(w->listen_button, "audio-headphones-symbolic", _("Listen LIVE"));
	gtk_widget_set_tooltip_text(w->listen_button,
		_("Listen to the live input through headphones. Speakers can feed back into the microphone."));
	tg_box_pack(GTK_BOX(bar), w->listen_button, FALSE, FALSE, 0);
	g_signal_connect(w->listen_button, "toggled", G_CALLBACK(handle_listen_toggled), w);
}

/* The saved watch selector (populated once bph and lift angle widgets exist),
 * with its save and delete buttons joined to it */
static void add_saved_watches(struct main_window *w, GtkWidget *bar)
{
	GtkWidget *watch_box =
		tg_add_class(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0), TG_CLASS_LINKED);
	tg_box_pack(GTK_BOX(bar), watch_box, FALSE, FALSE, 0);
	w->watch_combo_box = gtk_combo_box_text_new();
	gtk_widget_set_tooltip_text(w->watch_combo_box, _("Saved watches (bph and lift angle)"));
	tg_box_pack(GTK_BOX(watch_box), w->watch_combo_box, FALSE, FALSE, 0);
	w->watch_save_button =
		gtk_button_new_from_icon_name("document-save-symbolic");
	gtk_widget_set_tooltip_text(
		w->watch_save_button, _("Save the current bph and lift angle as a watch"));
	tg_box_pack(GTK_BOX(watch_box), w->watch_save_button, FALSE, FALSE, 0);
	w->watch_delete_button =
		gtk_button_new_from_icon_name("edit-delete-symbolic");
	gtk_widget_set_tooltip_text(w->watch_delete_button, _("Delete the selected watch"));
	tg_box_pack(GTK_BOX(watch_box), w->watch_delete_button, FALSE, FALSE, 0);
}

/* Watch group: the saved watches, the beat rate and the lift angle */
static void add_watch_bar(struct main_window *w)
{
	GtkWidget *bar = make_bar(w);
	add_saved_watches(w, bar);

	// BPH label
	bar_label(bar, "BEAT", _("Beats per hour (bph)"));

	// BPH combo box
	w->bph_combo_box = bph_combo_new();
	tg_box_pack(GTK_BOX(bar), w->bph_combo_box, FALSE, FALSE, 0);
	bph_combo_show(w->bph_combo_box, w->bph);
	g_signal_connect(w->bph_combo_box, "changed", G_CALLBACK(handle_bph_change), w);

	// Lift angle label
	bar_label(bar, "L.A.", _("Lift angle (degrees)"));

	// Lift angle spin button
	w->la_spin_button = gtk_spin_button_new_with_range(MIN_LA, MAX_LA, 1);
	gtk_editable_set_width_chars(GTK_EDITABLE(w->la_spin_button), 3);
	gtk_widget_add_css_class(w->la_spin_button, "compact");
	tg_box_pack(GTK_BOX(bar), w->la_spin_button, FALSE, FALSE, 0);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->la_spin_button), w->la);
	g_signal_connect(w->la_spin_button, "value_changed", G_CALLBACK(handle_la_change), w);

	// Fill the saved watch selector and hook it up
	g_signal_connect(w->watch_combo_box, "changed", G_CALLBACK(handle_watch_change), w);
	g_signal_connect(w->watch_save_button, "clicked", G_CALLBACK(handle_watch_save), w);
	g_signal_connect(w->watch_delete_button, "clicked", G_CALLBACK(handle_watch_delete), w);
	watch_populate(w, NULL);
	watch_restore(w);
}

/* Audio group: the input in use and its calibration */
static void add_audio_bar(struct main_window *w)
{
	GtkWidget *bar = make_bar(w);

	// Audio input in use (device, audio system, rate): opens the audio settings dialog
	w->audio_button = gtk_button_new();
	gtk_button_set_has_frame(GTK_BUTTON(w->audio_button), FALSE);
	w->audio_button_label = gtk_label_new("");
	gtk_label_set_max_width_chars(GTK_LABEL(w->audio_button_label), 40);
	tg_add_class(w->audio_button_label, TG_CLASS_DIM);
	gtk_label_set_ellipsize(GTK_LABEL(w->audio_button_label), PANGO_ELLIPSIZE_END);
	tg_container_add(w->audio_button, w->audio_button_label);
	tg_box_pack(GTK_BOX(bar), w->audio_button, FALSE, FALSE, 0);
	g_signal_connect_swapped(w->audio_button, "clicked", G_CALLBACK(audio_settings_open), w);

	// Calibration label
	bar_label(bar, "cal", NULL);

	// Calibration spin button
	w->cal_spin_button = gtk_spin_button_new_with_range(MIN_CAL, MAX_CAL, 1);
	tg_box_pack(GTK_BOX(bar), w->cal_spin_button, FALSE, FALSE, 0);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->cal_spin_button), w->cal);
	gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(w->cal_spin_button), FALSE);
	gtk_editable_set_width_chars(GTK_EDITABLE(w->cal_spin_button), 5);
	gtk_widget_add_css_class(w->cal_spin_button, "compact");
	g_signal_connect(w->cal_spin_button, "value_changed", G_CALLBACK(handle_cal_change), w);
	g_signal_connect(w->cal_spin_button, "output", G_CALLBACK(output_cal), NULL);
	g_signal_connect(w->cal_spin_button, "input", G_CALLBACK(input_cal), NULL);
}

/* Watch position: on the real-time tab it is used for the next snapshot,
 * on a snapshot tab it edits that snapshot (shown in the tab title, saved with it) */
static void add_position_selector(struct main_window *w, GtkWidget *bar)
{
	w->snapshot_position_combo = gtk_combo_box_text_new();
	int pos;
	for(pos = POS_NONE; pos < POS_COUNT; pos++)
		gtk_combo_box_text_append_text(
			GTK_COMBO_BOX_TEXT(w->snapshot_position_combo), watch_position_label(pos));
	tg_position_combo_add_pictures(w->snapshot_position_combo);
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
	tg_box_pack(GTK_BOX(bar), w->snapshot_position_combo, FALSE, FALSE, 0);
	g_signal_connect(
		w->snapshot_position_combo, "changed", G_CALLBACK(handle_position_change), w);
}

/* The name of the run or snapshot shown */
static void add_snapshot_name(struct main_window *w, GtkWidget *bar)
{
	GtkWidget *name_label = gtk_label_new(_("Current snapshot:"));
	w->snapshot_name_entry = gtk_entry_new();
	w->snapshot_name = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, TG_SPACE_SM);
	tg_box_pack(GTK_BOX(w->snapshot_name), name_label, FALSE, FALSE, 0);
	tg_box_pack(GTK_BOX(w->snapshot_name), w->snapshot_name_entry, FALSE, FALSE, 0);
	// Delete the run or snapshot shown (TG-35), next to its name
	w->delete_button =
		gtk_button_new_from_icon_name("edit-delete-symbolic");
	gtk_widget_set_tooltip_text(w->delete_button,
		_("Delete this run or snapshot from the session.\n"
		  "A run is deleted with its snapshots."));
	tg_box_pack(GTK_BOX(w->snapshot_name), w->delete_button, FALSE, FALSE, 0);
	g_signal_connect(w->delete_button, "clicked", G_CALLBACK(handle_delete), w);
	tg_box_pack(GTK_BOX(bar), w->snapshot_name, FALSE, FALSE, 0);
	g_signal_connect(w->snapshot_name_entry, "changed", G_CALLBACK(handle_name_change), w);
	g_object_set_data(G_OBJECT(w->snapshot_name_entry), "name-label",
		name_label); // "Current run:" on runs
}

/* Position group, with the name of the run or snapshot shown */
static void add_position_bar(struct main_window *w)
{
	GtkWidget *bar = make_bar(w);
	add_position_selector(w, bar);

	// Mark an event on the Trend, beside the position: an adjustment, winding or a note
	w->mark_button = gtk_button_new();
	/* TRANSLATORS: button: add a mark of an event (adjustment, winding) to the Trend. Short */
	tg_button_set_icon_label(w->mark_button, "bookmark-new-symbolic", _("Mark"));
	gtk_widget_set_tooltip_text(w->mark_button,
		_("Mark an event on the\n"
		  "Trend: an adjustment,\n"
		  "winding or a note.\n"
		  "\n"
		  "Shortcut: Ctrl+M"));
	gtk_widget_set_sensitive(w->mark_button, FALSE);
	tg_box_pack(GTK_BOX(bar), w->mark_button, FALSE, FALSE, 0);
	g_signal_connect(w->mark_button, "clicked", G_CALLBACK(handle_mark), w);

	add_snapshot_name(w, bar);
}

/* Measurement bar, under the menu bar: recording (Record/Pause, Stop, Take
 * Snapshot, Listen LIVE); watch, beat and lift angle; audio input and cal;
 * position of the watch (or the name of the run or snapshot shown) */
static void add_measurement_bar(struct main_window *w, GtkWidget *outer)
{
	GtkWidget *top_strip =
		tg_add_class(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0), TG_CLASS_MEASURE_BAR);
	tg_box_pack(GTK_BOX(outer), top_strip, FALSE, FALSE, 0);

	w->bar_flow = gtk_flow_box_new();
	gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(w->bar_flow), GTK_SELECTION_NONE);
	gtk_flow_box_set_homogeneous(GTK_FLOW_BOX(w->bar_flow), FALSE);
	gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(w->bar_flow), TG_SPACE_XL);
	gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(w->bar_flow), TG_SPACE_SM);
	tg_box_pack(GTK_BOX(top_strip), w->bar_flow, TRUE, TRUE, 0);

	add_recording_bar(w);
	add_watch_bar(w);
	add_audio_bar(w);
	add_position_bar(w);
}

/* The last sessions opened or saved (TG-36), the newest first; without
 * any, a greyed entry (an action never enabled) instead of the submenu */
static void add_recent_menu(struct main_window *w, GMenu *section)
{
	w->recent_model = g_menu_new(); // w holds it
	w->recent_parent = section;
	menu_action(w, section, "open-recent-none", _("Open recent"), NULL);
	action_set_enabled(
		G_SIMPLE_ACTION(g_action_map_lookup_action(G_ACTION_MAP(w->window), "open-recent-none")),
		FALSE);
	w->recent_action = g_simple_action_new("open-recent", G_VARIANT_TYPE_STRING);
	g_signal_connect(w->recent_action, "activate", G_CALLBACK(act_open_recent), w);
	g_action_map_add_action(G_ACTION_MAP(w->window), G_ACTION(w->recent_action));
	g_object_unref(w->recent_action);
	recent_menu_update(w);
}

/* File: the session (one document with the project, the runs and the
 * snapshots), importing recordings, data export and Quit */
static void fill_file_menu(struct main_window *w, GMenu *file_menu)
{
	GMenu *section = menu_section(file_menu);
	w->new_session_action = menu_action(
		w, section, "new-session", _("New session"), G_CALLBACK(act_new_session));
	menu_accel(w, "win.new-session", "<Control>n");
	w->open_action =
		menu_action(w, section, "open", _("Open session…"), G_CALLBACK(act_open));
	menu_accel(w, "win.open", "<Control>o");
	add_recent_menu(w, section);
	// A WAV or FLAC recording as the audio input (TG-07)
	w->open_recording_action = menu_action(w, section, "import-recording",
		_("Import recording…"), G_CALLBACK(act_import_recording));

	section = menu_section(file_menu);
	w->save_action = menu_action(w, section, "save", _("Save"), G_CALLBACK(act_save));
	menu_accel(w, "win.save", "<Control>s");
	w->save_as_action =
		menu_action(w, section, "save-as", _("Save as…"), G_CALLBACK(act_save_as));
	menu_accel(w, "win.save-as", "<Control><Shift>s");

	// The Trend of the selected tab, as CSV (TG-02), and the session report (TG-16)
	section = menu_section(file_menu);
	w->export_action = menu_action(
		w, section, "export-data", _("Export data…"), G_CALLBACK(act_export_data));
	menu_accel(w, "win.export-data", "<Control>e");
	set_menu_item_enabled(w, w->export_action, FALSE);
	w->report_action = menu_action(w, section, "export-report", _("Export report…"),
		G_CALLBACK(act_export_report));
	menu_accel(w, "win.export-report", "<Control>p");

	section = menu_section(file_menu);
	menu_action(w, section, "quit", _("Quit"), G_CALLBACK(act_quit));
	menu_accel(w, "win.quit", "<Control>q");
}

/* Edit: changes to the selected Trend or saved measurements. Delete run or
 * snapshot has no shortcut: Delete keys belong to the text entries. */
static void fill_edit_menu(struct main_window *w, GMenu *edit_menu)
{
	GMenu *section = menu_section(edit_menu);
	// A mark of an event on the Trend of the run being recorded, from any tab
	w->mark_action =
		menu_action(w, section, "mark", _("Mark an event…"), G_CALLBACK(act_mark));
	menu_accel(w, "win.mark", "<Control>m");
	set_menu_item_enabled(w, w->mark_action, FALSE);
	w->delete_range_action = menu_action(w, section, "delete-range",
		_("Delete selected range"), G_CALLBACK(act_delete_range));
	set_menu_item_enabled(w, w->delete_range_action, FALSE);
	w->delete_action = menu_action(w, section, "delete", _("Delete run or snapshot…"),
		G_CALLBACK(act_delete_tab));
	set_menu_item_enabled(w, w->delete_action, FALSE);
	// Two closed runs joined into one: a position measured again completes the rest
	w->combine_action = menu_action(
		w, section, "combine", _("Combine runs…"), G_CALLBACK(act_combine));
	set_menu_item_enabled(w, w->combine_action, FALSE);
	// A run or snapshot measured with the wrong watch: its watch and lift angle
	// corrected, its amplitudes rescaled
	section = menu_section(edit_menu);
	w->lift_angle_action = menu_action(w, section, "lift-angle",
		_("Correct watch or lift angle…"), G_CALLBACK(act_lift_angle));
	set_menu_item_enabled(w, w->lift_angle_action, FALSE);
}

/* View: show or hide the project and notes panel (a check entry: the
 * action has a state). Returns that action. */
static GSimpleAction *fill_view_menu(struct main_window *w, GMenu *view_menu)
{
	GSimpleAction *notes_action =
		g_simple_action_new_stateful("notes-panel", NULL, g_variant_new_boolean(FALSE));
	g_action_map_add_action(G_ACTION_MAP(w->window), G_ACTION(notes_action));
	g_object_unref(notes_action);
	g_menu_append(view_menu, _("Project and notes panel"), "win.notes-panel");
	return notes_action;
}

/* Settings: audio system, input device and rate; algorithm parameters; the
 * workshop's letterhead for the PDF report */
static void fill_settings_menu(struct main_window *w, GMenu *settings_menu)
{
	menu_action(w, settings_menu, "audio-settings", _("Audio settings…"),
		G_CALLBACK(act_audio_settings));
	w->algorithm_action = menu_action(w, settings_menu, "algorithm",
		_("Algorithm configuration…"), G_CALLBACK(act_algorithm));
	/* TRANSLATORS: Settings menu: the workshop's logo, company, address...
	 * for the PDF report */
	menu_action(w, settings_menu, "report-letterhead", _("Report letterhead…"),
		G_CALLBACK(act_report_letterhead));
}

/* Tools: Start / Stop calibration (the label follows the state), a preset
 * sequence of positions measured in one run (TG-11), and the positions of
 * the selected Trend against the COSC criteria (TG-43) */
static void fill_tools_menu(struct main_window *w, GMenu *tools_menu)
{
	w->cal_section = menu_section(tools_menu);
	w->cal_action = menu_action(w, NULL, "calibration", NULL, G_CALLBACK(act_calibration));
	calibration_menu_update(w);
	GMenu *section = menu_section(tools_menu);
	w->guided_action = menu_action(
		w, section, "guided", _("Guided measurement…"), G_CALLBACK(act_guided));
	// The watch recorded from fully wound until it stops
	w->reserve_action = menu_action(
		w, section, "reserve", _("Power reserve test…"), G_CALLBACK(act_reserve));
	menu_action(w, section, "positional", _("Positional evaluation…"),
		G_CALLBACK(act_positional));
	// Two runs side by side, before and after
	menu_action(w, section, "compare", _("Compare runs…"), G_CALLBACK(act_compare));
}

/* Help: user manual and About */
static void fill_help_menu(struct main_window *w, GMenu *help_menu)
{
	GMenu *section = menu_section(help_menu);
	menu_action(w, section, "manual", _("User manual"), G_CALLBACK(act_manual));
	menu_accel(w, "win.manual", "F1");
	section = menu_section(help_menu);
	menu_action(w, section, "about", _("About tg-expert"), G_CALLBACK(act_about));
}

/* The menu bar along the top edge (F10 and Alt+letter open its menus).
 * Keyboard shortcuts are those of the actions, shown next to the entries; they
 * only work while the action is enabled, so the calibration locks apply to
 * them too. Returns the action that shows the notes panel. */
static GSimpleAction *add_menu_bar(struct main_window *w, GtkWidget *outer)
{
	GMenu *main_menu = g_menu_new();
	GMenu *file_menu = menu_add(main_menu, _("_File"));
	GMenu *edit_menu = menu_add(main_menu, _("_Edit"));
	GMenu *view_menu = menu_add(main_menu, _("_View"));
	GMenu *settings_menu = menu_add(main_menu, _("_Settings"));
	GMenu *tools_menu = menu_add(main_menu, _("_Tools"));
	GMenu *help_menu = menu_add(main_menu, _("_Help"));
	fill_file_menu(w, file_menu);
	fill_edit_menu(w, edit_menu);
	GSimpleAction *notes_action = fill_view_menu(w, view_menu);
	fill_settings_menu(w, settings_menu);
	fill_tools_menu(w, tools_menu);
	fill_help_menu(w, help_menu);

	// Ctrl+Space takes a snapshot (no menu entry: the button is in the measurement bar)
	menu_action(w, NULL, "snapshot", NULL, G_CALLBACK(act_snapshot));
	menu_accel(w, "win.snapshot", "<Control>space");

	// GTK 4: gtk_popover_menu_bar_new_from_model() with the same model
	GtkWidget *menu_bar = gtk_popover_menu_bar_new_from_model(G_MENU_MODEL(main_menu));
	g_object_unref(main_menu);
	gtk_box_prepend(GTK_BOX(outer), menu_bar);
	return notes_action;
}

/* Notice about the watch of an opened session, hidden until then */
static void add_session_bar(struct main_window *w, GtkWidget *vbox)
{
	w->session_bar = gtk_info_bar_new();
	gtk_info_bar_set_show_close_button(GTK_INFO_BAR(w->session_bar), TRUE);
	w->session_bar_label = gtk_label_new("");
	gtk_label_set_wrap(GTK_LABEL(w->session_bar_label), TRUE);
	gtk_label_set_xalign(GTK_LABEL(w->session_bar_label), 0);
	gtk_info_bar_add_child(GTK_INFO_BAR(w->session_bar), w->session_bar_label);
	gtk_widget_show(w->session_bar_label);
	w->session_bar_use = gtk_info_bar_add_button(
		GTK_INFO_BAR(w->session_bar), _("Use this watch"), GTK_RESPONSE_ACCEPT);
	gtk_widget_set_tooltip_text(w->session_bar_use,
		_("Selects the watch and applies its bph and lift angle to new measurements."));
	g_signal_connect(w->session_bar, "response", G_CALLBACK(handle_session_bar_response), w);
	tg_keep_hidden(w->session_bar);
	tg_box_pack(GTK_BOX(vbox), w->session_bar, FALSE, FALSE, 0);
}

/* The tabs, and the project and notes panel floating over their right
 * part: it covers them only partly and does not change their layout */
static void add_tabs(struct main_window *w, GtkWidget *vbox, GSimpleAction *notes_action)
{
	GtkWidget *overlay = gtk_overlay_new();
	tg_box_pack(GTK_BOX(vbox), overlay, TRUE, TRUE, 0);
	w->notebook = gtk_notebook_new();
	tg_container_add(overlay, w->notebook);
	w->notes = notes_panel_new(w);
	gtk_overlay_add_overlay(GTK_OVERLAY(overlay), notes_panel_widget(w->notes));
	notes_panel_attach_toggle(w->notes, notes_action);
	gtk_notebook_set_scrollable(GTK_NOTEBOOK(w->notebook), TRUE);
	gtk_notebook_set_show_tabs(GTK_NOTEBOOK(w->notebook), FALSE);
	gtk_notebook_set_show_border(GTK_NOTEBOOK(w->notebook), FALSE);
	g_signal_connect(w->notebook, "page-removed", G_CALLBACK(handle_tab_closed), w);
	g_signal_connect_after(w->notebook, "switch-page", G_CALLBACK(handle_tab_changed), w);

	// The main tab
	GtkWidget *tab_label = make_tab_label(NULL, NULL);
	// Its title shows whether a run is being recorded
	w->live_tab_label = gtk_widget_get_first_child(tab_label);
	gtk_notebook_append_page(GTK_NOTEBOOK(w->notebook), w->active_panel->panel, tab_label);
}

/* Set up the main window and populate with widgets */
void init_main_window(struct main_window *w)
{
	ui_style_init();
	w->window = gtk_application_window_new(w->app);

	gtk_widget_set_size_request(w->window, 950, 700);

	g_signal_connect(w->window, "close-request", G_CALLBACK(delete_event), w);

	gtk_window_set_title(GTK_WINDOW(w->window), PROGRAM_NAME " " VERSION);
	gtk_window_set_icon_name(GTK_WINDOW(w->window), ICON_NAME);

	GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	tg_container_add(w->window, outer);

	add_measurement_bar(w, outer);

	// The rest of the window keeps a margin
	GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, TG_SPACE_MD);
	tg_set_margin(vbox, TG_SPACE_MD);
	tg_box_pack(GTK_BOX(outer), vbox, TRUE, TRUE, 0);

	make_file_player(w);
	GSimpleAction *notes_action = add_menu_bar(w, outer);
	add_session_bar(w, vbox);
	add_tabs(w, vbox, notes_action);

	tg_show_all(w->window);
	// Once shown: the Wayland server of WSL ends a program whose window starts maximized
	gtk_window_maximize(GTK_WINDOW(w->window));
	gtk_widget_hide(w->snapshot_name);
	file_player_update(w);
	notes_panel_set_visible(w->notes, notes_panel_remembered_visible(w));
	gtk_window_set_focus(GTK_WINDOW(w->window), NULL);

	// A new, empty session for the watch selected at startup, recording run 1
	session_set_watch_label(w, selected_watch(w));
	record_update(w);
	session_mark_saved(w);
}
