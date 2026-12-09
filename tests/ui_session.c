/* The session, used as a person would (see ui_harness.h): new, save, open, open recent, the
 * files of older versions, the watch of an opened session, the unsaved changes and the CSV. */
#include <glib/gstdio.h>

#include "ui_harness.h"

#define SAVE_CHANGES "Save the changes to the current session?"

/* What a session file holds, read back with the function of the program */
struct contents {
	struct snapshot **s;
	char **names;
	struct trend **trends;
	uint64_t count;
	struct project_metadata meta;
};

static struct contents read_session(const char *path)
{
	struct contents c;
	FILE *f = g_fopen(path, "rb");
	CHECK(f);
	CHECK(!read_file(f, &c.s, &c.names, &c.trends, &c.count, &c.meta));
	fclose(f);
	return c;
}

static void free_contents(struct contents *c)
{
	for(uint64_t i = 0; i < c->count; i++) {
		snapshot_destroy(c->s[i]);
		free(c->names[i]);
		if(c->trends[i]) trend_free(c->trends[i]);
	}
	free(c->s);
	free(c->names);
	free(c->trends);
	project_metadata_free(&c->meta);
}

static void set_project_title(struct main_window *w, const char *title)
{
	free(w->project.title);
	w->project.title = strdup(title);
	session_mark_changed(w);
}

static const char *window_title(struct main_window *w)
{
	return gtk_window_get_title(GTK_WINDOW(w->window));
}

/* The * of the title says the same as the question before closing would */
static int modified(struct main_window *w)
{
	int shown = strchr(window_title(w), '*') != NULL;
	CHECK(shown == session_is_modified(w));
	return shown;
}

static void check_suggestion(GtkWidget *chooser, void *data)
{
	char *name = gtk_file_chooser_get_current_name(GTK_FILE_CHOOSER(chooser));
	CHECK_TEXT(name, data);
	g_free(name);
}

static void save_as(struct main_window *w, const char *path)
{
	ui_expect_file("Save session", path);
	ui_menu(w, "Save as…");
	CHECK_DIALOGS_DONE();
}

static void open_session(struct main_window *w, const char *path)
{
	ui_expect_file("Open session", path);
	ui_menu(w, "Open session…");
	CHECK_DIALOGS_DONE();
}

/* Run 1 in progress, with 10 readings and the snapshot 1.1 */
static void measure(struct main_window *w)
{
	ui_signal(w);
	gtk_combo_box_set_active(GTK_COMBO_BOX(w->snapshot_position_combo), POS_DU);
	ui_readings(w, 10, 4, 280);
	ui_click(w->snapshot_button);
}

/* ---- Save, new and open ---- */

static void test_save(struct main_window *w)
{
	char *one = ui_path("one"), *one_tgj = ui_path("one.tgj"), *two = ui_path("two.tgj");
	ui_signal(w);
	ui_readings(w, 2, 4, 280);
	CHECK(!modified(w)); // only watching the display is nothing to save
	measure(w);
	set_project_title(w, "Service");
	CHECK(modified(w));

	/* Without a file, Save asks for one; cancelled, nothing changes */
	ui_expect_do("Save session", GTK_RESPONSE_CANCEL, check_suggestion, "Service.tgj");
	ui_menu(w, "Save");
	CHECK(!w->session_path && modified(w));
	ui_expect_file("Save session", one); // the extension is added
	ui_menu(w, "Save");
	CHECK_DIALOGS_DONE();
	CHECK_TEXT(w->session_path, "one.tgj");
	CHECK_TEXT(window_title(w), "Service");
	CHECK_TEXT(window_title(w), "one.tgj");
	CHECK(!modified(w));

	struct contents c = read_session(one_tgj);
	CHECK(c.count == 2);
	CHECK(!c.s[0]->saved_state && c.s[0]->run == 1 && c.s[0]->snap == 1 && !c.trends[0]);
	CHECK(c.s[0]->position == POS_DU);
	CHECK(c.s[1]->saved_state && c.s[1]->run == 1 && c.trends[1]->count == 10);
	CHECK(fabs(trend_stats_mean(&c.trends[1]->rate) - 4) < 0.01);
	CHECK_TEXT(c.meta.title, "Service");
	free_contents(&c);

	/* The run goes on: it is saved again in its place, without asking */
	ui_readings(w, 5, 4, 280);
	CHECK(modified(w));
	ui_menu(w, "Save");
	CHECK(!modified(w));
	c = read_session(one_tgj);
	CHECK(c.count == 2 && c.trends[1]->count == 15);
	free_contents(&c);

	/* Another file becomes that of the session; one that exists is not replaced without asking */
	save_as(w, two);
	CHECK_TEXT(w->session_path, "two.tgj");
	set_project_title(w, "Changed");
	ui_expect_file("Save session", one_tgj);
	ui_expect("already exists. Do you want to replace it?", GTK_RESPONSE_CANCEL);
	ui_menu(w, "Save as…");
	CHECK_DIALOGS_DONE();
	CHECK_TEXT(w->session_path, "two.tgj");
	c = read_session(one_tgj);
	CHECK_TEXT(c.meta.title, "Service");
	free_contents(&c);
	ui_expect_file("Save session", one_tgj);
	ui_expect("already exists. Do you want to replace it?", GTK_RESPONSE_OK);
	ui_menu(w, "Save as…");
	c = read_session(one_tgj);
	CHECK_TEXT(c.meta.title, "Changed");
	free_contents(&c);

	/* A folder that is not there: the session stays with its file, and unsaved */
	char *nowhere = ui_path("missing/three.tgj");
	set_project_title(w, "Again");
	ui_expect_file("Save session", nowhere);
	ui_expect("The session could not be saved.", GTK_RESPONSE_CLOSE);
	ui_menu(w, "Save as…");
	CHECK_DIALOGS_DONE();
	CHECK_TEXT(w->session_path, "one.tgj");
	CHECK(modified(w));
	g_free(nowhere);
	g_free(two);
	g_free(one_tgj);
	g_free(one);
}

static void test_new_and_open(struct main_window *w)
{
	char *path = ui_path("first.tgj");
	measure(w);
	set_project_title(w, "First");
	w->run_notes = strdup("Notes of the run");
	ui_click(w->record_button); // run 1 is closed, and run 2 is another measurement
	ui_click(w->record_button);
	ui_readings(w, 3, -2, 270);
	CHECK(w->run_number == 2 && ui_tabs(w) == 3);

	/* New session asks: to stay, or to save first */
	ui_expect(SAVE_CHANGES, GTK_RESPONSE_CANCEL);
	ui_menu(w, "New session");
	CHECK(ui_tabs(w) == 3 && w->run_number == 2);
	ui_expect(SAVE_CHANGES, GTK_RESPONSE_ACCEPT); // it has no file, and none is chosen: stay
	ui_expect("Save session", GTK_RESPONSE_CANCEL);
	ui_menu(w, "New session");
	CHECK_DIALOGS_DONE();
	CHECK(ui_tabs(w) == 3 && modified(w));
	ui_expect(SAVE_CHANGES, GTK_RESPONSE_ACCEPT);
	ui_expect_file("Save session", path);
	ui_menu(w, "New session");
	CHECK_DIALOGS_DONE();
	CHECK(ui_tabs(w) == 1 && !w->session_path && !w->project.title);
	CHECK(w->recording && w->run_number == 1 && w->active_panel->trend->count == 0);
	CHECK(!modified(w));

	/* Open: the session as it was, paused. Its measurements are kept as they are. */
	open_session(w, path);
	CHECK(ui_tabs(w) == 4 && !w->recording && !modified(w));
	CHECK(!strcmp(ui_tab_title(w, 1), "Run 2"));
	CHECK(!strcmp(ui_tab_title(w, 2), "Run 1"));
	CHECK(!strcmp(ui_tab_title(w, 3), "1.1 (DU)"));
	CHECK_TEXT(w->project.title, "First");
	CHECK_SHOWN(w->notebook, "paused");
	struct output_panel *run = ui_select_tab(w, 2);
	CHECK(run->trend->count == 10 && run->trend->pos_rate[POS_DU].n == 10);
	CHECK_TEXT(run->snst->notes, "Notes of the run");
	CHECK(!ui_select_tab(w, 3)->trend);
	CHECK(!gtk_widget_is_sensitive(w->snapshot_position_combo));
	gtk_combo_box_set_active(GTK_COMBO_BOX(w->snapshot_position_combo), POS_CD);
	CHECK(gtk_combo_box_get_active(GTK_COMBO_BOX(w->snapshot_position_combo)) == POS_DU);
	CHECK(!modified(w));

	/* While paused the signal is shown but not recorded; Record starts the next run */
	ui_select_tab(w, 0);
	ui_readings(w, 3, 0, 280);
	CHECK(w->active_panel->trend->count == 0 && !modified(w));
	CHECK(!gtk_widget_get_sensitive(w->snapshot_button));
	ui_click(w->record_button);
	CHECK(w->run_number == 3);
	CHECK_SHOWN(w->notebook, "● Run 3");
	CHECK(!gtk_widget_get_visible(w->session_bar)); // the last run ended just now
	ui_readings(w, 3, 0, 280);
	CHECK(modified(w));

	/* Opening another one asks as well */
	ui_expect_file("Open session", path);
	ui_expect(SAVE_CHANGES, GTK_RESPONSE_CANCEL);
	ui_menu(w, "Open session…");
	CHECK_DIALOGS_DONE();
	CHECK(w->recording && w->active_panel->trend->count == 3);
	ui_expect("Open session", GTK_RESPONSE_CANCEL);
	ui_menu(w, "Open session…");
	CHECK(w->recording);

	/* The numbers of the runs start again in each session */
	ui_expect(SAVE_CHANGES, GTK_RESPONSE_REJECT);
	ui_menu(w, "New session");
	ui_click(w->record_button);
	ui_click(w->record_button);
	CHECK(w->run_number == 2);
	g_free(path);
}

static void test_quit(struct main_window *w)
{
	measure(w);
	ui_expect(SAVE_CHANGES, GTK_RESPONSE_CANCEL);
	ui_menu(w, "Quit");
	CHECK(!w->zombie && ui_tabs(w) == 2);
	gboolean handled = FALSE;
	ui_expect(SAVE_CHANGES, GTK_RESPONSE_CANCEL); // and so does the button of the window
	g_signal_emit_by_name(w->window, "close-request", &handled);
	ui_settle();
	CHECK_DIALOGS_DONE();
	CHECK(handled && !w->zombie);
}

/* ---- Files that cannot be read, and the recent ones ---- */

static void test_open_errors(struct main_window *w)
{
	char *good = ui_path("good.tgj"), *bad = ui_path("bad.tgj"), *none = ui_path("none.tgj");
	measure(w);
	CHECK(!g_menu_model_get_n_items(G_MENU_MODEL(w->recent_model)));
	save_as(w, good);
	CHECK(g_menu_model_get_n_items(G_MENU_MODEL(w->recent_model)));

	/* The session in use stays as it is */
	CHECK(g_file_set_contents(bad, "this is not a session", -1, NULL));
	ui_expect_file("Open session", bad);
	ui_expect("Error reading file: bad.tgj", GTK_RESPONSE_CLOSE);
	ui_menu(w, "Open session…");
	ui_expect_file("Open session", none);
	ui_expect("Error opening file", GTK_RESPONSE_CLOSE);
	ui_menu(w, "Open session…");
	CHECK_DIALOGS_DONE();
	CHECK_TEXT(w->session_path, "good.tgj");
	CHECK(ui_tabs(w) == 2 && w->recording);

	/* Only those that were opened or saved are remembered, the last one first */
	char *other = ui_path("other_name.tgj");
	save_as(w, other);
	char *target = ui_menu_target(w, "1. other_name.tgj"); // the path, for the action
	CHECK_TEXT(target, other);
	g_free(target);
	ui_menu(w, "2. good.tgj");
	CHECK_TEXT(w->session_path, "good.tgj");
	CHECK(!w->recording && ui_tabs(w) == 3);
	ui_menu_enabled(w, "1. good.tgj");

	CHECK(!g_remove(other));
	ui_expect("The session file cannot be found.", GTK_RESPONSE_CLOSE);
	ui_menu(w, "2. other_name.tgj");
	CHECK_DIALOGS_DONE();
	CHECK_TEXT(w->session_path, "good.tgj");
	g_free(other);
	g_free(none);
	g_free(bad);
	g_free(good);
}

/* The program started again */
static void test_recent_again(struct main_window *w)
{
	ui_menu(w, "1. good.tgj");
	CHECK_TEXT(w->session_path, "good.tgj");
	CHECK(ui_tabs(w) == 3);
}

/* Files given to the program by the system */
static void test_open_from_system(struct main_window *w)
{
	char *path = ui_path("given.tgj"), *recording = ui_path("given.wav");
	measure(w);
	save_as(w, path);
	GApplication *app = G_APPLICATION(gtk_window_get_application(GTK_WINDOW(w->window)));
	GFile *files[2] = {g_file_new_for_path(path), g_file_new_for_path(recording)};
	ui_expect("Only the first file was opened", GTK_RESPONSE_CLOSE);
	g_application_open(app, files, 2, "");
	ui_settle();
	CHECK_DIALOGS_DONE();
	CHECK(!w->recording && ui_tabs(w) == 3);
	CHECK(gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook)) == 2);

	/* A recording is an input, which a calibration does not let change */
	ui_select_tab(w, 0);
	ui_menu(w, "Start calibration");
	ui_expect("The recording cannot be opened now.", GTK_RESPONSE_CLOSE);
	g_application_open(app, files + 1, 1, "");
	ui_settle();
	CHECK_DIALOGS_DONE();
	g_object_unref(files[0]);
	g_object_unref(files[1]);
	g_free(recording);
	g_free(path);
}

/* ---- Sessions written here: older versions, other watches ---- */

/* A measurement as the one shown; run and snap as in the file, 0 for none */
static struct snapshot *entry(struct main_window *w, int is_run, int run, int snap)
{
	struct snapshot *s = snapshot_clone(w->active_snapshot);
	s->timestamp = get_timestamp(s->is_light);
	s->saved_state = is_run;
	s->run = run;
	s->snap = snap;
	return s;
}

static void write_session(const char *path, struct snapshot **s, char **names, int count, char *watch)
{
	struct project_metadata meta;
	project_metadata_init(&meta);
	meta.watch_label = watch;
	struct trend **trends = g_new0(struct trend *, count);
	FILE *f = g_fopen(path, "wb");
	CHECK(f);
	CHECK(!write_file(f, s, names, trends, count, &meta));
	CHECK(!fclose(f));
	g_free(trends);
	for(int i = 0; i < count; i++)
		snapshot_destroy(s[i]);
}

static void test_older_files(struct main_window *w)
{
	ui_signal(w);
	struct snapshot *s[] = {
		entry(w, 0, 0, 0), // before the runs
		entry(w, 1, 0, 0), // before the numbers of the runs
		entry(w, 1, 3, 0),
		entry(w, 0, 3, 0), // before the numbers of the snapshots
		entry(w, 0, 3, 0),
	};
	s[2]->wall_time = g_get_real_time() / G_USEC_PER_SEC - 2 * 3600;
	char *names[] = {NULL, "Evening", NULL, NULL, "Crystal off"};
	char *path = ui_path("older.TGJ");
	write_session(path, s, names, 5, NULL);

	open_session(w, path);
	CHECK(ui_tabs(w) == 6 && w->run_number == 5 && !modified(w));
	CHECK(!strcmp(ui_tab_title(w, 1), "Run 4 Evening"));
	CHECK(!strcmp(ui_tab_title(w, 2), "Run 3"));
	CHECK(!strcmp(ui_tab_title(w, 3), "3.2 Crystal off"));
	CHECK(!strcmp(ui_tab_title(w, 4), "3.1"));
	CHECK(!strcmp(ui_tab_title(w, 5), "older")); // after its file

	/* A number of the file is not given again, even if its run is deleted before Record */
	ui_select_tab(w, 1);
	ui_expect("Delete the run \"Run 4 Evening\"?", GTK_RESPONSE_ACCEPT);
	ui_menu(w, "Delete run or snapshot…");
	ui_select_tab(w, 0);

	/* Run 3 ended two hours ago */
	ui_click(w->record_button);
	CHECK(w->run_number == 5 && gtk_widget_get_visible(w->session_bar));
	CHECK_SHOWN(w->session_bar, "The last run ended 2:00:0");
	CHECK_NOT_SHOWN(w->session_bar, "Use this watch");
	gtk_info_bar_response(GTK_INFO_BAR(w->session_bar), GTK_RESPONSE_CLOSE);
	CHECK(!gtk_widget_get_visible(w->session_bar));
	g_free(path);
}

static void test_watch_of_session(struct main_window *w)
{
	ui_signal(w);
	char *path = ui_path("watch.tgj"), *name = NULL;
	struct snapshot *s[] = {entry(w, 1, 1, 0)};
	s[0]->bph = 18000;
	s[0]->la = 49;
	write_session(path, s, &name, 1, "Seiko");

	/* Not saved here: it is said, and nothing is added */
	open_session(w, path);
	CHECK_SHOWN(w->session_bar, "\"Seiko\" of this session is not among the saved watches");
	CHECK(!gtk_widget_get_visible(w->session_bar_use));
	CHECK(!watch_exists(w, "Seiko"));

	/* Saved with other settings */
	set_watch(w, "Seiko", 0, 51);
	watch_populate(w, NULL);
	open_session(w, path);
	CHECK_SHOWN(w->session_bar,
		"has other settings (bph auto, lift angle 51°) than the last measurement of this "
		"session (18000 bph, lift angle 49°)");
	CHECK(!gtk_widget_get_visible(w->session_bar_use));
	CHECK(w->bph == 0 && w->la == DEFAULT_LA);

	/* With the same ones: it is offered, and used only if it is accepted */
	set_watch(w, "Seiko", 18000, 49);
	open_session(w, path);
	CHECK_SHOWN(w->session_bar, "This session was measured with the watch \"Seiko\".");
	CHECK(w->bph == 0 && w->la == DEFAULT_LA && !selected_watch(w));
	ui_select_tab(w, 1);
	gtk_info_bar_response(GTK_INFO_BAR(w->session_bar), GTK_RESPONSE_ACCEPT);
	ui_settle();
	CHECK(w->bph == 18000 && w->la == 49);
	CHECK_TEXT(selected_watch(w), "Seiko");
	CHECK(gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook)) == 0);
	CHECK(!gtk_widget_get_visible(w->session_bar) && !modified(w));
	open_session(w, path); // it is in use: nothing to say
	CHECK(!gtk_widget_get_visible(w->session_bar));
	g_free(path);
}

/* ---- The Trend as CSV ---- */

static int lines(const char *text)
{
	int n = 0;
	for(; (text = strstr(text, "\r\n")); text += 2)
		n++;
	return n;
}

static void test_csv(struct main_window *w)
{
	char *path = ui_path("trend"), *csv = ui_path("trend.csv"), *text = NULL;
	CHECK(!g_action_get_enabled(G_ACTION(w->export_action))); // no readings
	measure(w);
	CHECK(g_action_get_enabled(G_ACTION(w->export_action)));
	ui_expect("Export Trend as CSV", GTK_RESPONSE_CANCEL);
	ui_menu(w, "Export data…");
	CHECK(!g_file_test(csv, G_FILE_TEST_EXISTS));
	ui_expect_file("Export Trend as CSV", path);
	ui_menu(w, "Export data…");
	CHECK(g_file_get_contents(csv, &text, NULL, NULL));
	CHECK(g_str_has_prefix(text, "\xEF\xBB\xBF")); // for the spreadsheets
	CHECK(lines(text) == 11);		       // the header and 10 readings
	CHECK_TEXT(text, "DU");
	g_free(text);

	/* A snapshot has no Trend; a run has its own, and its name is suggested */
	ui_select_tab(w, 1);
	CHECK(!g_action_get_enabled(G_ACTION(w->export_action)));
	ui_select_tab(w, 0);
	ui_readings(w, 2, 4, 280);
	ui_click(w->record_button);
	CHECK(!g_action_get_enabled(G_ACTION(w->export_action)));
	ui_select_tab(w, 1);
	gtk_editable_set_text(GTK_EDITABLE(w->snapshot_name_entry), "before/after: 1.");
	ui_expect_do("Export Trend as CSV", GTK_RESPONSE_CANCEL, check_suggestion, " before_after_ 1_.csv");
	ui_menu(w, "Export data…");
	ui_expect_file("Export Trend as CSV", csv);
	ui_expect("already exists", GTK_RESPONSE_OK);
	ui_menu(w, "Export data…");
	CHECK_DIALOGS_DONE();
	CHECK(g_file_get_contents(csv, &text, NULL, NULL) && lines(text) == 13);
	g_free(text);

	char *nowhere = ui_path("missing/trend.csv");
	ui_expect_file("Export Trend as CSV", nowhere);
	ui_expect("Error opening file", GTK_RESPONSE_CLOSE);
	ui_menu(w, "Export data…");
	CHECK_DIALOGS_DONE();
	g_free(nowhere);
	g_free(csv);
	g_free(path);
}

/* ---- Saved automatically, recovered after an unexpected end ---- */

static gchar *config_path(const char *name)
{
	return g_build_filename(g_get_user_config_dir(), name, NULL);
}

static int config_exists(const char *name)
{
	gchar *path = config_path(name);
	int exists = g_file_test(path, G_FILE_TEST_IS_REGULAR);
	g_free(path);
	return exists;
}

#define RECOVERY "tg-expert-recovery.tgj"
#define RECOVERY_INFO "tg-expert-recovery.ini"

/* The recovery files of an unexpected end, kept aside by test_autosave() */
static void copy_file(const char *from, const char *to)
{
	gchar *contents;
	gsize length;
	CHECK(g_file_get_contents(from, &contents, &length, NULL));
	CHECK(g_file_set_contents(to, contents, length, NULL));
	g_free(contents);
}

static void keep_recovery(int back)
{
	const char *names[] = {RECOVERY, RECOVERY_INFO};
	for(int i = 0; i < 2; i++) {
		gchar *in_config = config_path(names[i]);
		gchar *kept = g_strconcat(ui_path("kept-"), names[i], NULL);
		if(back)
			copy_file(kept, in_config);
		else
			copy_file(in_config, kept);
		g_free(in_config);
		g_free(kept);
	}
}

static void test_autosave(struct main_window *w)
{
	char *path = ui_path("autosaved.tgj");
	ui_signal(w);
	ui_readings(w, 2, 4, 280);
	// Nothing asks to save a run without a file, but its readings are kept
	CHECK(!modified(w) && session_autosave(w) && config_exists(RECOVERY));
	measure(w);
	save_as(w, path);
	CHECK(!config_exists(RECOVERY) && !session_autosave(w)); // saved
	set_project_title(w, "Autosaved");
	CHECK(session_autosave(w) && config_exists(RECOVERY) && config_exists(RECOVERY_INFO));
	CHECK(modified(w)); // the session is not saved by it, nor its file written
	struct contents c = read_session(path);
	CHECK(!c.meta.title);
	free_contents(&c);
	keep_recovery(0); // as an unexpected end would leave them

	/* Saved, there is nothing to recover */
	ui_menu(w, "Save");
	CHECK(!modified(w) && !config_exists(RECOVERY) && !config_exists(RECOVERY_INFO));
	g_free(path);
}

static void test_recover(struct main_window *w)
{
	char *path = ui_path("autosaved.tgj");
	CHECK(ui_tabs(w) == 1 && !modified(w));
	keep_recovery(1);
	w->recovery_pending = 1; // as found at the start

	/* Closed without an answer: kept, and not overwritten meanwhile */
	ui_expect("did not close normally", GTK_RESPONSE_DELETE_EVENT);
	session_recovery_offer(w);
	CHECK_DIALOGS_DONE();
	CHECK(w->recovery_pending && config_exists(RECOVERY));
	measure(w);
	CHECK(!session_autosave(w));

	/* Recovered: the session as it was, with its file and its changes unsaved */
	ui_expect("did not close normally", GTK_RESPONSE_ACCEPT);
	ui_expect(SAVE_CHANGES, GTK_RESPONSE_REJECT); // the measurement just made
	session_recovery_offer(w);
	CHECK_DIALOGS_DONE();
	CHECK(!w->recovery_pending && ui_tabs(w) == 3);
	CHECK_TEXT(w->project.title, "Autosaved");
	CHECK(w->session_path && !strcmp(w->session_path, path) && modified(w));
	CHECK(config_exists(RECOVERY)); // written again at once
	gchar **recent = session_recent_read(w->config_file, RECENT_SESSIONS_MAX);
	for(gchar **r = recent; *r; r++)
		CHECK(!strstr(*r, RECOVERY)); // not a recent session
	g_strfreev(recent);
	ui_menu(w, "Save");
	CHECK(!modified(w) && !config_exists(RECOVERY));
	struct contents c = read_session(path);
	CHECK_TEXT(c.meta.title, "Autosaved");
	free_contents(&c);

	/* Deleted: the session stays as it is */
	keep_recovery(1);
	w->recovery_pending = 1;
	ui_expect("did not close normally", GTK_RESPONSE_REJECT);
	session_recovery_offer(w);
	CHECK(!w->recovery_pending && !config_exists(RECOVERY) && !config_exists(RECOVERY_INFO));
	CHECK(ui_tabs(w) == 3 && !modified(w));
	g_free(path);
}

int main(void)
{
	ui_init();
	ui_run("save", test_save);
	ui_run("new session and open", test_new_and_open);
	ui_run("quit with changes", test_quit);
	ui_run("files that do not open, recent files", test_open_errors);
	ui_run_again("recent files, started again", test_recent_again);
	ui_run("files from the system", test_open_from_system);
	ui_run("files of older versions", test_older_files);
	ui_run("the watch of an opened session", test_watch_of_session);
	ui_run("CSV", test_csv);
	ui_run("saved automatically", test_autosave);
	ui_run_again("recovered after an unexpected end", test_recover);
	ui_finish();
	return 0;
}
