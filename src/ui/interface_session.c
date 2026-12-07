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

/* The session: new, open, save, recent files, the project title and the CSV export.
 * See interface_internal.h for what the files of the window share. */

#include "interface_internal.h"

static void session_remember(struct main_window *w, const char *path);

void update_export_item(struct main_window *w)
{
	if(!w->export_item) return;
	struct trend *trend = current_trend(w, NULL);
	int enabled = trend && trend->count > 0;
	if(menu_item_wanted(w->export_item) != enabled)
		set_menu_item_enabled(w, w->export_item, enabled);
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

#define text_set session_text_set

/* The session holds something besides the live display: then new live
 * readings are changes too. Just watching the live display is not. */
static int session_in_use(struct main_window *w)
{
	return session_has_content(&w->project, w->session_path, session_snapshot_count(w));
}

static int live_trend_changed(struct main_window *w)
{
	return session_trend_changed(w->active_panel ? w->active_panel->trend : NULL,
		w->saved_trend_count, w->saved_trend_start_us);
}

int session_is_modified(struct main_window *w)
{
	return w->session_dirty || (session_in_use(w) && live_trend_changed(w));
}

/* The title of the window: program, project, file, and * with unsaved changes */
void session_update_title(struct main_window *w)
{
	if(w->zombie || !w->window) return;
	int dirty = session_is_modified(w);
	w->title_dirty_shown = dirty;
	gchar *title = session_window_title(&w->project, w->session_path, dirty);
	gtk_window_set_title(GTK_WINDOW(w->window), title);
	g_free(title);
	header_update(w);
}

void session_mark_changed(struct main_window *w)
{
	if(w->session_updating) return;
	w->session_dirty = 1;
	session_update_title(w);
}

/* The session now matches its file (or is new and empty) */
void session_mark_saved(struct main_window *w)
{
	const struct trend *t = w->active_panel ? w->active_panel->trend : NULL;
	w->session_dirty = 0;
	w->saved_trend_count = t ? t->count : 0;
	w->saved_trend_start_us = t ? t->start_us : 0;
	session_update_title(w);
}

void session_set_watch_label(struct main_window *w, const char *name)
{
	free(w->project.watch_label);
	w->project.watch_label = name ? strdup(name) : NULL;
	notes_panel_show_watch(w->notes);
}

void session_message(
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

/* The number of the next run: one after the highest in the session, or
 * given in it before (a deleted run's number is not given again) */
int next_run_number(struct main_window *w)
{
	GtkWidget **tabs;
	const struct snapshot **snaps;
	int n = session_tabs(w, &tabs, &snaps);
	int next = session_next_run_number(snaps, n, w->run_number_used);
	g_free(tabs);
	g_free(snaps);
	return next;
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
int session_confirm_discard(struct main_window *w)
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
	tg_mark_response(d, GTK_RESPONSE_ACCEPT, TG_CLASS_SUGGESTED);
	tg_mark_response(d, GTK_RESPONSE_REJECT, TG_CLASS_DESTRUCTIVE);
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

void handle_session_bar_response(GtkInfoBar *bar, gint response, struct main_window *w)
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
void recent_menu_update(struct main_window *w)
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

int session_open(struct main_window *w, const char *path)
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
int session_watch_change_allowed(struct main_window *w, const char *name)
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

void handle_new_session(GtkMenuItem *m, struct main_window *w)
{
	UNUSED(m);
	session_new(w);
}

void handle_save(GtkMenuItem *m, struct main_window *w)
{
	UNUSED(m);
	session_save(w);
}

void handle_save_as(GtkMenuItem *m, struct main_window *w)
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

void export_trend_csv(GtkMenuItem *m, struct main_window *w)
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

void handle_open_session(GtkMenuItem *m, struct main_window *w)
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
