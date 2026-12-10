/*
    tg-expert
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

/* Tools > Power reserve test: a floating window, beside the main one, that
 * records the watch, fully wound, in one position and one run until it stops
 * (reserve.c). It shows the time running in large figures, the time left of the
 * nominal reserve if it was given, the readings now and at the start, and what
 * it is waiting for. When no beat has come for a while it says so, and only
 * after RESERVE_STOP_CONFIRM_S without beats the watch has stopped: then the
 * results. Finish puts them in the notes of the run, marks the stop on its
 * Trend and closes it into its tab. */

#include "interface_internal.h"

// The running time, in points: large, without filling the window
#define COUNTER_POINTS 30
// The readings "now": the averages of the last minutes
#define NOW_WINDOW_S 300

struct reserve_ui {
	struct main_window *w;
	GtkWidget *window, *box; // the contents, rebuilt when the state changes
	struct reserve r;
	// Configuration
	GtkWidget *position_combo, *nominal_spin, *run_label, *start_button;
	// Running, updated in place
	GtkWidget *counter, *progress, *left_label, *now_label, *start_label, *status_label;
	GtkWidget *action_button;
	gint64 last_update_s; // the counter is redrawn by the second
	gchar *note;	      // put first in the notes of the run when the test started
};

static struct trend *live_trend(struct main_window *w)
{
	return w->active_panel ? w->active_panel->trend : NULL;
}

int reserve_window_active(const struct main_window *w)
{
	return w->reserve_ui && reserve_active(&w->reserve_ui->r);
}

int test_window_active(const struct main_window *w)
{
	return guided_window_active(w) || reserve_window_active(w);
}

static GtkWidget *add_label(GtkWidget *box, const char *markup)
{
	GtkWidget *l = gtk_label_new(NULL);
	gtk_label_set_markup(GTK_LABEL(l), markup);
	gtk_label_set_xalign(GTK_LABEL(l), 0);
	gtk_label_set_wrap(GTK_LABEL(l), TRUE);
	gtk_label_set_max_width_chars(GTK_LABEL(l), 60);
	tg_box_pack(GTK_BOX(box), l, FALSE, FALSE, 0);
	return l;
}

/* A label of Pango markup; the arguments are escaped */
static GtkWidget *add_labelf(GtkWidget *box, const char *format, ...)
{
	va_list args;
	va_start(args, format);
	char *text = g_markup_vprintf_escaped(format, args);
	va_end(args);
	GtkWidget *l = add_label(box, text);
	g_free(text);
	return l;
}

static void set_labelf(GtkWidget *label, const char *format, ...)
{
	va_list args;
	va_start(args, format);
	char *text = g_markup_vprintf_escaped(format, args);
	va_end(args);
	gtk_label_set_markup(GTK_LABEL(label), text);
	g_free(text);
}

static GtkWidget *button_row(GtkWidget *box)
{
	GtkWidget *buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_set_halign(buttons, GTK_ALIGN_END);
	gtk_widget_set_margin_top(buttons, 6);
	tg_box_pack_end(GTK_BOX(box), buttons, FALSE, FALSE, 0);
	return buttons;
}

static GtkWidget *add_button(
	GtkWidget *buttons, const char *mnemonic, GCallback callback, struct reserve_ui *ui)
{
	GtkWidget *b = gtk_button_new_with_mnemonic(mnemonic);
	tg_container_add(buttons, b);
	g_signal_connect_swapped(b, "clicked", callback, ui);
	return b;
}

/* The running time, large, with figures of the same width */
static GtkWidget *add_counter(GtkWidget *box)
{
	GtkWidget *l = gtk_label_new(NULL);
	gtk_label_set_xalign(GTK_LABEL(l), 0.5);
	tg_box_pack(GTK_BOX(box), l, FALSE, FALSE, 0);
	return l;
}

static void set_counter(GtkWidget *counter, double seconds)
{
	char d[32];
	format_duration(d, sizeof(d), seconds);
	gchar *markup = g_strdup_printf(
		"<span size=\"%d\" weight=\"bold\" font_features=\"tnum\">%s</span>",
		COUNTER_POINTS * PANGO_SCALE, d);
	gtk_label_set_markup(GTK_LABEL(counter), markup);
	g_free(markup);
}

static void rebuild(struct reserve_ui *ui);

static void handle_close(struct reserve_ui *ui)
{
	tg_window_destroy(ui->window);
}

/* ---- Configuration ---- */

/* Why the test cannot start now, or NULL */
static const char *unavailable(struct main_window *w)
{
	if(audio_file_is_open())
		return _("Not available with an imported recording: the test follows a real watch "
			 "until it stops.");
	if(w->calibrate || w->calibration_stop_pending) return _("Not available while calibrating.");
	if(guided_window_active(w)) return _("Not available during a guided measurement.");
	return NULL;
}

static void config_changed(struct reserve_ui *ui)
{
	struct main_window *w = ui->w;
	if(ui->r.state != RESERVE_CONFIG || !ui->run_label) return;
	const char *run = unavailable(w);
	int available = !run;
	if(available) {
		const struct trend *t = live_trend(w);
		if(!w->recording)
			run = _("A new run starts when the test starts.");
		else if(guided_run_is_empty(t ? t->count : 0, w->run_last_snap, w->run_notes))
			run = _("The run in progress is empty: the test is recorded in it.");
		else
			run = _("The run in progress has readings, snapshots or notes: it is closed into "
				"its tab and the test is recorded in a new run.");
	}
	gtk_label_set_text(GTK_LABEL(ui->run_label), run);
	gtk_widget_set_sensitive(ui->start_button, available);
}

static void handle_start(struct reserve_ui *ui)
{
	struct main_window *w = ui->w;
	if(unavailable(w)) return;
	int position = gtk_combo_box_get_active(GTK_COMBO_BOX(ui->position_combo)) + POS_DU;
	double nominal = gtk_spin_button_get_value(GTK_SPIN_BUTTON(ui->nominal_spin));
	w->reserve_position = position;
	w->reserve_nominal_h = nominal;
	reserve_init(&ui->r, position, nominal);

	// The test is followed on the real-time tab, in one position from the start
	interface_select_live_tab(w);
	g_free(ui->note);
	ui->note = g_strdup_printf(_("Power reserve test, %s."), watch_position_label(position));
	gchar *name = reserve_run_name();
	int run = interface_guided_prepare_run(w, ui->note, name);
	g_free(name);
	interface_set_live_position(w, position);
	trend_start_settling(live_trend(w), w->settling_seconds);
	op_update_settling_status(w->active_panel);
	reserve_begin(&ui->r, run, live_trend(w));
	interface_update_sensitivity(w);
	rebuild(ui);
	gtk_window_present(GTK_WINDOW(ui->window)); // selecting the tab may have raised the main one
}

static void build_config(struct reserve_ui *ui, GtkWidget *box)
{
	struct main_window *w = ui->w;
	add_labelf(box, "<big><b>%s</b></big>", _("Power reserve test"));
	add_labelf(box, "%s",
		_("Wind the watch fully, place it in the position chosen and start. The run records "
		  "it until it stops, which may take days: the computer stays awake, and the "
		  "session is saved for recovery every few minutes. Keep the watch and the "
		  "microphone still."));
	GtkWidget *grid = gtk_grid_new();
	gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
	gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
	tg_box_pack(GTK_BOX(box), grid, FALSE, FALSE, 0);

	/* TRANSLATORS: power reserve test: the position of the watch for the whole test */
	GtkWidget *l = gtk_label_new(_("Position"));
	gtk_label_set_xalign(GTK_LABEL(l), 0);
	gtk_grid_attach(GTK_GRID(grid), l, 0, 0, 1, 1);
	ui->position_combo = gtk_combo_box_text_new();
	for(int pos = POS_DU; pos < POS_COUNT; pos++)
		gtk_combo_box_text_append_text(
			GTK_COMBO_BOX_TEXT(ui->position_combo), watch_position_label(pos));
	int position = w->reserve_position > POS_NONE && w->reserve_position < POS_COUNT
		? w->reserve_position
		: POS_DU;
	gtk_combo_box_set_active(GTK_COMBO_BOX(ui->position_combo), position - POS_DU);
	gtk_grid_attach(GTK_GRID(grid), ui->position_combo, 1, 0, 1, 1);

	/* TRANSLATORS: power reserve test: the reserve given by the maker, in hours */
	l = gtk_label_new(_("Nominal reserve (h)"));
	gtk_label_set_xalign(GTK_LABEL(l), 0);
	gtk_grid_attach(GTK_GRID(grid), l, 0, 1, 1, 1);
	ui->nominal_spin = gtk_spin_button_new_with_range(0, RESERVE_MAX_NOMINAL_H, 1);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(ui->nominal_spin), w->reserve_nominal_h);
	gtk_widget_set_tooltip_text(ui->nominal_spin,
		_("Optional: the power reserve given by the maker, for an approximate count down "
		  "and to compare the result. 0 if it is not known."));
	gtk_grid_attach(GTK_GRID(grid), ui->nominal_spin, 1, 1, 1, 1);

	gchar *stop = g_strdup_printf(
		/* TRANSLATORS: power reserve test; %d is a number of minutes */
		_("The watch has stopped when no beat has come for %d minutes: a short loss of the "
		  "signal does not end the test. At most %d hours can be recorded."),
		RESERVE_STOP_CONFIRM_S / 60, TREND_MAX_HOURS);
	add_labelf(box, "<small>%s</small>", stop);
	g_free(stop);
	ui->run_label = add_label(box, "");

	GtkWidget *buttons = button_row(box);
	add_button(buttons, _("_Cancel"), G_CALLBACK(handle_close), ui);
	/* TRANSLATORS: power reserve test: button that starts it */
	ui->start_button = add_button(buttons, _("_Start"), G_CALLBACK(handle_start), ui);
	tg_add_class(ui->start_button, TG_CLASS_SUGGESTED);
	gtk_window_set_default_widget(GTK_WINDOW(ui->window), ui->start_button);
	config_changed(ui);
}

/* ---- Running ---- */

/* "rate +3.2 s/d · 265° · 0.20 ms" of a stretch, or a dash */
static gchar *window_text(const struct reserve_window *win)
{
	if(!win->rate.n) return g_strdup("\xE2\x80\x94");
	char amp[16] = "\xE2\x80\x94";
	if(win->amp.n) snprintf(amp, sizeof(amp), "%.0f\xC2\xB0", trend_stats_mean(&win->amp));
	/* TRANSLATORS: power reserve test: rate, amplitude and beat error of a stretch */
	return g_strdup_printf(_("%+.1f s/d \xC2\xB7 %s \xC2\xB7 %.2f ms"),
		trend_stats_mean(&win->rate), amp, trend_stats_mean(&win->be));
}

/* The running time, the time left, the readings and what it waits for, in place */
static void update_running(struct reserve_ui *ui)
{
	struct main_window *w = ui->w;
	const struct trend *t = live_trend(w);
	gint64 now = audio_clock_us();
	double elapsed = reserve_elapsed_s(&ui->r, t, now);
	set_counter(ui->counter, elapsed);

	if(ui->r.nominal_h > 0) {
		double nominal = ui->r.nominal_h * 3600;
		char d[32];
		format_duration(d, sizeof(d), fabs(nominal - elapsed));
		gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(ui->progress), MIN(1, elapsed / nominal));
		if(elapsed <= nominal)
			/* TRANSLATORS: power reserve test: %s is a time, %g the nominal reserve in hours */
			set_labelf(ui->left_label, _("About %s left of the nominal %g h"), d, ui->r.nominal_h);
		else
			/* TRANSLATORS: power reserve test: %s is a time, %g the nominal reserve in hours */
			set_labelf(ui->left_label, _("%s beyond the nominal %g h"), d, ui->r.nominal_h);
	}

	double now_s = t && t->count ? (now - t->start_us) / 1e6 : 0;
	struct reserve_window win;
	reserve_window_stats(t, now_s - NOW_WINDOW_S, now_s, &win);
	gchar *text = window_text(&win);
	/* TRANSLATORS: power reserve test: the readings of the last minutes */
	set_labelf(ui->now_label, "%s: %s", _("Now"), text);
	g_free(text);
	struct reserve_results res;
	reserve_results(t, now_s, 0, &res);
	text = window_text(&res.start);
	set_labelf(ui->start_label, "%s: %s", _("Start"), text);
	g_free(text);

	double silence = reserve_silence_s(&ui->r, t, now);
	if(!t || !t->count)
		gtk_label_set_text(GTK_LABEL(ui->status_label), _("Waiting for the beats of the watch."));
	else if(silence >= GUIDED_NO_SIGNAL_S) {
		char s[32], c[32];
		format_duration(s, sizeof(s), silence);
		format_duration(c, sizeof(c), RESERVE_STOP_CONFIRM_S);
		/* TRANSLATORS: power reserve test: no reading for a while; the first %s is how
		 * long, the second how long until the stop is confirmed (5:00) */
		set_labelf(ui->status_label, _("No beat for %s. The watch has stopped if none comes for %s."),
			s, c);
	} else
		gtk_label_set_text(GTK_LABEL(ui->status_label), _("The watch is running."));
}

/* What the question about ending needs once it is answered */
struct end_question {
	struct main_window *w;
	struct reserve_ui *ui;
};

/* End before the watch stops, after asking: the results up to now */
static void end_answered(GtkWidget *dialog, int response, void *data)
{
	UNUSED(dialog);
	struct end_question *q = data;
	struct main_window *w = q->w;
	struct reserve_ui *ui = q->ui;
	// The window may have closed meanwhile: ui is then not used
	if(response != GTK_RESPONSE_ACCEPT || w->reserve_ui != ui ||
		ui->r.state != RESERVE_RUNNING)
		return;
	reserve_end(&ui->r, live_trend(w), audio_clock_us());
	rebuild(ui);
}

static void handle_end(struct reserve_ui *ui)
{
	GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(ui->window),
		GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_QUESTION,
		GTK_BUTTONS_NONE, "%s", _("End the power reserve test now?"));
	gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d), "%s",
		_("The watch is still running. The results are those of the readings so far."));
	gtk_dialog_add_buttons(GTK_DIALOG(d),
		/* TRANSLATORS: power reserve test: go on until the watch stops */
		_("_Continue"), GTK_RESPONSE_CANCEL,
		/* TRANSLATORS: power reserve test: end it before the watch stops */
		_("_End Test"), GTK_RESPONSE_ACCEPT, NULL);
	gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_CANCEL);
	struct end_question *q = g_new(struct end_question, 1);
	q->w = ui->w;
	q->ui = ui;
	tg_dialog_open(d, end_answered, q, g_free);
}

static void add_heading(struct reserve_ui *ui, GtkWidget *box, const char *title)
{
	GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
	tg_box_pack(GTK_BOX(row), tg_position_picture(ui->r.position, 64), FALSE, FALSE, 0);
	GtkWidget *text = gtk_box_new(GTK_ORIENTATION_VERTICAL, TG_SPACE_XS);
	gtk_widget_set_valign(text, GTK_ALIGN_CENTER);
	tg_box_pack(GTK_BOX(row), text, TRUE, TRUE, 0);
	tg_box_pack(GTK_BOX(box), row, FALSE, FALSE, 0);
	add_labelf(text, "<big><b>%s</b></big>", title);
	add_labelf(text, "%s", watch_position_label(ui->r.position));
}

static void build_running(struct reserve_ui *ui, GtkWidget *box)
{
	add_heading(ui, box, _("Power reserve test"));
	ui->counter = add_counter(box);
	if(ui->r.nominal_h > 0) {
		ui->progress = gtk_progress_bar_new();
		tg_box_pack(GTK_BOX(box), ui->progress, FALSE, FALSE, 0);
		ui->left_label = add_label(box, "");
	}
	ui->now_label = add_label(box, "");
	ui->start_label = add_label(box, "");
	ui->status_label = add_label(box, "");
	add_labelf(box, "<small>%s</small>",
		_("Leave the watch undisturbed. The window can stay open in the background."));
	GtkWidget *buttons = button_row(box);
	/* TRANSLATORS: power reserve test: end it before the watch stops */
	add_button(buttons, _("_End Test…"), G_CALLBACK(handle_end), ui);
	update_running(ui);
}

/* ---- Results ---- */

/* The results go in the notes of the run, the stop is marked on its Trend, and the
 * run is closed into its tab */
static void handle_finish(struct reserve_ui *ui)
{
	struct main_window *w = ui->w;
	struct trend *t = live_trend(w);
	if(reserve_active(&ui->r) && ui->r.state != RESERVE_RUNNING && w->recording) {
		struct reserve_results res;
		reserve_results(t, ui->r.end_s, ui->r.nominal_h, &res);
		gchar *text = reserve_results_text(&res, ui->r.state, ui->r.position);
		// In place of the line put when it started, which the results begin with
		const char *rest = w->run_notes ? w->run_notes : "";
		size_t n = ui->note ? strlen(ui->note) : 0;
		if(n && !strncmp(rest, ui->note, n)) rest += n;
		while(*rest == '\n')
			rest++;
		char *notes = *rest ? g_strdup_printf("%s\n\n%s", text, rest) : g_strdup(text);
		free(w->run_notes);
		w->run_notes = strdup(notes);
		g_free(notes);
		g_free(text);
		if(ui->r.state == RESERVE_STOPPED)
			/* TRANSLATORS: mark on the Trend where the watch stopped in a power reserve test */
			trend_add_mark(t, ui->r.end_s, TREND_MARK_NOTE, _("Watch stopped"));
		ui->r.state = RESERVE_CANCELLED; // no longer controls the run
		notes_refresh_snapshot(w);
		session_mark_changed(w);
		interface_close_run(w);
		interface_update_sensitivity(w);
	}
	tg_window_destroy(ui->window);
}

static void handle_keep_waiting(struct reserve_ui *ui)
{
	reserve_keep_waiting(&ui->r, live_trend(ui->w));
	rebuild(ui);
}

static void build_results(struct reserve_ui *ui, GtkWidget *box)
{
	const char *title = ui->r.state == RESERVE_STOPPED ? _("The watch stopped")
		: ui->r.state == RESERVE_FULL
		? _("The Trend is full")
		/* TRANSLATORS: power reserve test ended by the user before the watch stopped */
		: _("Test ended");
	add_heading(ui, box, title);
	set_counter(add_counter(box), ui->r.end_s);
	struct reserve_results res;
	reserve_results(live_trend(ui->w), ui->r.end_s, ui->r.nominal_h, &res);
	gchar *text = reserve_results_text(&res, ui->r.state, ui->r.position);
	// Without its first line, which the heading says
	const char *body = strchr(text, '\n');
	add_labelf(box, "%s", body ? body + 1 : "");
	g_free(text);
	if(ui->r.state == RESERVE_STOPPED)
		add_labelf(box, "<small>%s</small>",
			_("If the beats come again (the signal was lost, the watch had not stopped), the "
			  "test goes on by itself. Finish puts the results in the notes of the run, "
			  "marks the stop on its Trend and closes it into its tab."));
	else
		add_labelf(box, "<small>%s</small>",
			_("Finish puts the results in the notes of the run and closes it into its tab."));
	GtkWidget *buttons = button_row(box);
	if(ui->r.state == RESERVE_STOPPED)
		/* TRANSLATORS: power reserve test: the stop found was not one */
		add_button(buttons, _("_Keep Waiting"), G_CALLBACK(handle_keep_waiting), ui);
	/* TRANSLATORS: power reserve test: put the results in the run and close it */
	GtkWidget *finish = add_button(buttons, _("_Finish"), G_CALLBACK(handle_finish), ui);
	tg_add_class(finish, TG_CLASS_SUGGESTED);
	gtk_window_set_default_widget(GTK_WINDOW(ui->window), finish);
	ui->action_button = finish;
}

/* A test that no longer controls the run: the run or its Trend ended */
static void build_cancelled(struct reserve_ui *ui, GtkWidget *box)
{
	add_labelf(box, "<big><b>%s</b></big>", _("Power reserve test"));
	add_labelf(box, "%s",
		_("The test ended, because its run ended or its Trend started over. What was "
		  "recorded is kept in the run."));
	GtkWidget *buttons = button_row(box);
	ui->action_button = add_button(buttons, _("_Close"), G_CALLBACK(handle_close), ui);
}

static void rebuild(struct reserve_ui *ui)
{
	GtkWidget *child;
	while((child = gtk_widget_get_first_child(ui->box)))
		gtk_box_remove(GTK_BOX(ui->box), child);
	ui->run_label = ui->start_button = ui->counter = ui->progress = ui->left_label = NULL;
	ui->now_label = ui->start_label = ui->status_label = ui->action_button = NULL;
	gtk_window_set_default_widget(GTK_WINDOW(ui->window), NULL);
	switch(ui->r.state) {
	case RESERVE_CONFIG: build_config(ui, ui->box); break;
	case RESERVE_RUNNING: build_running(ui, ui->box); break;
	case RESERVE_STOPPED:
	case RESERVE_FULL:
	case RESERVE_ENDED: build_results(ui, ui->box); break;
	case RESERVE_CANCELLED: build_cancelled(ui, ui->box); break;
	}
}

void reserve_window_update(struct main_window *w)
{
	struct reserve_ui *ui = w->reserve_ui;
	if(!ui) return;
	if(ui->r.state == RESERVE_CONFIG) {
		config_changed(ui);
		return;
	}
	if(!reserve_update(&ui->r, live_trend(w), audio_clock_us(), w->recording, w->run_number)) {
		if(ui->r.state == RESERVE_RUNNING) {
			// The counter by the second: no need to redraw it more often
			gint64 now = audio_clock_us() / G_USEC_PER_SEC;
			if(now != ui->last_update_s) {
				ui->last_update_s = now;
				update_running(ui);
			}
		}
		return;
	}
	rebuild(ui);
	interface_update_sensitivity(w);
	// Stopped, full or cancelled: the window comes to the front with its results
	if(ui->action_button) {
		gtk_window_present(GTK_WINDOW(ui->window));
		gtk_widget_grab_focus(ui->action_button);
	}
}

/* The window closed by its title bar: as End while running, as Finish with results */
static gboolean window_delete(GtkWindow *window, struct reserve_ui *ui)
{
	UNUSED(window);
	if(ui->r.state == RESERVE_RUNNING)
		handle_end(ui);
	else if(reserve_active(&ui->r))
		handle_finish(ui);
	else
		handle_close(ui);
	return TRUE;
}

static void window_destroyed(GtkWidget *window, struct reserve_ui *ui)
{
	UNUSED(window);
	struct main_window *w = ui->w;
	w->reserve_ui = NULL;
	g_free(ui->note);
	g_free(ui);
	if(!gtk_widget_in_destruction(w->window)) interface_update_sensitivity(w);
}

void reserve_window_open(struct main_window *w)
{
	if(w->reserve_ui) {
		gtk_window_present(GTK_WINDOW(w->reserve_ui->window));
		return;
	}
	struct reserve_ui *ui = g_new0(struct reserve_ui, 1);
	ui->w = w;
	reserve_init(&ui->r, w->reserve_position, w->reserve_nominal_h);
	w->reserve_ui = ui;

	GtkWidget *window = gtk_window_new();
	ui->window = window;
	/* TRANSLATORS: title of the window of Tools > Power reserve test */
	gtk_window_set_title(GTK_WINDOW(window), _("Power reserve test"));
	gtk_window_set_transient_for(GTK_WINDOW(window), GTK_WINDOW(w->window));
	gtk_window_set_destroy_with_parent(GTK_WINDOW(window), TRUE);
	g_signal_connect(window, "close-request", G_CALLBACK(window_delete), ui);
	g_signal_connect(window, "destroy", G_CALLBACK(window_destroyed), ui);

	ui->box = gtk_box_new(GTK_ORIENTATION_VERTICAL, TG_SPACE_SM);
	tg_set_margin(ui->box, TG_SPACE_LG);
	gtk_widget_set_size_request(ui->box, 440, -1);
	tg_container_add(window, ui->box);
	rebuild(ui);
	tg_show_all(window);
}
