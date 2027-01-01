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
	if(!w->export_action) return;
	struct trend *trend = current_trend(w, NULL);
	int enabled = trend && trend->count > 0;
	if(menu_item_wanted(w->export_action) != enabled)
		set_menu_item_enabled(w, w->export_action, enabled);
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

	if(!f) tg_message(GTK_WINDOW(w->window), GTK_MESSAGE_ERROR, _("Error opening file\n"), NULL);

	return f;
}

/* The file chosen in a save dialog, with the extension added when needed.
 * NULL if unusable. Free with g_free(). The caller asks before replacing it. */
static char *chooser_save_path(
	struct main_window *w, GtkFileChooser *chooser, const char *extension, int force_extension)
{
	GFile *gf = gtk_file_chooser_get_file(chooser);
	if(!gf) {
		tg_message(
			GTK_WINDOW(w->window), GTK_MESSAGE_ERROR, _("Error opening file\n"), NULL);
		return NULL;
	}
	char *filename = g_file_get_path(gf);
	g_object_unref(gf);
	if(!filename) {
		tg_message(
			GTK_WINDOW(w->window), GTK_MESSAGE_ERROR, _("Error opening file\n"), NULL);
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

	return filename;
}

static void add_recent_file(const char *filename)
{
	char *uri = g_filename_to_uri(filename, NULL, NULL);
	if(uri) gtk_recent_manager_add_item(gtk_recent_manager_get_default(), uri);
	g_free(uri);
}

/* The id of the choice of a save dialog; its options are "0", "1"... */
#define CHOICE_ID "choice"

/* What a save dialog asks for */
struct save_request {
	const char *title;
	const char *suggestion;	  // file name, or NULL
	const char *extension;	  // ".tgj"
	const char *choice_label; // a choice in the dialog ("CSV format"), or NULL
	const char **choices;	  // its options, NULL-terminated; the index is passed on
	int choice_default;	  // the option chosen at first
	int force_extension;	  // add the extension whatever the filter
	int session_folder;	  // open in the folder of the session
};

/* A save dialog while it is open, and then the question about replacing */
struct save_choice {
	struct main_window *w;
	char *extension;
	int force_extension;
	int has_choice;	  // the dialog has a choice (CHOICE_ID)
	int choice_value; // its index once chosen, or -1
	char *path;	  // the path chosen
	save_path_done done;
	void *data;
};

static void save_choice_finish(struct save_choice *c, const char *path)
{
	if(c->done) c->done(c->w, path, c->choice_value, c->data);
	g_free(c->extension);
	g_free(c->path);
	g_free(c);
}

static void replace_answered(GtkWidget *dialog, int response, void *data)
{
	UNUSED(dialog);
	struct save_choice *c = data;
	save_choice_finish(c, response == GTK_RESPONSE_OK ? c->path : NULL);
}

static void save_chooser_answered(GtkWidget *dialog, int response, void *data)
{
	struct save_choice *c = data;
	if(response != GTK_RESPONSE_ACCEPT) {
		save_choice_finish(c, NULL);
		return;
	}
	if(c->has_choice) {
		const char *id = gtk_file_chooser_get_choice(GTK_FILE_CHOOSER(dialog), CHOICE_ID);
		c->choice_value = id ? atoi(id) : -1;
	}
	c->path = chooser_save_path(
		c->w, GTK_FILE_CHOOSER(dialog), c->extension, c->force_extension);
	// g_file_test takes UTF-8 names on Windows too (stat() would not)
	if(!c->path || !g_file_test(c->path, G_FILE_TEST_EXISTS)) {
		save_choice_finish(c, c->path);
		return;
	}
	GtkWidget *question = gtk_message_dialog_new(GTK_WINDOW(c->w->window),
		GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_QUESTION,
		GTK_BUTTONS_OK_CANCEL, _("File %s already exists. Do you want to replace it?"),
		c->path);
	tg_dialog_open(question, replace_answered, c, NULL);
}

/* A save dialog: @p done gets the path chosen (with the extension when the
 * filter or force_extension asks for it), after asking before replacing a
 * file; NULL if cancelled. It is called exactly once. */
static void choose_save_path(
	struct main_window *w, const struct save_request *rq, save_path_done done, void *data)
{
	const char *title = rq->title, *suggestion = rq->suggestion, *extension = rq->extension;
	GtkWidget *dialog = gtk_file_chooser_dialog_new(title, GTK_WINDOW(w->window),
		GTK_FILE_CHOOSER_ACTION_SAVE, _("Cancel"), GTK_RESPONSE_CANCEL, _("Save"),
		GTK_RESPONSE_ACCEPT, NULL);
	GtkFileChooser *chooser = GTK_FILE_CHOOSER(dialog);
	if(rq->session_folder && w->session_path) {
		gchar *dir = g_path_get_dirname(w->session_path);
		tg_chooser_set_folder(chooser, dir);
		g_free(dir);
	}
	if(suggestion) gtk_file_chooser_set_current_name(chooser, suggestion);
	chooser_set_filters(chooser, extension);
	if(rq->choices) {
		int n = 0;
		while(rq->choices[n])
			n++;
		char **ids = g_new0(char *, n + 1);
		for(int i = 0; i < n; i++)
			ids[i] = g_strdup_printf("%d", i);
		gtk_file_chooser_add_choice(chooser, CHOICE_ID, rq->choice_label,
			(const char **)ids, rq->choices);
		gtk_file_chooser_set_choice(chooser, CHOICE_ID, ids[rq->choice_default]);
		g_strfreev(ids);
	}
	struct save_choice *c = g_new0(struct save_choice, 1);
	c->w = w;
	c->extension = g_strdup(extension);
	c->force_extension = rq->force_extension;
	c->has_choice = rq->choices != NULL;
	c->choice_value = -1;
	c->done = done;
	c->data = data;
	tg_dialog_open(dialog, save_chooser_answered, c, NULL);
}

void choose_path_for_save(struct main_window *w, const char *title, const char *suggestion,
	const char *extension, save_path_done done, void *data)
{
	struct save_request rq = {title, suggestion, extension, NULL, NULL, 0, 1, 1};
	choose_save_path(w, &rq, done, data);
}

/* ---- The session ----
 *
 * One document: the project metadata (with the watch label), the runs and
 * the snapshots (TG-34). A run is a period of continuous recording, from
 * Record to Stop; Stop turns it into a tab, and Save writes the one in
 * progress as well (with the same number each time). Snapshots keep the
 * moment and do not stop the recording. The program and New session start
 * recording; an opened session is stopped, and Record starts its next run:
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
}

void session_mark_changed(struct main_window *w)
{
	if(w->session_updating) return;
	w->session_dirty = 1;
	session_update_title(w);
}

/* The session now matches its file (or is new and empty): nothing to recover */
void session_mark_saved(struct main_window *w)
{
	const struct trend *t = w->active_panel ? w->active_panel->trend : NULL;
	session_recovery_forget(w);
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
	tg_message(GTK_WINDOW(w->window), type, text, detail);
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

int session_write(struct main_window *w, const char *path)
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

/* A step of the session that ends in a callback (session_done) */
struct session_step {
	struct main_window *w;
	session_done done;
	void *data;
	GDestroyNotify free_data;
};

static struct session_step *step_new(
	struct main_window *w, session_done done, void *data, GDestroyNotify free_data)
{
	struct session_step *st = g_new(struct session_step, 1);
	st->w = w;
	st->done = done;
	st->data = data;
	st->free_data = free_data;
	return st;
}

static void step_finish(struct session_step *st, int ok)
{
	if(st->done) st->done(st->w, ok, st->data);
	if(st->free_data) st->free_data(st->data);
	g_free(st);
}

static void save_as_chosen(struct main_window *w, const char *path, int choice, void *data)
{
	UNUSED(choice);
	step_finish(data, path ? session_save_to(w, path) : 0);
}

/* Save as…: the session in a file chosen now; the step ends when it is
 * saved (ok) or cancelled */
static void session_save_as(struct main_window *w, struct session_step *st)
{
	char *suggestion = session_suggested_name(w);
	choose_path_for_save(w, _("Save session"), suggestion, ".tgj", save_as_chosen, st);
	g_free(suggestion);
}

/* Save: in its file, or as Save as… for a session never saved */
static void session_save(struct main_window *w, struct session_step *st)
{
	if(w->session_path)
		step_finish(st, session_save_to(w, w->session_path));
	else
		session_save_as(w, st);
}

static void discard_answered(GtkWidget *dialog, int response, void *data)
{
	UNUSED(dialog);
	struct session_step *st = data;
	st->w->discard_dialog = NULL;
	if(response == GTK_RESPONSE_REJECT)
		step_finish(st, 1);
	else if(response == GTK_RESPONSE_ACCEPT)
		session_save(st->w, st); // goes on once saved
	else
		step_finish(st, 0);
}

void session_confirm_discard(
	struct main_window *w, session_done done, void *data, GDestroyNotify free_data)
{
	struct session_step *st = step_new(w, done, data, free_data);
	if(!session_is_modified(w)) {
		step_finish(st, 1);
		return;
	}
	// Asked already (e.g. the window closed twice): that question answers
	if(w->discard_dialog) {
		gtk_window_present(GTK_WINDOW(w->discard_dialog));
		step_finish(st, 0);
		return;
	}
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
	w->discard_dialog = d;
	tg_dialog_open(d, discard_answered, st, NULL);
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
		gchar *now = bph ? g_strdup_printf("%d bph", bph) : g_strdup(_("bph auto"));
		gchar *then =
			ref_bph ? g_strdup_printf("%d bph", ref_bph) : g_strdup(_("bph auto"));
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
		tg_remove(tab); // destroyed with its last reference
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
	computer_clear_zero(w->computer);
	trend_reset(w->active_panel->trend);
	trend_start_settling(w->active_panel->trend, w->settling_seconds);
	op_update_settling_status(w->active_panel);
	session_bar_hide(w);
	update_export_item(w);
	tg_queue_draw_tree(w->notebook);
}

static void session_new_now(struct main_window *w, int ok, void *data)
{
	if(ok) {
		session_clear(w);
		session_set_watch_label(w, selected_watch(w));
		run_start_new(w, 1);
		session_mark_saved(w);
	}
	struct session_step *st = data;
	if(st) step_finish(st, ok);
}

/* A new session records at once, as when the program starts. After asking
 * about unsaved changes; @p st (or NULL) ends with ok when it is done. */
static void session_new(struct main_window *w, struct session_step *st)
{
	session_confirm_discard(w, session_new_now, st, NULL);
}

/* ---- File > Open recent (TG-36) ---- */

void open_recent_session(struct main_window *w, const char *path)
{
	if(!g_file_test(path, G_FILE_TEST_IS_REGULAR)) {
		// The session in use stays as it is
		session_message(w, GTK_MESSAGE_ERROR,
			_("The session file cannot be found. It may have been moved, renamed or deleted, or be on a drive that is not connected."),
			path);
	} else
		session_open(w, path, NULL, NULL, NULL); // asks first about unsaved changes
}

void container_clear(GtkWidget *container)
{
	tg_remove_children(container); // destroyed with their last reference
}

/* The entries of File > Open recent, from the settings: the file name,
 * numbered. Each one activates win.open-recent with its path. */
void recent_menu_update(struct main_window *w)
{
	if(!w->recent_model) return;
	g_menu_remove_all(w->recent_model);
	gchar **list = session_recent_read(w->config_file, RECENT_SESSIONS_MAX);
	for(int n = 0; list[n]; n++) {
		gchar *base = g_path_get_basename(list[n]);
		// Numbered, and "_" doubled: a menu label takes "_" for a mnemonic
		gchar **parts = g_strsplit(base, "_", -1);
		gchar *escaped = g_strjoinv("__", parts);
		gchar *label = g_strdup_printf("%d. %s", n + 1, escaped);
		GMenuItem *item = g_menu_item_new(label, NULL);
		g_menu_item_set_action_and_target_value(
			item, "win.open-recent", g_variant_new_string(list[n]));
		g_menu_append_item(w->recent_model, item);
		g_object_unref(item);
		g_free(label);
		g_free(escaped);
		g_strfreev(parts);
		g_free(base);
	}
	// The submenu with its entries, or a greyed entry without any
	if(w->recent_parent) {
		g_menu_remove(w->recent_parent, RECENT_POSITION);
		if(list[0])
			g_menu_insert_submenu(w->recent_parent, RECENT_POSITION, _("Open recent"),
				G_MENU_MODEL(w->recent_model));
		else
			g_menu_insert(w->recent_parent, RECENT_POSITION, _("Open recent"),
				"win.open-recent-none");
	}
	g_strfreev(list);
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

/* What read_file() gives: the measurements of a session and its project */
struct loaded_session {
	struct snapshot **s;
	char **names;
	struct trend **trends;
	uint64_t count;
	struct project_metadata meta;
};

/* Returns nonzero, and tells the user, if the file cannot be read */
static int read_session(struct main_window *w, const char *path, const char *shown_name,
	struct loaded_session *c)
{
	FILE *f = fopen_check((char *)path, "rb", w);
	if(!f) return 1;
	int failed = read_file(f, &c->s, &c->names, &c->trends, &c->count, &c->meta);
	fclose(f);
	if(failed) {
		gchar *text = g_strdup_printf(_("Error reading file: %s"), shown_name);
		tg_message(GTK_WINDOW(w->window), GTK_MESSAGE_ERROR, text, NULL);
		g_free(text);
	}
	return failed;
}

/* Runs without a number (files of 0.11.x before runs) are numbered in order */
static void number_runs(struct snapshot **s, uint64_t count)
{
	int next = 1;
	for(uint64_t i = 0; i < count; i++)
		if(s[i]->saved_state && s[i]->run >= next) next = s[i]->run + 1;
	for(uint64_t i = 0; i < count; i++)
		if(s[i]->saved_state && s[i]->run <= 0) s[i]->run = next++;
}

/* Snapshots of a run without a number (files before "snap") are numbered
 * in the order they were taken, which is their order in the file */
static void number_snapshots(struct snapshot **s, uint64_t count)
{
	for(uint64_t i = 0; i < count; i++) {
		if(s[i]->saved_state || s[i]->run <= 0 || s[i]->snap > 0) continue;
		int max = 0;
		for(uint64_t j = 0; j < count; j++)
			if(!s[j]->saved_state && s[j]->run == s[i]->run && s[j]->snap > max)
				max = s[j]->snap;
		s[i]->snap = max + 1;
	}
}

/* A tab for each measurement. The tabs own them from now on. */
static void add_session_tabs(
	struct main_window *w, const struct loaded_session *c, const char *file_name)
{
	for(uint64_t i = 0; i < c->count; i++) {
		struct snapshot *s = c->s[i];
		// A snapshot without a name or numbers (older files) is named after the file
		int numbered = s->saved_state || (s->run > 0 && s->snap > 0);
		const char *name = c->names[i];
		if(!name && !numbered) name = file_name;
		struct output_panel *op = add_new_tab(s, (char *)name, w);
		// Runs have a Trend; snapshots of older files may have one too, kept
		op->trend = c->trends[i];
		op_update_trend_pages(op);
		tab_keep(op); // measurements in the file are kept
		update_tab_label(op->panel);
		free(c->names[i]);
	}
	free(c->s);
	free(c->names);
	free(c->trends);
	tabs_reorder(w);
}

/* The name of the file without .tgj */
static gchar *session_base_name(const char *path)
{
	gchar *base = g_path_get_basename(path);
	size_t len = strlen(base);
	if(len > 4 && !g_ascii_strcasecmp(".tgj", base + len - 4)) base[len - 4] = 0;
	return base;
}

int session_load(struct main_window *w, const char *path, const char *session_file)
{
	struct loaded_session c;
	gchar *file = g_path_get_basename(session_file ? session_file : path);
	int failed = read_session(w, path, file, &c);
	g_free(file);
	if(failed) return 0;

	session_clear(w);
	w->session_updating++;
	w->project = c.meta; // owned by the session from now on
	notes_panel_show_project(w->notes);
	int have_ref = c.count > 0;
	int ref_bph = have_ref ? c.s[c.count - 1]->bph : 0;
	double ref_la = have_ref ? c.s[c.count - 1]->la : 0;
	number_runs(c.s, c.count);
	number_snapshots(c.s, c.count);
	gchar *base = session_base_name(session_file ? session_file : path);
	add_session_tabs(w, &c, base);
	g_free(base);
	w->session_path = g_strdup(session_file);
	w->session_updating--;
	// An opened session is stopped: Record starts its next run
	w->recording = 0;
	w->run_paused = 0;
	w->run_number = next_run_number(w);
	// Its runs keep their numbers even if they are deleted before Record
	w->run_number_used = w->run_number - 1;
	record_update(w);
	notes_refresh_snapshot(w);
	if(session_file && !strcmp(session_file, path)) { // not a recovered session
		add_recent_file(path);
		session_remember(w, path);
	}
	update_export_item(w);
	session_mark_saved(w);
	session_show_watch_notice(w, have_ref, ref_bph, ref_la);
	return 1;
}

/* What session_open() opens once the unsaved changes are answered */
struct open_request {
	char *path;
	struct session_step *st; // or NULL
};

static void open_request_free(void *data)
{
	struct open_request *r = data;
	g_free(r->path);
	g_free(r);
}

static void open_after_discard(struct main_window *w, int ok, void *data)
{
	struct open_request *r = data;
	if(ok) ok = session_load(w, r->path, r->path);
	if(r->st) step_finish(r->st, ok);
	r->st = NULL;
}

void session_open(struct main_window *w, const char *path, session_done done, void *data,
	GDestroyNotify free_data)
{
	struct open_request *r = g_new(struct open_request, 1);
	r->path = g_strdup(path);
	r->st = step_new(w, done, data, free_data);
	session_confirm_discard(w, open_after_discard, r, open_request_free);
}

/* The question about the watch of a session with measurements, open */
struct watch_question {
	gchar *chosen; // the watch picked, or NULL for none
	struct session_step *st;
};

static void watch_question_free(void *data)
{
	struct watch_question *q = data;
	g_free(q->chosen);
	g_free(q);
}

/* Not allowed: the selector goes back to the watch of the session */
static void watch_change_end(struct main_window *w, struct watch_question *q, int allowed)
{
	if(!allowed) watch_select(w, w->project.watch_label);
	step_finish(q->st, allowed);
	q->st = NULL;
}

static void watch_new_session_done(struct main_window *w, int ok, void *data)
{
	struct watch_question *q = data;
	if(ok) {
		session_set_watch_label(w, q->chosen);
		watch_select(w, q->chosen); // closing the tabs may have restored another one
	}
	watch_change_end(w, q, ok);
}

static void watch_question_answered(GtkWidget *dialog, int response, void *data)
{
	UNUSED(dialog);
	struct watch_question *q = data;
	struct main_window *w = q->st->w;
	if(response == 1) {
		// A new session for the watch: q goes on with it
		struct watch_question *next = g_new(struct watch_question, 1);
		next->chosen = q->chosen;
		next->st = q->st;
		q->chosen = NULL;
		q->st = NULL;
		session_new(w, step_new(w, watch_new_session_done, next, watch_question_free));
		return;
	}
	if(response == 2) {
		session_set_watch_label(w, q->chosen);
		session_mark_changed(w);
	}
	watch_change_end(w, q, response == 2);
}

void session_watch_change(struct main_window *w, const char *name, session_done done,
	void *data, GDestroyNotify free_data)
{
	struct session_step *st = step_new(w, done, data, free_data);
	const char *current = w->project.watch_label;
	if(!g_strcmp0(name, current)) {
		step_finish(st, 1);
		return;
	}
	if(!session_snapshot_count(w) && !w->session_path) {
		session_set_watch_label(w, name); // nothing measured yet
		step_finish(st, 1);
		return;
	}
	struct watch_question *q = g_new(struct watch_question, 1);
	q->chosen = g_strdup(name);
	q->st = st;
	gchar *question = q->chosen
		? g_strdup_printf(_("Use the watch \"%s\" for this session?"), q->chosen)
		: g_strdup(_("Remove the watch from this session?"));
	GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(w->window),
		GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_QUESTION,
		GTK_BUTTONS_NONE, "%s", question);
	gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d), "%s",
		_("The session already has measurements. Start a new session for the other watch, or associate this session with it. The measurements keep their own settings and names."));
	gtk_dialog_add_buttons(GTK_DIALOG(d), _("_Cancel"), GTK_RESPONSE_CANCEL, _("_New session"),
		1, _("_Associate"), 2, NULL);
	gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_CANCEL);
	g_free(question);
	tg_dialog_open(d, watch_question_answered, q, watch_question_free);
}

void handle_new_session(GtkWidget *m, struct main_window *w)
{
	UNUSED(m);
	session_new(w, NULL);
}

void handle_save(GtkWidget *m, struct main_window *w)
{
	UNUSED(m);
	session_save(w, step_new(w, NULL, NULL, NULL));
}

void handle_save_as(GtkWidget *m, struct main_window *w)
{
	UNUSED(m);
	session_save_as(w, step_new(w, NULL, NULL, NULL));
}

static gboolean localized_csv_available(void)
{
	const char *msgid = "Localized CSV (semicolon, decimal comma)";
	return strcmp(_(msgid), msgid) != 0;
}

/* A name that can be part of a file name on any system, or NULL if there is
 * nothing left of it */
static char *file_name_part(const char *name)
{
	if(!name) return NULL;
	char *safe = g_strstrip(g_strdup(name));
	for(char *p = safe; *p; p++)
		if((guchar)*p < 0x20 || strchr("\\/:*?\"<>|", *p)) *p = '_';
	// Windows drops the spaces and the dots at the end
	size_t length = strlen(safe);
	while(length && (safe[length - 1] == ' ' || safe[length - 1] == '.'))
		safe[--length] = '_';
	if(length) return safe;
	g_free(safe);
	return NULL;
}

/* When it is exported, and the watch or the name of the tab */
static char *csv_suggested_name(struct main_window *w)
{
	int page = gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook));
	GtkWidget *tab =
		page >= 0 ? gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), page) : NULL;
	if(!tab) return NULL;

	struct output_panel *op = g_object_get_data(G_OBJECT(tab), "op-pointer");
	GDateTime *now = g_date_time_new_now_local();
	if(!now) return NULL;
	char *timestamp = g_date_time_format(now, "%Y-%m-%d %H-%M");
	g_date_time_unref(now);
	if(!timestamp) return NULL;

	char *safe_name = file_name_part(
		op ? g_object_get_data(G_OBJECT(tab), "tab-name") : selected_watch(w));
	char *suggestion = safe_name ? g_strdup_printf("%s %s.csv", timestamp, safe_name)
				     : g_strconcat(timestamp, ".csv", NULL);
	g_free(safe_name);
	g_free(timestamp);
	return suggestion;
}

static void csv_path_chosen(struct main_window *w, const char *path, int format, void *data);

void export_trend_csv(GtkWidget *m, struct main_window *w)
{
	UNUSED(m);
	struct trend *trend = current_trend(w, NULL);
	if(!trend || !trend->count) return;

	char *suggestion = csv_suggested_name(w);
	if(!suggestion) {
		tg_message(GTK_WINDOW(w->window), GTK_MESSAGE_ERROR,
			_("Could not create the export filename."), NULL);
		return;
	}

	// The format, a choice of the dialog: its index is the CSV_FORMAT_
	gboolean has_localized_format = localized_csv_available();
	const char *formats[] = {_("Portable CSV (comma, decimal point)"),
		has_localized_format ? _("Localized CSV (semicolon, decimal comma)") : NULL, NULL};
	struct save_request rq = {_("Export Trend as CSV"), suggestion, ".csv", _("CSV format"),
		formats, w->csv_format == CSV_FORMAT_LOCALIZED && has_localized_format ? 1 : 0, 1, 0};
	choose_save_path(w, &rq, csv_path_chosen, NULL);
	g_free(suggestion);
}

/* The CSV file chosen: the Trend of the selected tab in the format chosen */
static void csv_path_chosen(struct main_window *w, const char *path, int format, void *data)
{
	UNUSED(data);
	if(format >= 0 && format != w->csv_format) {
		w->csv_format = format;
		save_config(w);
	}
	if(!path) return;
	struct trend *trend = current_trend(w, NULL);
	if(!trend || !trend->count) return;
	FILE *f = fopen_check((char *)path, "wb", w);
	if(!f) return;
	add_recent_file(path);
	gboolean has_localized_format = localized_csv_available();

	char separator, decimal;
	if(format == CSV_FORMAT_PORTABLE) {
		separator = ',';
		decimal = '.';
	} else if(format == CSV_FORMAT_LOCALIZED && has_localized_format) {
		separator = ';';
		decimal = ',';
	} else {
		fclose(f);
		tg_message(GTK_WINDOW(w->window), GTK_MESSAGE_ERROR, _("Invalid CSV format."), NULL);
		return;
	}

	int write_error = write_trend_csv(f, trend, separator, decimal);
	if(fclose(f)) write_error = 1;
	if(write_error) {
		tg_message(GTK_WINDOW(w->window), GTK_MESSAGE_ERROR, _("Error writing file"), NULL);
	}
}

static void open_chooser_answered(GtkWidget *dialog, int response, void *data)
{
	struct main_window *w = data;
	if(response != GTK_RESPONSE_ACCEPT) return;
	char *filename = NULL;
	GFile *gf = gtk_file_chooser_get_file(GTK_FILE_CHOOSER(dialog));
	if(gf) {
		filename = g_file_get_path(gf);
		g_object_unref(gf);
	}
	if(filename) session_open(w, filename, NULL, NULL, NULL);
	g_free(filename);
}

void handle_open_session(GtkWidget *m, struct main_window *w)
{
	UNUSED(m);
	GtkWidget *dialog = gtk_file_chooser_dialog_new(_("Open session"), GTK_WINDOW(w->window),
		GTK_FILE_CHOOSER_ACTION_OPEN, _("Cancel"), GTK_RESPONSE_CANCEL, _("Open"),
		GTK_RESPONSE_ACCEPT, NULL);
	GtkFileChooser *chooser = GTK_FILE_CHOOSER(dialog);

	chooser_set_filters(chooser, ".tgj");

	if(w->session_path) {
		gchar *dir = g_path_get_dirname(w->session_path);
		tg_chooser_set_folder(chooser, dir);
		g_free(dir);
	}

	tg_dialog_open(dialog, open_chooser_answered, w, NULL);
}
