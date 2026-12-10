/*
    tg-expert
    Copyright (C) 2026 jefebus

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 2 as
    published by the Free Software Foundation.
*/

/* Tools > Guided measurement (TG-11): a floating window, beside the main one,
 * that leads through the positions of a preset (guided.c) in one run. It sets
 * each position, waits for the user to start it, shows the settling and the
 * time left, puts the run on hold between positions (w->guided_hold: the
 * Trend gets no readings) and shows the positional evaluation at the end.
 * An advanced user can do the same by hand with Record/Stop and the
 * position selector; the window keeps to the presets. */

#include "tg.h"

// Pictures of the positions, in pixels: the current one, and those of the sequence
#define STEP_PICTURE_SIZE 96
#define SEQUENCE_PICTURE_SIZE 56

struct guided_ui {
	struct main_window *w;
	GtkWidget *window;
	GtkWidget *box; // the contents of the current step, rebuilt when it changes
	struct guided g;
	// Configuration
	GtkWidget *preset_combo, *minutes_spin, *settling_spin;
	GtkWidget *positions_box, *total_label, *run_label, *start_button;
	// Settling and measuring, updated in place
	GtkWidget *status_label, *progress, *signal_label;
	GtkWidget *action_button; // what the user presses next, focused when a position ends
};

static struct trend *live_trend(struct main_window *w)
{
	return w->active_panel ? w->active_panel->trend : NULL;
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

static GtkWidget *button_row(GtkWidget *box)
{
	GtkWidget *buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_set_halign(buttons, GTK_ALIGN_END);
	gtk_widget_set_margin_top(buttons, 6);
	tg_box_pack_end(GTK_BOX(box), buttons, FALSE, FALSE, 0);
	return buttons;
}

static GtkWidget *add_button(
	GtkWidget *buttons, const char *mnemonic, GCallback callback, struct guided_ui *ui)
{
	GtkWidget *b = gtk_button_new_with_mnemonic(mnemonic);
	tg_container_add(buttons, b);
	g_signal_connect_swapped(b, "clicked", callback, ui);
	return b;
}

static void rebuild(struct guided_ui *ui);

static void handle_close(struct guided_ui *ui)
{
	tg_window_destroy(ui->window);
}

/* ---- Configuration ---- */

static int chosen_preset(struct guided_ui *ui)
{
	int p = gtk_combo_box_get_active(GTK_COMBO_BOX(ui->preset_combo));
	return p >= 0 && p < GUIDED_PRESETS ? p : GUIDED_PRESET_5;
}

/* Why the measurement cannot start now, or NULL */
static const char *unavailable(struct main_window *w)
{
	if(audio_file_is_open())
		return _(
			"Not available with an imported recording: the positions are those of a real watch.");
	if(w->calibrate || w->calibration_stop_pending)
		return _("Not available while calibrating.");
	return NULL;
}

/* The positions in their order, each with its picture and its name */
static void show_positions(GtkWidget *box, const int *positions, int n)
{
	GtkWidget *child;
	while((child = gtk_widget_get_first_child(box)))
		gtk_box_remove(GTK_BOX(box), child);
	for(int i = 0; i < n; i++) {
		GtkWidget *column = gtk_box_new(GTK_ORIENTATION_VERTICAL, TG_SPACE_XS);
		tg_box_pack(GTK_BOX(column),
			tg_position_picture(positions[i], SEQUENCE_PICTURE_SIZE), FALSE, FALSE, 0);
		char *text = g_strdup_printf("%d. %s", i + 1, watch_position_label(positions[i]));
		GtkWidget *name = gtk_label_new(text);
		g_free(text);
		gtk_label_set_wrap(GTK_LABEL(name), TRUE);
		gtk_label_set_justify(GTK_LABEL(name), GTK_JUSTIFY_CENTER);
		gtk_label_set_width_chars(GTK_LABEL(name), 11);
		gtk_label_set_max_width_chars(GTK_LABEL(name), 11);
		tg_box_pack(GTK_BOX(column), name, FALSE, FALSE, 0);
		tg_box_pack(GTK_BOX(box), column, FALSE, FALSE, 0);
	}
}

/* The positions of the preset, the total time, and which run is used */
static void config_changed(struct guided_ui *ui)
{
	struct main_window *w = ui->w;
	if(ui->g.state != GUIDED_CONFIG || !ui->preset_combo) return;
	const int *positions;
	int n = guided_preset_positions(chosen_preset(ui), &positions);
	show_positions(ui->positions_box, positions, n);

	int minutes = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(ui->minutes_spin));
	int settling = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(ui->settling_spin));
	char total[32];
	format_duration(total, sizeof(total), (double)n * (settling + 60.0 * minutes));
	/* TRANSLATORS: guided measurement: %s is a duration such as 0:27:30; the time
	 * the watch is turned between positions is not counted */
	gchar *text =
		g_strdup_printf(_("About %s in all, plus the time to turn the watch."), total);
	gtk_label_set_text(GTK_LABEL(ui->total_label), text);
	g_free(text);

	const char *run = unavailable(w);
	int available = !run;
	if(available) {
		const struct trend *t = live_trend(w);
		if(!w->recording)
			run = _("A new run starts when the measurement starts.");
		else if(guided_run_is_empty(t ? t->count : 0, w->run_last_snap, w->run_notes))
			run = _("The run in progress is empty: the measurement is recorded in it.");
		else
			run = _("The run in progress has readings, snapshots or notes: it is closed into "
				"its tab and the measurement is recorded in a new run.");
	}
	gtk_label_set_text(GTK_LABEL(ui->run_label), run);
	gtk_widget_set_sensitive(ui->start_button, available);
}

/* The run on hold and the position of the step set, for the user to place the watch */
static void enter_place(struct guided_ui *ui)
{
	ui->w->guided_hold = 1;
	interface_set_live_position(ui->w, guided_position(&ui->g));
}

static void handle_start(struct guided_ui *ui)
{
	struct main_window *w = ui->w;
	if(unavailable(w)) return;
	int preset = chosen_preset(ui);
	int minutes = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(ui->minutes_spin));
	int settling = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(ui->settling_spin));
	// The choices are kept; the settling time is that of the Trend page
	w->guided_preset = preset;
	w->guided_minutes = minutes;
	if(settling != w->settling_seconds && w->active_panel->settling_spin)
		gtk_spin_button_set_value(
			GTK_SPIN_BUTTON(w->active_panel->settling_spin), settling);
	w->settling_seconds = settling;
	save_on_change(w);

	// The measurement is followed on the real-time tab
	interface_select_live_tab(w);
	guided_init(&ui->g, preset, minutes, settling);
	gchar *note = guided_note(&ui->g);
	gchar *name = guided_run_name(&ui->g);
	int run = interface_guided_prepare_run(w, note, name);
	g_free(note);
	g_free(name);
	guided_begin(&ui->g, run, live_trend(w));
	enter_place(ui);
	interface_update_sensitivity(w);
	rebuild(ui);
	gtk_window_present(
		GTK_WINDOW(ui->window)); // selecting the tab may have raised the main one
	if(ui->action_button) gtk_widget_grab_focus(ui->action_button);
}

static GtkWidget *new_grid(GtkWidget *box)
{
	GtkWidget *grid = gtk_grid_new();
	gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
	gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
	tg_box_pack(GTK_BOX(box), grid, FALSE, FALSE, 0);
	return grid;
}

static void grid_label(GtkWidget *grid, int row, const char *text)
{
	GtkWidget *l = gtk_label_new(text);
	gtk_label_set_xalign(GTK_LABEL(l), 0);
	gtk_grid_attach(GTK_GRID(grid), l, 0, row, 1, 1);
}

static void build_config(struct guided_ui *ui, GtkWidget *box)
{
	struct main_window *w = ui->w;
	add_labelf(box, "<big><b>%s</b></big>", _("Guided measurement"));
	add_labelf(box, "%s",
		_("The program sets each position of the sequence in turn. Place the "
		  "watch and start the position: after its settling, it is measured for the time chosen. "
		  "All the positions are recorded in one run."));

	GtkWidget *grid = new_grid(box);
	/* TRANSLATORS: guided measurement: label of the preset sequence of positions */
	grid_label(grid, 0, _("Positions"));
	ui->preset_combo = gtk_combo_box_text_new();
	for(int i = 0; i < GUIDED_PRESETS; i++)
		gtk_combo_box_text_append_text(
			GTK_COMBO_BOX_TEXT(ui->preset_combo), guided_preset_name(i));
	gtk_combo_box_set_active(GTK_COMBO_BOX(ui->preset_combo), w->guided_preset);
	gtk_grid_attach(GTK_GRID(grid), ui->preset_combo, 1, 0, 1, 1);

	ui->positions_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, TG_SPACE_SM);
	tg_box_pack(GTK_BOX(box), ui->positions_box, FALSE, FALSE, 0);
	grid = new_grid(box);

	/* TRANSLATORS: guided measurement: minutes measured in each position */
	grid_label(grid, 0, _("Time per position (min)"));
	ui->minutes_spin =
		gtk_spin_button_new_with_range(GUIDED_MIN_MINUTES, GUIDED_MAX_MINUTES, 1);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(ui->minutes_spin), w->guided_minutes);
	gtk_widget_set_tooltip_text(ui->minutes_spin,
		_("Time measured in each position, settling not included. At least 2 minutes, "
		  "so that each position counts in the positional evaluation."));
	gtk_grid_attach(GTK_GRID(grid), ui->minutes_spin, 1, 0, 1, 1);

	grid_label(grid, 1, _("Settling time (s)"));
	ui->settling_spin = gtk_spin_button_new_with_range(0, TREND_MAX_SETTLING_S, 1);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(ui->settling_spin),
		w->settling_seconds > 0 ? w->settling_seconds : GUIDED_SUGGESTED_SETTLING_S);
	gtk_widget_set_tooltip_text(ui->settling_spin,
		_("Seconds left out after each position is started, while the rate settles. "
		  "It is the settling time of the Trend page, and is changed there too."));
	gtk_grid_attach(GTK_GRID(grid), ui->settling_spin, 1, 1, 1, 1);

	if(w->settling_seconds <= 0) {
		/* TRANSLATORS: guided measurement; %d is a number of seconds */
		gchar *hint =
			g_strdup_printf(_("Settling is off. After the watch is turned, its rate "
					  "takes a while to settle: %d s are suggested."),
				GUIDED_SUGGESTED_SETTLING_S);
		add_labelf(box, "<small>%s</small>", hint);
		g_free(hint);
	}
	ui->total_label = add_label(box, "");
	ui->run_label = add_label(box, "");

	GtkWidget *buttons = button_row(box);
	add_button(buttons, _("_Cancel"), G_CALLBACK(handle_close), ui);
	/* TRANSLATORS: guided measurement: button that starts the sequence */
	ui->start_button = add_button(buttons, _("_Start"), G_CALLBACK(handle_start), ui);

	g_signal_connect_swapped(ui->preset_combo, "changed", G_CALLBACK(config_changed), ui);
	g_signal_connect_swapped(ui->minutes_spin, "value-changed", G_CALLBACK(config_changed), ui);
	g_signal_connect_swapped(
		ui->settling_spin, "value-changed", G_CALLBACK(config_changed), ui);
	config_changed(ui);
}

/* ---- The positions ---- */

/* The sequence, with the positions done and the current one marked */
static void add_sequence(struct guided_ui *ui, GtkWidget *box)
{
	const int *positions;
	int n = guided_preset_positions(ui->g.preset, &positions);
	GString *s = g_string_new(NULL);
	for(int i = 0; i < n; i++) {
		const char *mark = i < ui->g.step ? "\xE2\x9C\x93"
			: i == ui->g.step	  ? "\xE2\x96\xB6"
						  : "\xC2\xB7";
		char *label = g_markup_escape_text(watch_position_label(positions[i]), -1);
		if(i == ui->g.step && ui->g.state != GUIDED_DONE)
			g_string_append_printf(s, "%s%s <b>%s</b>", i ? "\n" : "", mark, label);
		else
			g_string_append_printf(s, "%s%s %s", i ? "\n" : "", mark, label);
		g_free(label);
	}
	add_label(box, s->str);
	g_string_free(s, TRUE);
}

static void handle_start_position(struct guided_ui *ui)
{
	struct main_window *w = ui->w;
	if(ui->g.state != GUIDED_PLACE) return;
	struct trend *t = live_trend(w);
	// Settling from now, also for the first position (the selector does it only
	// when the position changes from a position set)
	trend_start_settling(t, ui->g.settling_s);
	op_update_settling_status(w->active_panel);
	w->guided_hold = 0;
	guided_start_position(&ui->g, t, audio_clock_us());
	rebuild(ui);
	interface_update_sensitivity(w); // Pause is available now
}

/* What the question about stopping needs once it is answered */
struct stop_question {
	struct main_window *w;
	struct guided_ui *ui;
};

static void stop_answered(GtkWidget *dialog, int response, void *data)
{
	UNUSED(dialog);
	struct stop_question *q = data;
	struct main_window *w = q->w;
	struct guided_ui *ui = q->ui;
	// The measurement went on meanwhile, and may have ended or stopped (its
	// window closed: ui is then no longer w->guided_ui and is not used)
	if(response != GTK_RESPONSE_ACCEPT || w->guided_ui != ui || !guided_active(&ui->g))
		return;
	guided_stop(&ui->g, GUIDED_CANCEL_USER);
	interface_close_run(w);
	interface_update_sensitivity(w);
	tg_window_destroy(ui->window);
}

/* Stop before the end, after asking: the positions measured stay in the run,
 * which is closed into its tab */
static void handle_stop(struct guided_ui *ui)
{
	GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(ui->window),
		GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_QUESTION,
		GTK_BUTTONS_NONE, "%s", _("Stop the guided measurement?"));
	gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d), "%s",
		_("The positions already measured are kept in the run, which is closed into its tab."));
	gtk_dialog_add_buttons(GTK_DIALOG(d),
		/* TRANSLATORS: guided measurement: go on measuring */
		_("_Continue"), GTK_RESPONSE_CANCEL,
		/* TRANSLATORS: guided measurement: stop it before the end */
		_("_Stop"), GTK_RESPONSE_ACCEPT, NULL);
	gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_CANCEL);
	struct stop_question *q = g_new(struct stop_question, 1);
	q->w = ui->w;
	q->ui = ui;
	tg_dialog_open(d, stop_answered, q, g_free);
}

/* The end: the run, on hold, is closed into its tab, once. The window stays
 * as it is: the measurement no longer controls the run. */
static void keep_run(struct guided_ui *ui)
{
	struct main_window *w = ui->w;
	if(ui->g.state != GUIDED_DONE) return;
	ui->g.state = GUIDED_CANCELLED;
	w->guided_hold = 0;
	interface_close_run(w);
	interface_update_sensitivity(w);
}

static void handle_finish(struct guided_ui *ui)
{
	keep_run(ui);
	tg_window_destroy(ui->window);
}

/* The last step: the session saved, the report exported, with the run in its tab */
static void handle_save_session(struct guided_ui *ui)
{
	keep_run(ui);
	g_action_activate(G_ACTION(ui->w->save_action), NULL); // File > Save
}

static void handle_export(struct guided_ui *ui)
{
	keep_run(ui);
	report_dialog_open(ui->w);
}

/* The picture of the position, "Position 2 of 5" and the position, large */
static void add_step_heading(struct guided_ui *ui, GtkWidget *box)
{
	int position = guided_position(&ui->g);
	GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
	GtkWidget *text = gtk_box_new(GTK_ORIENTATION_VERTICAL, TG_SPACE_SM);
	gtk_widget_set_valign(text, GTK_ALIGN_CENTER);
	if(watch_position_code(position))
		tg_box_pack(GTK_BOX(row), tg_position_picture(position, STEP_PICTURE_SIZE), FALSE, FALSE, 0);
	tg_box_pack(GTK_BOX(row), text, TRUE, TRUE, 0);
	tg_box_pack(GTK_BOX(box), row, FALSE, FALSE, 0);
	/* TRANSLATORS: guided measurement: step of the sequence, "Position 2 of 5" */
	gchar *step = g_strdup_printf(_("Position %d of %d"), ui->g.step + 1, guided_steps(&ui->g));
	add_labelf(text, "<b>%s</b>", step);
	g_free(step);
	add_labelf(text, "<big><b>%s</b></big>", watch_position_label(position));
}

static void build_place(struct guided_ui *ui, GtkWidget *box)
{
	add_step_heading(ui, box);
	add_labelf(box, "%s",
		ui->g.step == 0
			? _("Place the watch in this position, then start measuring.")
			: _("The previous position is measured. Turn the watch to this position, then start "
			    "measuring."));
	add_labelf(box, "<small>%s</small>",
		_("The run is on hold: nothing is recorded until you "
		  "start the position."));
	add_sequence(ui, box);
	GtkWidget *buttons = button_row(box);
	add_button(buttons, _("_Stop…"), G_CALLBACK(handle_stop), ui);
	GtkWidget *start = add_button(
		buttons, _("Start _measuring now"), G_CALLBACK(handle_start_position), ui);
	gtk_window_set_default_widget(GTK_WINDOW(ui->window), start);
	ui->action_button = start;
}

/* The time left of the settling or of the measurement, in place */
static void update_progress(struct guided_ui *ui)
{
	struct main_window *w = ui->w;
	const struct trend *t = live_trend(w);
	if(!ui->status_label || !t) return;
	gint64 now = audio_clock_us();
	char a[32], b[32];
	gchar *text;
	double fraction;
	if(ui->g.state == GUIDED_SETTLING) {
		double left = (t->settling_until_us - now) / 1e6;
		format_duration(a, sizeof(a), left > 0 ? ceil(left) : 0);
		/* TRANSLATORS: guided measurement; %s is the time left, "0:25" */
		text = g_strdup_printf(_("Settling: %s left"), a);
		fraction = ui->g.settling_s > 0 ? 1 - left / ui->g.settling_s : 1;
	} else {
		double done = guided_measured_s(&ui->g, t), target = guided_target_s(&ui->g);
		format_duration(a, sizeof(a), target - done > 0 ? target - done : 0);
		format_duration(b, sizeof(b), done);
		/* TRANSLATORS: guided measurement: the first %s is the time left, the second
		 * the time measured so far */
		text = g_strdup_printf(_("Measuring: %s left (%s measured)"), a, b);
		fraction = target > 0 ? done / target : 1;
	}
	gtk_label_set_text(GTK_LABEL(ui->status_label), text);
	g_free(text);
	gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(ui->progress), CLAMP(fraction, 0, 1));
	gtk_label_set_text(GTK_LABEL(ui->signal_label),
		guided_waiting_signal(&ui->g, now) ? _("No signal: the measurement waits for it.")
						   : "");
}

/* Pause and Continue: the same as Record/Pause in the main window */
static void handle_pause(struct guided_ui *ui)
{
	interface_toggle_pause(ui->w);
}

static void build_measure(struct guided_ui *ui, GtkWidget *box)
{
	add_step_heading(ui, box);
	ui->status_label = add_label(box, "");
	ui->progress = gtk_progress_bar_new();
	tg_box_pack(GTK_BOX(box), ui->progress, FALSE, FALSE, 0);
	ui->signal_label = add_label(box, "");
	add_labelf(box, "<small>%s</small>", _("Leave the watch undisturbed."));
	add_sequence(ui, box);
	GtkWidget *buttons = button_row(box);
	add_button(buttons, _("_Stop…"), G_CALLBACK(handle_stop), ui);
	/* TRANSLATORS: guided measurement: pause the position, for a phone call or to touch the watch */
	add_button(buttons, _("_Pause"), G_CALLBACK(handle_pause), ui);
	update_progress(ui);
}

/* The run paused during a position: what is measured is kept, and its time
 * does not advance */
static void build_paused(struct guided_ui *ui, GtkWidget *box)
{
	add_step_heading(ui, box);
	char measured[32];
	format_duration(measured, sizeof(measured), guided_measured_s(&ui->g, live_trend(ui->w)));
	/* TRANSLATORS: guided measurement; %s is the time measured in the position, "1:20" */
	gchar *text = g_strdup_printf(
		_("Paused: the time of this position does not advance. The %s already measured are kept."),
		measured);
	add_labelf(box, "%s", text);
	g_free(text);
	add_labelf(box, "<small>%s</small>",
		_("Continue when the watch is back in place: the position settles again, then "
		  "its measurement goes on."));
	add_sequence(ui, box);
	GtkWidget *buttons = button_row(box);
	add_button(buttons, _("_Stop…"), G_CALLBACK(handle_stop), ui);
	GtkWidget *go_on = add_button(buttons, _("_Continue"), G_CALLBACK(handle_pause), ui);
	gtk_window_set_default_widget(GTK_WINDOW(ui->window), go_on);
	ui->action_button = go_on;
}

static void build_done(struct guided_ui *ui, GtkWidget *box)
{
	add_labelf(box, "<big><b>%s</b></big>", _("All the positions are measured"));
	add_labelf(box, "%s",
		_("The run is closed into its tab, with the evaluation in the PDF report. Save "
		  "the session and export the report now, or later from the File menu."));
	struct positional_eval e;
	if(positional_evaluate(live_trend(ui->w), &e)) positional_build_evaluation(box, &e);
	char *note = g_markup_printf_escaped("<small>%s</small>", positional_disclaimer());
	tg_add_class(add_label(box, note), TG_CLASS_DIM);
	g_free(note);
	GtkWidget *buttons = button_row(box);
	/* TRANSLATORS: guided measurement, at the end: File > Save */
	add_button(buttons, _("_Save session"), G_CALLBACK(handle_save_session), ui);
	/* TRANSLATORS: guided measurement, at the end: File > Export report */
	add_button(buttons, _("_Export report…"), G_CALLBACK(handle_export), ui);
	ui->action_button = add_button(buttons, _("_Close"), G_CALLBACK(handle_finish), ui);
}

static void build_cancelled(struct guided_ui *ui, GtkWidget *box)
{
	add_labelf(box, "<big><b>%s</b></big>", _("The guided measurement stopped"));
	if(ui->g.cancel == GUIDED_CANCEL_RESET)
		add_labelf(box, "%s",
			_("The Trend started over, because a setting of the measurement "
			  "changed or Reset was pressed: the positions measured are lost. The run goes on "
			  "recording."));
	else
		add_labelf(box, "%s",
			_("The run ended, because it was stopped or another session "
			  "was started or opened."));
	GtkWidget *buttons = button_row(box);
	ui->action_button = add_button(buttons, _("_Close"), G_CALLBACK(handle_close), ui);
}

static void rebuild(struct guided_ui *ui)
{
	// GTK 4 keeps the default button after it is removed
	gtk_window_set_default_widget(GTK_WINDOW(ui->window), NULL);
	container_clear(ui->box);
	ui->preset_combo = ui->minutes_spin = ui->settling_spin = NULL;
	ui->positions_box = ui->total_label = ui->run_label = ui->start_button = NULL;
	ui->status_label = ui->progress = ui->signal_label = NULL;
	ui->action_button = NULL;
	switch(ui->g.state) {
	case GUIDED_CONFIG: build_config(ui, ui->box); break;
	case GUIDED_PLACE: build_place(ui, ui->box); break;
	case GUIDED_SETTLING:
	case GUIDED_MEASURING: build_measure(ui, ui->box); break;
	case GUIDED_PAUSED: build_paused(ui, ui->box); break;
	case GUIDED_DONE: build_done(ui, ui->box); break;
	case GUIDED_CANCELLED: build_cancelled(ui, ui->box); break;
	}
	tg_show_all(ui->box);
}

/* ---- With the program ---- */

int guided_window_active(const struct main_window *w)
{
	return w->guided_ui && guided_active(&w->guided_ui->g);
}

int guided_window_can_pause(const struct main_window *w)
{
	if(!w->guided_ui) return 0;
	enum guided_state s = w->guided_ui->g.state;
	return s == GUIDED_SETTLING || s == GUIDED_MEASURING || s == GUIDED_PAUSED;
}

void guided_window_update(struct main_window *w)
{
	struct guided_ui *ui = w->guided_ui;
	if(!ui) return;
	if(ui->g.state == GUIDED_CONFIG) {
		config_changed(ui); // the run in progress may have got readings
		return;
	}
	if(!guided_active(&ui->g)) return;
	enum guided_state before = ui->g.state;
	// The run paused or going on (Record/Pause, here or in the main window)
	int changed = w->run_paused ? guided_pause(&ui->g)
				    : guided_resume(&ui->g, live_trend(w), audio_clock_us());
	changed |= guided_update(&ui->g, live_trend(w), audio_clock_us(), w->recording, w->run_number);
	if(!changed) {
		if(ui->g.state == GUIDED_SETTLING || ui->g.state == GUIDED_MEASURING)
			update_progress(ui);
		return;
	}
	switch(ui->g.state) {
	case GUIDED_PLACE:
		enter_place(ui); // the next position
		break;
	case GUIDED_DONE: w->guided_hold = 1; break;
	case GUIDED_CANCELLED:
		w->guided_hold = 0; // the run, if any, records as usual
		break;
	default: break;
	}
	// From settling to measuring the layout stays; any other step is built anew
	if(before == GUIDED_SETTLING && ui->g.state == GUIDED_MEASURING)
		update_progress(ui);
	else
		rebuild(ui);
	interface_update_sensitivity(w);
	/* A position measured (or the measurement over): the window comes to the
	 * front with the focus on what to press next, so that the user sees it and
	 * Enter starts the next position */
	if(ui->action_button) {
		gtk_window_present(GTK_WINDOW(ui->window));
		gtk_widget_grab_focus(ui->action_button);
	}
}

/* The window closed by its title bar: as Stop while measuring, as Close otherwise */
static gboolean window_delete(GtkWindow *window, struct guided_ui *ui)
{
	UNUSED(window);
	if(ui->g.state == GUIDED_DONE)
		handle_finish(ui);
	else if(guided_active(&ui->g))
		handle_stop(ui);
	else
		handle_close(ui);
	return TRUE;
}

static void window_destroyed(GtkWidget *window, struct guided_ui *ui)
{
	UNUSED(window);
	struct main_window *w = ui->w;
	// Also when the program quits during the measurement
	w->guided_hold = 0;
	w->guided_ui = NULL;
	g_free(ui);
	if(!gtk_widget_in_destruction(w->window)) interface_update_sensitivity(w);
}

void guided_window_open(struct main_window *w)
{
	if(w->guided_ui) {
		gtk_window_present(GTK_WINDOW(w->guided_ui->window));
		return;
	}
	struct guided_ui *ui = g_new0(struct guided_ui, 1);
	ui->w = w;
	guided_init(&ui->g, w->guided_preset, w->guided_minutes, w->settling_seconds);
	w->guided_ui = ui;

	GtkWidget *window = gtk_window_new();
	ui->window = window;
	/* TRANSLATORS: title of the window of Tools > Guided measurement */
	gtk_window_set_title(GTK_WINDOW(window), _("Guided measurement"));
	gtk_window_set_transient_for(GTK_WINDOW(window), GTK_WINDOW(w->window));
	gtk_window_set_destroy_with_parent(GTK_WINDOW(window), TRUE);
	g_signal_connect(window, "close-request", G_CALLBACK(window_delete), ui);
	g_signal_connect(window, "destroy", G_CALLBACK(window_destroyed), ui);

	ui->box = gtk_box_new(GTK_ORIENTATION_VERTICAL, TG_SPACE_SM);
	tg_set_margin(ui->box, TG_SPACE_LG);
	tg_container_add(window, ui->box);
	rebuild(ui);
	tg_show_all(window);
}
