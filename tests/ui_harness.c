/* The program run by the tests of the window, see ui_harness.h */
#include <glib/gstdio.h>

#include "../src/core/audio_buffer.h"
#include "ui_harness.h"

#define WAIT_S 60 // for what takes well under a second; the sanitizers are slow
#define SIGNAL_S 20
#define WATCH_BPH 21600
#define CLOCK_HZ 1000

static char *folder;

/* ---- The dialogs ---- */

struct expected_dialog {
	char *text;
	int response;
	void (*act)(GtkWidget *dialog, void *data);
	void *data;
	char *file;
};

static GQueue expected = G_QUEUE_INIT;
static char *chosen_file; // of the file chooser answered last

static void expect(const char *text, int response, void (*act)(GtkWidget *, void *), void *data,
	const char *file)
{
	struct expected_dialog *e = g_new0(struct expected_dialog, 1);
	e->text = g_strdup(text);
	e->response = response;
	e->act = act;
	e->data = data;
	e->file = g_strdup(file);
	g_queue_push_tail(&expected, e);
}

void ui_expect(const char *text, int response)
{
	expect(text, response, NULL, NULL, NULL);
}

void ui_expect_do(const char *text, int response, void (*act)(GtkWidget *dialog, void *data), void *data)
{
	expect(text, response, act, data, NULL);
}

void ui_expect_file(const char *title, const char *path)
{
	expect(title, GTK_RESPONSE_ACCEPT, NULL, NULL, path);
}

int ui_dialogs_pending(void)
{
	for(GList *l = expected.head; l; l = l->next)
		fprintf(stderr, "dialog that did not come: %s\n",
			((struct expected_dialog *)l->data)->text);
	return (int)g_queue_get_length(&expected);
}

/* The title and, in a message, its two texts */
static char *dialog_text(GtkDialog *dialog)
{
	const char *title = gtk_window_get_title(GTK_WINDOW(dialog));
	char *text = NULL, *secondary = NULL;
	if(GTK_IS_MESSAGE_DIALOG(dialog))
		g_object_get(dialog, "text", &text, "secondary-text", &secondary, NULL);
	char *all = g_strjoin("\n", title ? title : "", text ? text : "", secondary ? secondary : "", NULL);
	g_free(text);
	g_free(secondary);
	return all;
}

/* In place of GTK's: the answer the test prepared, at once */
gint gtk_dialog_run(GtkDialog *dialog)
{
	char *text = dialog_text(dialog);
	struct expected_dialog *e = g_queue_pop_head(&expected);
	if(!e || !strstr(text, e->text)) {
		fprintf(stderr, "dialog: %s\nexpected: %s\n", text, e ? e->text : "none");
		exit(1);
	}
	if(!GTK_IS_FILE_CHOOSER(dialog)) {
		gtk_widget_show(GTK_WIDGET(dialog));
		ui_settle();
	}
	if(e->act) e->act(GTK_WIDGET(dialog), e->data);
	if(e->response != GTK_RESPONSE_DELETE_EVENT) {
		GtkWidget *button = gtk_dialog_get_widget_for_response(dialog, e->response);
		if(!button || !gtk_widget_get_sensitive(button)) {
			fprintf(stderr, "dialog: %s\nthe answer %d is not available\n", text, e->response);
			exit(1);
		}
	}
	g_free(chosen_file);
	chosen_file = e->file;
	int response = e->response;
	g_free(e->text);
	g_free(e);
	g_free(text);
	return response;
}

/* In place of GTK's, which loads the folder in the background before it has a file */
GFile *gtk_file_chooser_get_file(GtkFileChooser *chooser)
{
	UNUSED(chooser);
	return chosen_file ? g_file_new_for_path(chosen_file) : NULL;
}

/* In place of GTK's: the folder would still be loading when the chooser, answered at once, is
 * destroyed, and GTK complains */
gboolean gtk_file_chooser_set_current_folder(GtkFileChooser *chooser, const gchar *path)
{
	UNUSED(chooser);
	return g_file_test(path, G_FILE_TEST_IS_DIR);
}

/* ---- The program ---- */

static void remove_folder(const char *path)
{
	GDir *d = g_dir_open(path, 0, NULL);
	const char *name;
	while(d && (name = g_dir_read_name(d))) {
		char *child = g_build_filename(path, name, NULL);
		if(g_file_test(child, G_FILE_TEST_IS_DIR))
			remove_folder(child);
		else
			g_remove(child);
		g_free(child);
	}
	if(d) g_dir_close(d);
	g_rmdir(path);
}

char *ui_path(const char *name)
{
	return g_build_filename(folder, name, NULL);
}

void ui_init(void)
{
	folder = g_dir_make_tmp("tg-ui-XXXXXX", NULL);
	CHECK(folder);
	g_setenv("XDG_CONFIG_HOME", folder, TRUE);
	g_setenv("XDG_DATA_HOME", folder, TRUE);
	// Not the files of the user, whatever the system
	CHECK(!strcmp(g_get_user_config_dir(), folder));
	CHECK(!strcmp(g_get_user_data_dir(), folder));
	gtk_disable_setlocale(); // as main() does: numbers with a point
}

void ui_finish(void)
{
	remove_folder(folder);
	g_free(folder);
	folder = NULL;
	g_free(chosen_file);
	chosen_file = NULL;
	printf("All passed\n");
}

static void (*current_test)(struct main_window *w);
void (*ui_before_start)(void);

static gboolean too_long(gpointer data)
{
	fprintf(stderr, "the program does not quit: %s\n", (const char *)data);
	exit(1);
	return FALSE;
}

/* The program has started and shows its window: the test, then File > Quit */
static void activated(GApplication *app, const char *name)
{
	struct main_window *w = g_object_get_data(G_OBJECT(app), "main-window");
	CHECK(w && w->window);
	ui_settle();
	current_test(w);
	CHECK_DIALOGS_DONE();
	if(session_is_modified(w))
		ui_expect("Save the changes to the current session?", GTK_RESPONSE_REJECT);
	g_timeout_add_seconds(WAIT_S, too_long, (gpointer)name);
	gtk_menu_item_activate(GTK_MENU_ITEM(ui_menu_item(w, "Quit")));
	CHECK_DIALOGS_DONE();
}

void ui_run_again(const char *name, void (*test)(struct main_window *w))
{
	printf("- %s\n", name);
	fflush(stdout);
	pa_fake_reset();
	// The sound of the previous test would be measured again
	memset(pa_buffers, 0, sizeof(pa_buffers));
	write_pointer = 0;
	timestamp = 0;
	if(ui_before_start) ui_before_start();
	audio_clock_use_live();
	current_test = test;
	GtkApplication *app = interface_application_new();
	// Not handed over to a tg-expert that the user has open
	g_application_set_flags(G_APPLICATION(app), G_APPLICATION_HANDLES_OPEN | G_APPLICATION_NON_UNIQUE);
	g_signal_connect_after(app, "activate", G_CALLBACK(activated), (gpointer)name);
	char *argv[] = {"test", NULL};
	CHECK(g_application_run(G_APPLICATION(app), 1, argv) == 0);
	g_object_unref(app);
	while(g_source_remove_by_user_data((gpointer)name))
		;
	CHECK(!pa_fake.input || !pa_fake.input->open); // the input was closed
}

void ui_run(const char *name, void (*test)(struct main_window *w))
{
	char *settings = ui_path(CONFIG_FILE_NAME);
	g_remove(settings);
	g_free(settings);
	ui_run_again(name, test);
}

/* ---- Time and signal ---- */

void ui_settle(void)
{
	// Bounded: the analysis keeps asking for redraws
	for(int i = 0; i < 500 && gtk_events_pending(); i++)
		gtk_main_iteration_do(FALSE);
}

void ui_wait_for(struct main_window *w, int (*done)(struct main_window *w), const char *what,
	const char *file, int line)
{
	gint64 limit = g_get_monotonic_time() + (gint64)WAIT_S * G_USEC_PER_SEC;
	while(!done(w)) {
		if(g_get_monotonic_time() > limit) {
			fprintf(stderr, "%s, line %d: waited too long for %s\n", file, line, what);
			exit(1);
		}
		if(!gtk_events_pending()) g_usleep(2000);
		gtk_main_iteration_do(FALSE);
	}
	ui_settle();
}

/* Every beat, three short decaying bursts, and a little noise, as in tests/trend_readings.c */
static float *watch_signal(long n, int channels, int rate)
{
	float *x = g_new0(float, n *channels);
	unsigned seed = 12345;
	for(long i = 0; i < n; i++) {
		seed = seed * 1103515245u + 12345u;
		x[i * channels] = 0.002f * (((seed >> 16) & 0x7fff) / 16384.0f - 1);
	}
	const double beat = 3600.0 * rate / WATCH_BPH;
	static const double offsets_ms[3] = {0, 4, 9}, levels[3] = {0.25, 0.6, 1.0};
	for(long b = 0; b * beat < n; b++)
		for(int p = 0; p < 3; p++) {
			long start = lrint(b * beat + offsets_ms[p] * rate / 1000);
			for(long k = 0; k < rate / 500 && start + k < n; k++)
				x[(start + k) * channels] += levels[p] * 0.5 * exp(-k / (rate / 4000.0)) *
					sin(2 * M_PI * 4000.0 * k / rate);
		}
	return x;
}

static int measured(struct main_window *w)
{
	const struct snapshot *s = w->active_snapshot;
	return s->pb && !s->is_old && !s->rate_only && gtk_widget_get_sensitive(w->snapshot_button);
}

void ui_signal(struct main_window *w)
{
	CHECK(pa_fake.input && pa_fake.input->active);
	int rate = (int)pa_fake.input->rate;
	long n = (long)SIGNAL_S * rate;
	float *x = watch_signal(n, pa_fake.input->channels, rate);
	pa_fake_feed(x, (unsigned long)n);
	g_free(x);
	ui_wait(w, measured);
	CHECK(w->active_snapshot->guessed_bph == WATCH_BPH);
	/* The sound just played gives readings too, some of them still to come: a whole cycle
	 * computes all that are due, and they are thrown away */
	lock_computer(w->computer);
	uint64_t cycle = ++w->computer->cycles_requested;
	w->computer->recompute = 1;
	unlock_computer(w->computer);
	CHECK(computer_wait_cycle(w->computer, cycle, WAIT_S * 1000));
	lock_computer(w->computer);
	struct snapshot *s;
	while((s = computer_take_reading(w->computer)))
		snapshot_destroy(s);
	unlock_computer(w->computer);
	trend_reset(w->active_panel->trend);
	session_update_title(w);
	audio_clock_use_file(CLOCK_HZ);
}

void ui_advance(struct main_window *w, int seconds)
{
	audio_clock_advance((uint64_t)seconds * CLOCK_HZ);
	refresh(w);
	ui_settle();
}

void ui_readings(struct main_window *w, int count, double rate, double amp)
{
	for(int i = 0; i < count; i++) {
		audio_clock_advance(TREND_INTERVAL_S * CLOCK_HZ);
		CHECK(w->active_snapshot->pb);
		struct snapshot *s = snapshot_clone(w->active_snapshot);
		// What compute_results() turns into this rate and amplitude
		double sample_rate = s->nominal_sr * (1 + (double)w->cal / (10 * 3600 * 24));
		s->pb->period = 7200 * sample_rate / (WATCH_BPH * (1 + rate / (24 * 3600)));
		s->pb->amp = amp / w->la;
		s->is_old = s->rate_only = 0;
		s->reading_us = audio_clock_us();
		lock_computer(w->computer);
		g_queue_push_tail(&w->computer->readings, s);
		unlock_computer(w->computer);
		refresh(w);
	}
	ui_settle();
}

/* ---- Widgets ---- */

/* The children of a widget, if it can have them, in the order they were added */
static void for_children(GtkWidget *widget, GtkCallback callback, gpointer data)
{
	if(GTK_IS_GRID(widget)) { // it lists the last one added first
		GList *children = gtk_container_get_children(GTK_CONTAINER(widget));
		for(GList *l = g_list_last(children); l; l = l->prev)
			callback(l->data, data);
		g_list_free(children);
	} else if(GTK_IS_CONTAINER(widget))
		gtk_container_forall(GTK_CONTAINER(widget), callback, data);
}

struct search {
	GType type;
	const char *label; // of a button, NULL for any widget
	int left;
	GtkWidget *found;
};

static void search_widget(GtkWidget *widget, gpointer data)
{
	struct search *s = data;
	if(s->found) return;
	if(G_TYPE_CHECK_INSTANCE_TYPE(widget, s->type) &&
		(!s->label || !g_strcmp0(gtk_button_get_label(GTK_BUTTON(widget)), s->label)) &&
		s->left-- == 0) {
		s->found = widget;
		return;
	}
	for_children(widget, search_widget, s);
}

GtkWidget *ui_nth(GtkWidget *root, GType type, int n)
{
	struct search s = {type, NULL, n, NULL};
	search_widget(root, &s);
	return s.found;
}

GtkWidget *ui_button(GtkWidget *root, const char *label)
{
	struct search s = {GTK_TYPE_BUTTON, label, 0, NULL};
	search_widget(root, &s);
	if(!s.found) {
		fprintf(stderr, "no button \"%s\"\n", label);
		exit(1);
	}
	return s.found;
}

void ui_click(GtkWidget *button)
{
	CHECK(button && gtk_widget_is_sensitive(button));
	gtk_button_clicked(GTK_BUTTON(button));
	ui_settle();
}

static GtkWidget *search_menu(GtkWidget *shell, const char *label)
{
	GtkWidget *found = NULL;
	GList *items = gtk_container_get_children(GTK_CONTAINER(shell));
	for(GList *l = items; l && !found; l = l->next) {
		if(!GTK_IS_MENU_ITEM(l->data)) continue;
		GtkWidget *submenu = gtk_menu_item_get_submenu(l->data);
		if(!g_strcmp0(gtk_menu_item_get_label(l->data), label))
			found = l->data;
		else if(submenu)
			found = search_menu(submenu, label);
	}
	g_list_free(items);
	return found;
}

GtkWidget *ui_menu_item(struct main_window *w, const char *label)
{
	GtkWidget *item = search_menu(ui_nth(w->window, GTK_TYPE_MENU_BAR, 0), label);
	if(!item) {
		fprintf(stderr, "no menu entry \"%s\"\n", label);
		exit(1);
	}
	return item;
}

void ui_menu(struct main_window *w, const char *label)
{
	GtkWidget *item = ui_menu_item(w, label);
	if(!gtk_widget_get_sensitive(item)) {
		fprintf(stderr, "menu entry \"%s\" is disabled\n", label);
		exit(1);
	}
	gtk_menu_item_activate(GTK_MENU_ITEM(item));
	ui_settle();
}

GtkWidget *ui_window(const char *title)
{
	GtkWidget *found = NULL;
	GList *windows = gtk_window_list_toplevels();
	for(GList *l = windows; l && !found; l = l->next)
		if(gtk_widget_get_visible(l->data) && !g_strcmp0(gtk_window_get_title(l->data), title))
			found = l->data;
	g_list_free(windows);
	return found;
}

void ui_close_window(GtkWidget *window)
{
	gboolean handled = FALSE;
	g_object_ref(window);
	g_signal_emit_by_name(window, "delete-event", NULL, &handled);
	if(!handled) gtk_widget_destroy(window);
	g_object_unref(window);
	ui_settle();
}

static void add_text(GtkWidget *widget, gpointer data)
{
	if(!gtk_widget_get_visible(widget)) return;
	if(GTK_IS_LABEL(widget))
		g_string_append_printf(data, "%s\n", gtk_label_get_text(GTK_LABEL(widget)));
	else
		for_children(widget, add_text, data);
}

char *ui_text(GtkWidget *root)
{
	GString *s = g_string_new(NULL);
	add_text(root, s);
	return g_string_free(s, FALSE);
}

void ui_check_text(const char *text, const char *part, const char *file, int line)
{
	if(text && strstr(text, part)) return;
	fprintf(stderr, "%s, line %d: \"%s\" is not in:\n%s\n", file, line, part, text ? text : "(nothing)");
	exit(1);
}

void ui_check_shown(GtkWidget *root, const char *part, int shown, const char *file, int line)
{
	if(!root) {
		fprintf(stderr, "%s, line %d: no widget to show \"%s\"\n", file, line, part);
		exit(1);
	}
	char *text = ui_text(root);
	if((strstr(text, part) != NULL) != shown) {
		fprintf(stderr, "%s, line %d: \"%s\" %s in:\n%s\n", file, line, part,
			shown ? "is not" : "is", text);
		exit(1);
	}
	g_free(text);
}

/* ---- Tabs ---- */

int ui_tabs(struct main_window *w)
{
	return gtk_notebook_get_n_pages(GTK_NOTEBOOK(w->notebook));
}

struct output_panel *ui_select_tab(struct main_window *w, int i)
{
	CHECK(i < ui_tabs(w));
	gtk_notebook_set_current_page(GTK_NOTEBOOK(w->notebook), i);
	ui_settle();
	GtkWidget *tab = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), i);
	return g_object_get_data(G_OBJECT(tab), "op-pointer");
}

const char *ui_tab_title(struct main_window *w, int i)
{
	CHECK(i > 0 && i < ui_tabs(w));
	GtkWidget *tab = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), i);
	return gtk_label_get_text(g_object_get_data(G_OBJECT(tab), "tab-label"));
}
