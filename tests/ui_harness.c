/* The program run by the tests of the window, see ui_harness.h */
#include <glib/gstdio.h>

#include "../src/core/audio_buffer.h"
#include "../src/ui/input_volume.h"
#include "ui_harness.h"

double ui_input_volume = 0.5;
static int volume_open;

static int fake_volume_open(const char *name, int is_default)
{
	volume_open = ui_input_volume >= 0 && (is_default || input_volume_name_matches(name, "Fake mic"));
	return !volume_open;
}

static int fake_volume_get(double *v)
{
	if(!volume_open || ui_input_volume < 0) return 1;
	*v = ui_input_volume;
	return 0;
}

static int fake_volume_set(double v)
{
	if(!volume_open) return 1;
	ui_input_volume = v;
	return 0;
}

static void fake_volume_close(void)
{
	volume_open = 0;
}

static const struct input_volume_backend fake_volume = {
	"Test", fake_volume_open, fake_volume_get, fake_volume_set, fake_volume_close};

#define WAIT_S 60 // for what takes well under a second; the sanitizers are slow
#define SIGNAL_S 20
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

/* The answer the test prepared, at once, as gtk_dialog_run() gave it in GTK 3: in place of
 * showing the dialog, tg_dialog_open() calls this (src/ui/ui_dialog.h) */
static void answer(GtkWidget *dialog)
{
	char *text = dialog_text(GTK_DIALOG(dialog));
	struct expected_dialog *e = g_queue_pop_head(&expected);
	if(!e || !strstr(text, e->text)) {
		fprintf(stderr, "dialog: %s\nexpected: %s\n", text, e ? e->text : "none");
		exit(1);
	}
	// Shown, for act(), but a file chooser: it would load its folder in the background
	if(!GTK_IS_FILE_CHOOSER(dialog)) {
		gtk_window_present(GTK_WINDOW(dialog));
		ui_settle();
	}
	if(e->act) e->act(dialog, e->data);
	// A file chooser enables its button once a file is chosen, which the harness does not do
	if(e->response != GTK_RESPONSE_DELETE_EVENT && !GTK_IS_FILE_CHOOSER(dialog)) {
		GtkWidget *button = gtk_dialog_get_widget_for_response(GTK_DIALOG(dialog), e->response);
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
	tg_dialog_answer(dialog, response);
}

/* In place of GTK's, which loads the folder in the background before it has a file */
GFile *gtk_file_chooser_get_file(GtkFileChooser *chooser)
{
	UNUSED(chooser);
	return chosen_file ? g_file_new_for_path(chosen_file) : NULL;
}

/* In place of GTK's: the folder would still be loading when the chooser, answered at once, is
 * destroyed, and GTK complains */
gboolean gtk_file_chooser_set_current_folder(GtkFileChooser *chooser, GFile *file, GError **error)
{
	UNUSED(chooser);
	UNUSED(error);
	char *path = g_file_get_path(file);
	gboolean is_dir = path && g_file_test(path, G_FILE_TEST_IS_DIR);
	g_free(path);
	return is_dir;
}

char *ui_shown_uri;
int ui_show_uri_fails;

/* In place of GIO's, which would start a browser or a PDF viewer */
gboolean g_app_info_launch_default_for_uri(const char *uri, GAppLaunchContext *context, GError **error)
{
	UNUSED(context);
	g_free(ui_shown_uri);
	ui_shown_uri = g_strdup(uri);
	if(!ui_show_uri_fails) return TRUE;
	g_set_error(error, G_IO_ERROR, G_IO_ERROR_FAILED, "no viewer");
	return FALSE;
}

#ifdef G_OS_WIN32
/* The headers declare these functions as dllimport: the program calls them through the pointers
 * __imp_*, not by name. Without these, the linker takes the pointers from the library, together
 * with a second definition of each function. */
#define REPLACE_IMPORT(F)                      \
	extern __typeof__(F) *const __imp_##F; \
	__typeof__(F) *const __imp_##F = F
REPLACE_IMPORT(gtk_file_chooser_get_file);
REPLACE_IMPORT(gtk_file_chooser_set_current_folder);
REPLACE_IMPORT(g_app_info_launch_default_for_uri);
#endif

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
	// A wrong call to GTK is a failure too
	g_log_set_always_fatal(G_LOG_FATAL_MASK | G_LOG_LEVEL_CRITICAL);
	gtk_disable_setlocale(); // as main() does: numbers with a point
	tg_dialog_opened = answer;
	// Never the input volume of the computer the tests run on
	input_volume_use_backend(&fake_volume);
}

void ui_finish(void)
{
	remove_folder(folder);
	g_free(folder);
	folder = NULL;
	g_free(chosen_file);
	chosen_file = NULL;
	g_free(ui_shown_uri);
	ui_shown_uri = NULL;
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
		ui_expect(_("Save the changes to the current session?"), GTK_RESPONSE_REJECT);
	g_timeout_add_seconds(WAIT_S, too_long, (gpointer)name);
	// The question about the changes comes from the main loop: checked when it has ended
	ui_menu_activate(w, _("Quit"));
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
	CHECK_DIALOGS_DONE();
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
	for(int i = 0; i < 500 && g_main_context_pending(NULL); i++)
		g_main_context_iteration(NULL, FALSE);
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
		if(!g_main_context_pending(NULL)) g_usleep(2000);
		g_main_context_iteration(NULL, FALSE);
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
	const double beat = 3600.0 * rate / ui_watch.bph;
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

struct ui_watch ui_watch = {21600, watch_signal};

static int measured(struct main_window *w)
{
	const struct snapshot *s = w->active_snapshot;
	return s->pb && !s->is_old && !s->rate_only && gtk_widget_get_sensitive(w->snapshot_button);
}

/* A whole cycle of the analysis, started now */
static void analyse(struct main_window *w)
{
	lock_computer(w->computer);
	uint64_t cycle = ++w->computer->cycles_requested;
	w->computer->recompute = 1;
	unlock_computer(w->computer);
	CHECK(computer_wait_cycle(w->computer, cycle, WAIT_S * 1000));
}

void ui_cycle(struct main_window *w)
{
	analyse(w);
	refresh(w);
	ui_settle();
}

void ui_play(struct main_window *w, int seconds)
{
	int rate = (int)pa_fake.input->rate;
	for(int i = 0; i < seconds; i++) {
		// The default watch has whole beats in a second: they follow on
		float *x = ui_watch.sound(rate, pa_fake.input->channels, rate);
		pa_fake_feed(x, (unsigned long)rate);
		g_free(x);
		ui_cycle(w);
	}
}

static void put(FILE *f, unsigned v, int bytes)
{
	for(int i = 0; i < bytes; i++)
		fputc((int)(v >> 8 * i & 0xff), f);
}

void ui_write_recording(const char *path, int seconds, int channels)
{
	const int rate = 44100;
	long n = (long)seconds * rate;
	unsigned size = (unsigned)(2 * n * channels);
	float *x = ui_watch.sound(n, channels, rate);
	FILE *f = g_fopen(path, "wb");
	CHECK(f);
	fwrite("RIFF", 1, 4, f);
	put(f, 36 + size, 4);
	fwrite("WAVEfmt ", 1, 8, f);
	put(f, 16, 4);
	put(f, 1, 2); // PCM
	put(f, (unsigned)channels, 2);
	put(f, (unsigned)rate, 4);
	put(f, (unsigned)(2 * rate * channels), 4);
	put(f, (unsigned)(2 * channels), 2);
	put(f, 16, 2);
	fwrite("data", 1, 4, f);
	put(f, size, 4);
	for(long i = 0; i < n * channels; i++)
		put(f, (unsigned)lrint(CLAMP(x[i], -1, 1) * 32767), 2);
	CHECK(!fclose(f));
	g_free(x);
}

void ui_signal(struct main_window *w)
{
	CHECK(pa_fake.input && pa_fake.input->active);
	int rate = (int)pa_fake.input->rate;
	long n = (long)SIGNAL_S * rate;
	float *x = ui_watch.sound(n, pa_fake.input->channels, rate);
	pa_fake_feed(x, (unsigned long)n);
	g_free(x);
	ui_wait(w, measured);
	CHECK(w->active_snapshot->guessed_bph == ui_watch.bph);
	/* The sound just played gives readings too, some of them still to come: a whole cycle
	 * computes all that are due, and they are thrown away */
	analyse(w);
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
		s->pb->period = 7200 * sample_rate / (ui_watch.bph * (1 + rate / (24 * 3600)));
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

struct search {
	GType type;
	const char *label; // of a button, NULL for any widget
	int left;
	GtkWidget *found;
};

/* The text of a button: its label, or the label inside it (an icon and a label) */
const char *ui_button_text(GtkWidget *widget)
{
	const char *text = NULL;
	if(GTK_IS_CHECK_BUTTON(widget))
		text = gtk_check_button_get_label(GTK_CHECK_BUTTON(widget));
	else if(GTK_IS_BUTTON(widget))
		text = gtk_button_get_label(GTK_BUTTON(widget));
	if(text) return text;
	GtkWidget *label = ui_nth(widget, GTK_TYPE_LABEL, 0);
	// A button with an icon only: what its tooltip says it does
	return label ? gtk_label_get_label(GTK_LABEL(label)) : gtk_widget_get_tooltip_text(widget);
}

static void search_widget(GtkWidget *widget, struct search *s)
{
	if(s->found) return;
	int type = G_TYPE_CHECK_INSTANCE_TYPE(widget, s->type) ||
		(s->label && GTK_IS_CHECK_BUTTON(widget)); // buttons and check buttons
	if(type && (!s->label || !g_strcmp0(ui_button_text(widget), s->label)) && s->left-- == 0) {
		s->found = widget;
		return;
	}
	for(GtkWidget *c = gtk_widget_get_first_child(widget); c && !s->found;
		c = gtk_widget_get_next_sibling(c))
		search_widget(c, s);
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
	// A check button is a button no more: "activate" is its click (a radio button is set)
	g_signal_emit_by_name(button, GTK_IS_CHECK_BUTTON(button) ? "activate" : "clicked");
	ui_settle();
}

/* ---- The menu bar: a GMenu model whose entries are actions ---- */

struct menu_entry {
	char *action; // "win.save"
	GVariant *target;
};

/* The label without the underscore of its mnemonic ("__" is one underscore) */
static int same_label(const char *label, const char *wanted)
{
	GString *plain = g_string_new(NULL);
	for(const char *c = label; *c; c++) {
		if(*c == '_' && !*++c) break; // "_x" is x, "__" is "_"
		g_string_append_c(plain, *c);
	}
	int same = !strcmp(plain->str, wanted);
	g_string_free(plain, TRUE);
	return same;
}

static int search_model(GMenuModel *model, const char *label, struct menu_entry *e)
{
	for(int i = 0; i < g_menu_model_get_n_items(model); i++) {
		char *text = NULL;
		if(g_menu_model_get_item_attribute(model, i, G_MENU_ATTRIBUTE_LABEL, "s", &text) &&
			same_label(text, label) &&
			g_menu_model_get_item_attribute(model, i, G_MENU_ATTRIBUTE_ACTION, "s", &e->action)) {
			e->target = g_menu_model_get_item_attribute_value(
				model, i, G_MENU_ATTRIBUTE_TARGET, NULL);
			g_free(text);
			return 1;
		}
		g_free(text);
		GMenuLinkIter *links = g_menu_model_iterate_item_links(model, i);
		GMenuModel *link;
		int found = 0;
		while(!found && g_menu_link_iter_get_next(links, NULL, &link)) {
			found = search_model(link, label, e);
			g_object_unref(link);
		}
		g_object_unref(links);
		if(found) return 1;
	}
	return 0;
}

/* The entry with this label, which must exist, and the group of its action */
static GActionGroup *menu_entry(struct main_window *w, const char *label, struct menu_entry *e)
{
	GtkWidget *bar = ui_nth(w->window, GTK_TYPE_POPOVER_MENU_BAR, 0);
	CHECK(bar);
	e->action = NULL;
	e->target = NULL;
	if(!search_model(gtk_popover_menu_bar_get_menu_model(GTK_POPOVER_MENU_BAR(bar)), label, e)) {
		fprintf(stderr, "no menu entry \"%s\"\n", label);
		exit(1);
	}
	GActionGroup *group = g_str_has_prefix(e->action, "app.")
		? G_ACTION_GROUP(gtk_window_get_application(GTK_WINDOW(w->window)))
		: G_ACTION_GROUP(w->window);
	char *name = g_strdup(strchr(e->action, '.') + 1);
	g_free(e->action);
	e->action = name;
	CHECK(g_action_group_has_action(group, e->action));
	return group;
}

static void entry_free(struct menu_entry *e)
{
	g_free(e->action);
	if(e->target) g_variant_unref(e->target);
}

int ui_menu_enabled(struct main_window *w, const char *label)
{
	struct menu_entry e;
	GActionGroup *group = menu_entry(w, label, &e);
	int enabled = g_action_group_get_action_enabled(group, e.action);
	entry_free(&e);
	return enabled;
}

int ui_menu_checked(struct main_window *w, const char *label)
{
	struct menu_entry e;
	GActionGroup *group = menu_entry(w, label, &e);
	GVariant *state = g_action_group_get_action_state(group, e.action);
	CHECK(state && g_variant_is_of_type(state, G_VARIANT_TYPE_BOOLEAN));
	int checked = g_variant_get_boolean(state);
	g_variant_unref(state);
	entry_free(&e);
	return checked;
}

char *ui_menu_target(struct main_window *w, const char *label)
{
	struct menu_entry e;
	menu_entry(w, label, &e);
	char *target = e.target && g_variant_is_of_type(e.target, G_VARIANT_TYPE_STRING)
		? g_variant_dup_string(e.target, NULL)
		: NULL;
	entry_free(&e);
	return target;
}

void ui_menu_activate(struct main_window *w, const char *label)
{
	struct menu_entry e;
	GActionGroup *group = menu_entry(w, label, &e);
	if(!g_action_group_get_action_enabled(group, e.action)) {
		fprintf(stderr, "menu entry \"%s\" is disabled\n", label);
		exit(1);
	}
	g_action_group_activate_action(group, e.action, e.target);
	entry_free(&e);
}

void ui_menu(struct main_window *w, const char *label)
{
	ui_menu_activate(w, label);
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
	g_signal_emit_by_name(window, "close-request", &handled);
	if(!handled) gtk_window_destroy(GTK_WINDOW(window));
	g_object_unref(window);
	ui_settle();
}

/* ---- The pointer and the keys: the signals of the widget's controllers ---- */

static GtkEventController *controller(GtkWidget *widget, GType type)
{
	GListModel *list = gtk_widget_observe_controllers(widget);
	GtkEventController *found = NULL;
	for(guint i = 0; !found && i < g_list_model_get_n_items(list); i++) {
		GtkEventController *c = g_list_model_get_item(list, i);
		if(G_TYPE_CHECK_INSTANCE_TYPE(c, type)) found = c;
		g_object_unref(c);
	}
	g_object_unref(list);
	return found;
}

/* Where the widget is in its window */
static double origin(GtkWidget *widget)
{
	double x = 0, y = 0;
	gtk_widget_translate_coordinates(widget, GTK_WIDGET(gtk_widget_get_root(widget)), 0, 0, &x, &y);
	return x;
}

/* The drag in progress: where it began, and where the widget was then */
static GtkWidget *drag_widget;
static double drag_x0, drag_origin;

int ui_mouse(GtkWidget *widget, GdkEventType type, double x)
{
	GtkEventController *drag = controller(widget, GTK_TYPE_GESTURE_DRAG);
	if(!drag) return 0;
	if(type == GDK_BUTTON_PRESS) {
		drag_widget = widget;
		drag_x0 = x;
		drag_origin = origin(widget);
		g_signal_emit_by_name(drag, "drag-begin", x, 0.0);
	} else {
		if(drag_widget != widget) return 0; // the button is not down: nothing happens
		// GTK gives the offset in the coordinates of the widget, which may have moved
		double dx = x - drag_x0 - (origin(widget) - drag_origin);
		g_signal_emit_by_name(drag, type == GDK_MOTION_NOTIFY ? "drag-update" : "drag-end", dx, 0.0);
		if(type == GDK_BUTTON_RELEASE) drag_widget = NULL;
	}
	ui_settle();
	return 1;
}

void ui_drag(GtkWidget *widget, double x0, double x1)
{
	CHECK(ui_mouse(widget, GDK_BUTTON_PRESS, x0));
	CHECK(ui_mouse(widget, GDK_MOTION_NOTIFY, x1));
	CHECK(ui_mouse(widget, GDK_BUTTON_RELEASE, x1));
}

int ui_key(GtkWidget *widget, guint keyval)
{
	GtkEventController *keys = controller(widget, GTK_TYPE_EVENT_CONTROLLER_KEY);
	gboolean handled = FALSE;
	if(keys) g_signal_emit_by_name(keys, "key-pressed", keyval, 0u, (GdkModifierType)0, &handled);
	ui_settle();
	return handled;
}

/* Until the next frame of the window has been laid out and drawn */
static void next_frame(GtkWidget *widget)
{
	GdkFrameClock *clock = gtk_widget_get_frame_clock(widget);
	if(!clock) return;
	gint64 frame = gdk_frame_clock_get_frame_counter(clock);
	gtk_widget_queue_draw(widget);
	for(int i = 0; i < WAIT_S * 100 && gdk_frame_clock_get_frame_counter(clock) < frame + 2; i++) {
		g_usleep(10000);
		ui_settle();
	}
}

int ui_width(GtkWidget *widget)
{
	ui_settle();
	// GTK does it with the next frame
	for(int i = 0; i < WAIT_S * 100 && gtk_widget_get_width(widget) <= 1; i++) {
		g_usleep(10000);
		ui_settle();
	}
	CHECK(gtk_widget_get_width(widget) > 1);
	return gtk_widget_get_width(widget);
}

GdkTexture *ui_render(GtkWidget *widget)
{
	ui_width(widget);
	GskRenderNode *node = NULL;
	int width = 0, height = 0;
	// What changed its size (a text, for instance) takes effect with the next frame; until the
	// widget has been laid out again, it draws nothing
	for(int i = 0; i < 100 && !node; i++) {
		next_frame(widget);
		width = gtk_widget_get_width(widget);
		height = gtk_widget_get_height(widget);
		CHECK(height > 1);
		GdkPaintable *paintable = gtk_widget_paintable_new(widget);
		GtkSnapshot *snapshot = gtk_snapshot_new();
		gdk_paintable_snapshot(paintable, snapshot, width, height);
		node = gtk_snapshot_free_to_node(snapshot);
		g_object_unref(paintable);
	}
	CHECK(node);
	GskRenderer *renderer = gtk_native_get_renderer(gtk_widget_get_native(widget));
	GdkTexture *texture =
		gsk_renderer_render_texture(renderer, node, &GRAPHENE_RECT_INIT(0, 0, width, height));
	gsk_render_node_unref(node);
	CHECK(texture);
	return texture;
}

guint ui_picture(GtkWidget *widget)
{
	GdkTexture *texture = ui_render(widget);
	int width = gdk_texture_get_width(texture), height = gdk_texture_get_height(texture);
	guchar *data = g_malloc((size_t)width * height * 4);
	gdk_texture_download(texture, data, (gsize)width * 4);
	guint sum = 5381;
	for(int i = 0; i < width * height; i++) {
		const guchar *p = data + (size_t)i * 4;
		sum = sum * 33 + (guint)(p[0] | p[1] << 8 | p[2] << 16);
	}
	g_free(data);
	g_object_unref(texture);
	return sum;
}

static void add_text(GtkWidget *widget, GString *s)
{
	if(!gtk_widget_get_visible(widget)) return;
	if(GTK_IS_LABEL(widget))
		g_string_append_printf(s, "%s\n", gtk_label_get_text(GTK_LABEL(widget)));
	else
		for(GtkWidget *c = gtk_widget_get_first_child(widget); c; c = gtk_widget_get_next_sibling(c))
			add_text(c, s);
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
