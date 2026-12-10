/* What the tests of the window (tests/ui_*.c) share.
 *
 * They run the real program (every file of src/ but src/ui/main.c): its window, its computing
 * thread and its settings file. Only four things are not real:
 *  - the sound card: tests/pa_fake.c, which is given the sound of a synthetic watch;
 *  - the dialogs: each one that tg_dialog_open() shows is answered at once. Each test says
 *    beforehand which dialogs come and how they are answered (ui_expect*); another dialog, or
 *    one that does not come, is a failure, and nothing waits for a person;
 *  - the folders of the user: the settings and the recent files go to a temporary folder;
 *  - the programs that open a link: g_app_info_launch_default_for_uri() only keeps it
 *    (ui_shown_uri).
 *
 * A test needs a display (xvfb-run on a Linux without one). */
#ifndef TG_EXPERT_UI_HARNESS_H_INCLUDED
#define TG_EXPERT_UI_HARNESS_H_INCLUDED

#include "../src/ui/interface_internal.h"
#include "pa_fake.h"

#define CHECK(X)                                                                      \
	do {                                                                          \
		if(!(X)) {                                                            \
			fprintf(stderr, "%s, line %d: %s\n", __FILE__, __LINE__, #X); \
			fflush(stderr);                                               \
			exit(1);                                                      \
		}                                                                     \
	} while(0)

/* CHECK that text contains part, printing the text if it does not */
#define CHECK_TEXT(TEXT, PART) ui_check_text((TEXT), (PART), __FILE__, __LINE__)
/* The same for all the text shown in a widget */
#define CHECK_SHOWN(WIDGET, PART) ui_check_shown((WIDGET), (PART), 1, __FILE__, __LINE__)
#define CHECK_NOT_SHOWN(WIDGET, PART) ui_check_shown((WIDGET), (PART), 0, __FILE__, __LINE__)

/* ---- The program ---- */

/* Before anything else in main(): the temporary folder and the fake sound card */
void ui_init(void);
/* At the end of main(): remove the temporary folder */
void ui_finish(void);
/* Start the program with no settings, run test() with its window open and quit. Unsaved
 * changes are discarded. */
void ui_run(const char *name, void (*test)(struct main_window *w));
/* The same with the settings the previous run left, as a user starting it again */
void ui_run_again(const char *name, void (*test)(struct main_window *w));
/* If set, called before each start, with the fake sound card just reset */
extern void (*ui_before_start)(void);
/* A path in the temporary folder; g_free() it */
char *ui_path(const char *name);

/* ---- Time and signal ---- */

/* Handle what is pending: events, redraws, timers that are due */
void ui_settle(void);
/* Run the main loop until done(w), at most a minute */
#define ui_wait(W, DONE) ui_wait_for((W), (DONE), #DONE, __FILE__, __LINE__)
void ui_wait_for(struct main_window *w, int (*done)(struct main_window *w), const char *what,
	const char *file, int line);
/* The watch that is played: its bph and its sound, n frames in the first of the channels,
 * g_malloc()ed. By default a simple one of 21600 bph; tests/manual_shots.c sets its own. */
extern struct ui_watch {
	int bph;
	float *(*sound)(long n, int channels, int rate);
} ui_watch;
/* Play the watch to the sound card until the program measures it, with a run being
 * recorded. The Trend is left empty, and from then on its clock only moves with ui_readings()
 * and ui_advance(). */
void ui_signal(struct main_window *w);
/* count Trend readings, 2 s apart, as the computing thread gives them */
void ui_readings(struct main_window *w, int count, double rate, double amp);
void ui_advance(struct main_window *w, int seconds);
/* One cycle of the analysis, with all the sound played so far, and its results shown */
void ui_cycle(struct main_window *w);
/* More of the same watch after ui_signal(), a second at a time, each analysed. ui_signal() plays
 * too much at once for its beats to be put on the strip. */
void ui_play(struct main_window *w, int seconds);
/* Write a WAV file (16 bits, 44100 Hz) of the same watch. Only its first channel has it. */
void ui_write_recording(const char *path, int seconds, int channels);

/* ---- Dialogs, in the order they come ---- */

/* A dialog whose title or message contains text, answered with response. The button of the
 * response must exist and be enabled. */
void ui_expect(const char *text, int response);
/* The same, calling act(dialog, data) first, to look at the dialog and fill it in */
void ui_expect_do(const char *text, int response, void (*act)(GtkWidget *dialog, void *data), void *data);
/* A file chooser in which path is chosen */
void ui_expect_file(const char *title, const char *path);
/* All of the dialogs expected came */
#define CHECK_DIALOGS_DONE() CHECK(ui_dialogs_pending() == 0)
int ui_dialogs_pending(void);
/* The link opened last, NULL if none; with ui_show_uri_fails, it cannot be opened */
/* The level of the input in the system, as the tests have it instead of that of the
 * computer they run on: one device, "Fake mic", or the default one. -1: the
 * system has no level for it. */
extern double ui_input_volume;

extern char *ui_shown_uri;
extern int ui_show_uri_fails;

/* ---- Widgets ---- */

/* The n-th (from 0) widget of a type inside root, NULL if there are not so many */
GtkWidget *ui_nth(GtkWidget *root, GType type, int n);
/* The button (or check or radio button) with this label; it must exist */
GtkWidget *ui_button(GtkWidget *root, const char *label);
/* The text of a button: its label, or that of the label inside it (with an icon), or its tooltip
 * (an icon only) */
const char *ui_button_text(GtkWidget *button);
/* Click a button, which must be enabled, and handle what follows */
void ui_click(GtkWidget *button);
/* Choose the entry of the menu bar with this label (without the underscore of its mnemonic),
 * which must be enabled, and handle what follows; ui_menu_activate() only chooses it */
void ui_menu(struct main_window *w, const char *label);
void ui_menu_activate(struct main_window *w, const char *label);
/* The entry, which must exist, is enabled; is checked (it has a state); the string it gives
 * its action (g_free() it), NULL if none */
int ui_menu_enabled(struct main_window *w, const char *label);
int ui_menu_checked(struct main_window *w, const char *label);
char *ui_menu_target(struct main_window *w, const char *label);
/* The open window with this title, NULL if there is none */
GtkWidget *ui_window(const char *title);
/* The window's close button (the close-request) */
void ui_close_window(GtkWidget *window);
/* Button 1 of the mouse (GDK_BUTTON_PRESS, GDK_MOTION_NOTIFY or GDK_BUTTON_RELEASE) at x, in
 * the coordinates the widget had when it was pressed, given to the widget's drag gesture.
 * Returns 0 if the widget has none, or if it moves or releases without the button down. */
int ui_mouse(GtkWidget *widget, GdkEventType type, double x);
/* Press at x0, move to x1 and release there */
void ui_drag(GtkWidget *widget, double x0, double x1);
/* A key pressed on the widget; returns whether it used it */
int ui_key(GtkWidget *widget, guint keyval);
/* Wait until a widget just shown has its place in the window; returns its width */
int ui_width(GtkWidget *widget);
/* How the widget is drawn now; g_object_unref() it */
GdkTexture *ui_render(GtkWidget *widget);
/* A checksum of how the widget is drawn now: different if it looks different */
guint ui_picture(GtkWidget *widget);
/* The text of the visible labels of root, one per line; g_free() it */
char *ui_text(GtkWidget *root);
void ui_check_text(const char *text, const char *part, const char *file, int line);
void ui_check_shown(GtkWidget *root, const char *part, int shown, const char *file, int line);

/* ---- Tabs ---- */

int ui_tabs(struct main_window *w);
/* Select tab i (0 is the real-time tab) and return its panel, NULL for the real-time tab */
struct output_panel *ui_select_tab(struct main_window *w, int i);
/* The title of tab i, from 1 */
const char *ui_tab_title(struct main_window *w, int i);

#endif
