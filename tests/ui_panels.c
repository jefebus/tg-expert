/* The graphs, the notes and the help, used as a person would (see ui_harness.h): choosing and
 * deleting a range of the Trend (TG-45), the paperstrip, the pages of the algorithm, the panel
 * of the project and its notes, the manual and About. */
#include <glib/gstdio.h>

#include "ui_harness.h"

static void show_page(struct output_panel *op, const char *name)
{
	gtk_stack_set_visible_child_full(GTK_STACK(op->right_stack), name, GTK_STACK_TRANSITION_TYPE_NONE);
	ui_settle();
}

static const char *page(struct output_panel *op)
{
	return gtk_stack_get_visible_child_name(GTK_STACK(op->right_stack));
}

/* ---- The Trend ---- */

/* Where the time t (s since the start) is on the graphs, as they are drawn */
static double x_at(struct output_panel *op, double t)
{
	GtkWidget *area = op->trend_drawing_area;
	int font = gtk_widget_get_allocated_width((GtkWidget *)gtk_widget_get_root(area)) / 90;
	struct trend_render_options o = {.span_s = op->trend_span_s, .font = MAX(font, 12)};
	struct trend_time_axis axis;
	CHECK(render_trend_time_axis(op->trend, ui_width(area), &o, &axis));
	return axis.gx + (t - axis.t0) * axis.gw / (axis.t1 - axis.t0);
}

static void select_range(struct output_panel *op, double from, double to)
{
	ui_drag(op->trend_drawing_area, x_at(op, from), x_at(op, to));
}


static void test_trend_range(struct main_window *w)
{
	struct output_panel *live = w->active_panel;
	GtkWidget *area = live->trend_drawing_area;
	show_page(live, "trend");
	ui_drag(area, 100, 200); // no readings: nothing to choose
	CHECK(!live->trend_selection);
	ui_signal(w);
	ui_readings(w, 30, 2, 280); // a minute, then one far too fast, then another like the first
	ui_readings(w, 30, 100, 280);
	ui_readings(w, 30, 2, 280);
	CHECK(live->trend->count == 90);
	CHECK_SHOWN(live->panel, "Drag across the graphs to select a range");
	CHECK(!gtk_widget_get_sensitive(live->trend_delete_button));

	/* A drag, in either direction, shades the range; a click or Escape forgets it */
	guint plain = ui_picture(area);
	select_range(live, 100.5, 30.5); // not on a reading, which the rounding could leave out
	CHECK_SHOWN(live->panel, "Selected 0:30 to 1:40: 35 readings");
	CHECK(ui_picture(area) != plain && gtk_widget_get_sensitive(live->trend_delete_button));
	CHECK(ui_mouse(area, GDK_BUTTON_PRESS, x_at(live, 50)));
	CHECK(ui_mouse(area, GDK_BUTTON_RELEASE, x_at(live, 50) + 1));
	CHECK_SHOWN(live->panel, "Drag across the graphs to select a range");
	CHECK(!ui_mouse(area, GDK_MOTION_NOTIFY, x_at(live, 80))); // without the button
	CHECK(!live->trend_selection);
	select_range(live, 20, 40);
	CHECK(ui_key(area, GDK_KEY_Escape) && !live->trend_selection);
	CHECK(!ui_key(area, GDK_KEY_Escape)); // nothing left to forget
	CHECK(ui_picture(area) == plain);

	/* Deleting it asks, and cuts it out */
	double t0 = live->trend->samples[30].t - 1, t1 = live->trend->samples[59].t + 1;
	select_range(live, t0, t1);
	ui_expect("Delete 30 readings of the Trend?", GTK_RESPONSE_CANCEL);
	ui_click(live->trend_delete_button);
	CHECK(live->trend->count == 90 && live->trend_selection);
	double length = trend_elapsed(live->trend);
	ui_expect("Delete 30 readings of the Trend?", GTK_RESPONSE_ACCEPT);
	ui_click(live->trend_delete_button);
	CHECK_DIALOGS_DONE();
	CHECK(live->trend->count == 60 && !live->trend_selection);
	CHECK(fabs(trend_stats_mean(&live->trend->rate) - 2) < 0.01);
	CHECK(fabs(length - trend_elapsed(live->trend) - 60) < 2);
	CHECK(session_is_modified(w));

	/* The run goes on after it. A new Trend has nothing chosen. */
	ui_readings(w, 1, 2, 280);
	CHECK(live->trend->count == 61);
	select_range(live, 10, 30);
	ui_click(ui_button(live->trend_page, "Reset"));
	CHECK(live->trend->count == 0 && !live->trend_selection);
	CHECK(!gtk_widget_get_sensitive(live->trend_delete_button));
}

static void test_trend_range_of_run(struct main_window *w)
{
	ui_signal(w);
	ui_readings(w, 10, 2, 280);
	ui_advance(w, 60); // a silence
	ui_readings(w, 10, 2, 280);
	ui_click(w->record_button);
	struct output_panel *run = ui_select_tab(w, 1);
	show_page(run, "trend");
	CHECK(run->trend->count == 20 && trend_elapsed(run->trend) > 90);

	/* From the Edit menu: it is enabled when there is something chosen */
	CHECK(!ui_menu_enabled(w, "Delete selected range"));
	select_range(run, run->trend->samples[9].t + 4, run->trend->samples[10].t - 4);
	CHECK_SHOWN(run->panel, ": no readings");
	ui_expect("Delete this range of the Trend, which has no readings?", GTK_RESPONSE_ACCEPT);
	ui_menu(w, "Delete selected range");
	CHECK_DIALOGS_DONE();
	CHECK(run->trend->count == 20 && trend_elapsed(run->trend) < 60);

	select_range(run, run->trend->samples[4].t - 0.9, run->trend->samples[4].t + 0.9);
	CHECK_SHOWN(run->panel, ": 1 reading\n");
	ui_expect("Delete 1 reading of the Trend?", GTK_RESPONSE_ACCEPT);
	ui_click(run->trend_delete_button);
	CHECK_DIALOGS_DONE();
	CHECK(run->trend->count == 19);

	/* Not on the live Trend while calibrating */
	ui_select_tab(w, 0);
	ui_click(w->record_button);
	ui_readings(w, 10, 2, 280);
	show_page(w->active_panel, "trend");
	select_range(w->active_panel, 5, 15);
	CHECK(gtk_widget_get_sensitive(w->active_panel->trend_delete_button));
	ui_menu(w, "Start calibration");
	CHECK(!gtk_widget_get_sensitive(w->active_panel->trend_delete_button));
}

/* The combo box inside root that offers this text */
static GtkComboBox *combo_with(GtkWidget *root, const char *id, const char *text)
{
	GtkWidget *combo;
	for(int n = 0; (combo = ui_nth(root, GTK_TYPE_COMBO_BOX, n)); n++) {
		if(!GTK_IS_COMBO_BOX_TEXT(combo)) continue;
		gchar *before = g_strdup(gtk_combo_box_get_active_id(GTK_COMBO_BOX(combo)));
		gtk_combo_box_set_active_id(GTK_COMBO_BOX(combo), id);
		gchar *shown = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(combo));
		int found = !g_strcmp0(shown, text);
		gtk_combo_box_set_active_id(GTK_COMBO_BOX(combo), before);
		g_free(before);
		g_free(shown);
		if(found) return GTK_COMBO_BOX(combo);
	}
	fprintf(stderr, "no combo box with \"%s\"\n", text);
	exit(1);
}

static const char *active(GtkWidget *combo)
{
	return gtk_combo_box_get_active_id(GTK_COMBO_BOX(combo));
}

static void test_trend_view(struct main_window *w)
{
	struct output_panel *live = w->active_panel;
	ui_signal(w);
	ui_readings(w, 10, 30, 280);
	ui_advance(w, 2 * 3600);
	ui_readings(w, 10, 5, 280);
	show_page(live, "trend");
	guint all = ui_picture(live->trend_drawing_area);
	gtk_combo_box_set_active_id(combo_with(live->trend_page, "10", "±10 s/d"), "10");
	guint fixed = ui_picture(live->trend_drawing_area);
	CHECK(live->trend_rate_range == 10 && fixed != all);

	/* The span and the range of the beat error are shared with the correlations */
	gtk_combo_box_set_active_id(GTK_COMBO_BOX(live->trend_span_combo), "3600");
	CHECK(live->trend_span_s == 3600 && !strcmp(active(live->correlation_span_combo), "3600"));
	CHECK(ui_picture(live->trend_drawing_area) != fixed);
	gtk_combo_box_set_active_id(GTK_COMBO_BOX(live->trend_be_combo), "1");
	CHECK(live->trend_be_range == 1 && !strcmp(active(live->correlation_be_combo), "1"));
	show_page(live, "correlations");
	guint hour = ui_picture(live->correlation_areas[0]);
	gtk_combo_box_set_active_id(GTK_COMBO_BOX(live->correlation_span_combo), "0");
	gtk_combo_box_set_active_id(GTK_COMBO_BOX(live->correlation_be_combo), "2");
	CHECK(live->trend_span_s == 0 && !strcmp(active(live->trend_span_combo), "0"));
	CHECK(live->trend_be_range == 2 && !strcmp(active(live->trend_be_combo), "2"));
	CHECK(ui_picture(live->correlation_areas[0]) != hour);

	/* Settling, from the next position */
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(live->settling_spin), 20);
	CHECK(w->settling_seconds == 20);
	gtk_combo_box_set_active(GTK_COMBO_BOX(w->snapshot_position_combo), POS_DU);
	gtk_combo_box_set_active(GTK_COMBO_BOX(w->snapshot_position_combo), POS_DD);
	CHECK_SHOWN(live->panel, "Settling: 20 s remaining");
	ui_advance(w, 21);
	op_update_settling_status(live);
	CHECK_NOT_SHOWN(live->panel, "remaining");
}

/* ---- The paperstrip ---- */

/* How many are on the strip */
static int beats(const struct output_panel *op)
{
	int n = 0;
	for(int i = 0; i < op->snst->events_count; i++)
		n += op->snst->events[i] != 0;
	return n;
}

static void test_paperstrip(struct main_window *w)
{
	ui_signal(w);
	ui_play(w, 5);
	ui_readings(w, 2, 0, 280);
	ui_click(w->snapshot_button);
	struct output_panel *op = ui_select_tab(w, 1); // still: nothing moves it but its buttons
	GtkWidget *strip = op->paperstrip_drawing_area;
	struct snapshot *s = op->snst;
	double beat = s->sample_rate * 3600 / s->guessed_bph;

	/* The zoom has its levels, and ends */
	ui_click(ui_button(op->panel, "1x"));
	guint plain = ui_picture(strip);
	ui_click(ui_button(op->panel, "Zoom in"));
	CHECK(s->trace_zoom == 2 && ui_picture(strip) != plain);
	for(int i = 0; i < 5; i++)
		ui_click(ui_button(op->panel, "Zoom in"));
	CHECK(s->trace_zoom == 8);
	for(int i = 0; i < 8; i++)
		ui_click(ui_button(op->panel, "Zoom out"));
	CHECK(s->trace_zoom == 0.25);
	ui_click(ui_button(op->panel, "1x"));
	CHECK(s->trace_zoom == 1);

	/* A step to each side, always within a beat */
	ui_click(ui_button(op->panel, "Center"));
	double center = s->trace_centering;
	CHECK(center >= 0 && center < beat);
	double age = beat * ceil((double)s->timestamp / beat) - (double)s->events[s->events_wp];
	CHECK(fabs(fmod(age + center, beat) - beat / 2) < 1e-3); // where the last beat is drawn
	ui_click(ui_button(op->panel, "Move the trace to the right"));
	double step = fmod(s->trace_centering - center + beat, beat);
	CHECK(step > 0 && step < beat / 2);
	ui_click(ui_button(op->panel, "Move the trace to the left"));
	CHECK(fabs(s->trace_centering - center) < 1e-6);
	for(int i = 0; i < 100; i++) {
		g_signal_emit_by_name(ui_button(op->panel, "Move the trace to the left"), "clicked");
		CHECK(s->trace_centering >= 0 && s->trace_centering < beat);
	}
	ui_click(ui_button(op->panel, "Center"));
	CHECK(fabs(s->trace_centering - center) < 1e-6);

	/* Clear, on the real-time tab only. The marks are a setting. */
	ui_select_tab(w, 0);
	struct output_panel *live = w->active_panel;
	CHECK(beats(live) > 20);
	ui_click(live->clear_button);
	ui_cycle(w);
	CHECK(beats(live) <= 4); // only the last period is looked for again
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(live->paperstrip_tick_spin), 5);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(live->paperstrip_window_spin), 120);
	CHECK(w->paperstrip_tick_seconds == 5 && w->paperstrip_window_seconds == 120);
}

static void test_paperstrip_again(struct main_window *w)
{
	struct output_panel *live = w->active_panel;
	CHECK(gtk_spin_button_get_value(GTK_SPIN_BUTTON(live->paperstrip_tick_spin)) == 5);
	CHECK(gtk_spin_button_get_value(GTK_SPIN_BUTTON(live->paperstrip_window_spin)) == 120);
}

/* ---- The stages of the algorithm, shown with its configuration ---- */

static void test_algorithm_pages(struct main_window *w)
{
	struct output_panel *live = w->active_panel;
	show_page(live, "trend");
	ui_menu(w, "Algorithm configuration…");
	CHECK(w->algorithm_dialog && !strcmp(page(live), "algorithm-debug"));
	CHECK(!gtk_widget_get_visible(live->right_switcher));
	guint waiting = ui_picture(live->debug_signal_area);
	ui_signal(w);
	ui_cycle(w);
	CHECK(live->snst->pb && live->snst->pb->trace);

	/* Each layer, the time shown and where it starts change the graph */
	guint shown = ui_picture(live->debug_signal_area);
	CHECK(shown != waiting);
	tg_toggle_set(live->debug_layers[TRACE_RAW], FALSE);
	guint fewer = ui_picture(live->debug_signal_area);
	CHECK(fewer != shown);
	gtk_combo_box_set_active_id(GTK_COMBO_BOX(live->debug_span), "50");
	guint closer = ui_picture(live->debug_signal_area);
	CHECK(closer != fewer);
	gtk_range_set_value(GTK_RANGE(live->debug_position), 80);
	CHECK(ui_picture(live->debug_signal_area) != closer);
	guint tic = ui_picture(live->debug_fold_area[0]);
	tg_toggle_set(live->debug_layers[TRACE_STAGE_COUNT], FALSE);
	CHECK(ui_picture(live->debug_fold_area[0]) != tic);
	guint lag = ui_picture(live->debug_drawing_area);
	tg_toggle_set(live->debug_layers[TRACE_STAGE_COUNT + 4], FALSE);
	CHECK(ui_picture(live->debug_drawing_area) != lag);

	/* Closed, the page that was there is back */
	gtk_window_destroy(GTK_WINDOW(w->algorithm_dialog));
	ui_settle();
	CHECK(!w->algorithm_dialog && !strcmp(page(live), "trend"));
	CHECK(gtk_widget_get_visible(live->right_switcher));
}

/* ---- The panel of the project and its notes ---- */

enum {
	TITLE,
	REFERENCE,
	OWNER,
	SERVICE
};

static GtkWidget *field(struct main_window *w, int n)
{
	return ui_nth(notes_panel_widget(w->notes), GTK_TYPE_ENTRY, n);
}

/* The text of the field replaced, with one "changed", as GTK 3 did: GTK 4 empties the field first,
 * with a "changed" of its own */
static void type(struct main_window *w, int n, const char *text)
{
	GtkWidget *entry = field(w, n);
	guint changed = g_signal_lookup("changed", GTK_TYPE_EDITABLE);
	g_signal_handlers_block_matched(entry, G_SIGNAL_MATCH_ID, changed, 0, NULL, NULL, NULL);
	gtk_editable_delete_text(GTK_EDITABLE(entry), 0, -1);
	g_signal_handlers_unblock_matched(entry, G_SIGNAL_MATCH_ID, changed, 0, NULL, NULL, NULL);
	int position = 0;
	if(*text)
		gtk_editable_insert_text(GTK_EDITABLE(entry), text, -1, &position);
	else
		g_signal_emit_by_name(entry, "changed");
}

static int in_red(GtkWidget *entry)
{
	return gtk_widget_has_css_class(entry, "error");
}

static GtkTextBuffer *notes(struct main_window *w, int n)
{
	return gtk_text_view_get_buffer(
		GTK_TEXT_VIEW(ui_nth(notes_panel_widget(w->notes), GTK_TYPE_TEXT_VIEW, n)));
}

static void write_notes(struct main_window *w, int n, const char *text)
{
	GtkTextIter end;
	gtk_text_buffer_get_end_iter(notes(w, n), &end);
	gtk_text_buffer_insert(notes(w, n), &end, text, -1);
}

static void check_notes(struct main_window *w, int n, const char *expected)
{
	gchar *text;
	g_object_get(notes(w, n), "text", &text, NULL);
	CHECK(!strcmp(text, expected));
	g_free(text);
}

enum {
	GENERAL,
	MEASUREMENT
};

/* It has no text */
static GtkWidget *hide_button(GtkWidget *panel)
{
	for(int n = 0;; n++) {
		GtkWidget *button = ui_nth(panel, GTK_TYPE_BUTTON, n);
		CHECK(button);
		int found = !g_strcmp0(gtk_widget_get_tooltip_text(button), "Hide the panel");
		if(found) return button;
	}
}

static void test_notes(struct main_window *w)
{
	GtkWidget *panel = notes_panel_widget(w->notes);
	CHECK(!gtk_widget_get_visible(panel)); // until it is asked for
	ui_menu(w, "Project and notes panel");
	CHECK(gtk_widget_get_visible(panel));

	/* What is typed is in the session at once */
	CHECK(!session_is_modified(w));
	type(w, TITLE, "Service 12");
	type(w, REFERENCE, "R-7");
	type(w, OWNER, "Somebody");
	CHECK_TEXT(w->project.title, "Service 12");
	CHECK_TEXT(w->project.project_reference, "R-7");
	CHECK_TEXT(w->project.owner, "Somebody");
	CHECK(session_is_modified(w));
	CHECK_TEXT(gtk_window_get_title(GTK_WINDOW(w->window)), "Service 12");
	type(w, REFERENCE, "");
	CHECK(!w->project.project_reference);

	/* A date that is not one stays out, in red */
	type(w, SERVICE, "2025-04");
	CHECK_TEXT(w->project.last_service_date, "2025-04");
	type(w, SERVICE, "2025-13");
	CHECK(in_red(field(w, SERVICE)) && !strcmp(w->project.last_service_date, "2025-04"));
	type(w, SERVICE, "2025-12");
	CHECK(!in_red(field(w, SERVICE)) && !strcmp(w->project.last_service_date, "2025-12"));

	/* So does a text too long for the file: the limit is in bytes */
	GString *s = g_string_new(NULL);
	for(int i = 0; i < PROJECT_FIELD_MAX; i++)
		g_string_append(s, "ñ");
	type(w, OWNER, s->str);
	CHECK(in_red(field(w, OWNER)) && !strcmp(w->project.owner, "Somebody"));
	type(w, OWNER, "Other");
	CHECK(!in_red(field(w, OWNER)) && !strcmp(w->project.owner, "Other"));
	g_string_free(s, TRUE);

	write_notes(w, GENERAL, "Worn crown.");
	CHECK_TEXT(w->project.notes, "Worn crown.");
	gchar *book = g_strnfill(PROJECT_NOTES_MAX, 'x');
	write_notes(w, GENERAL, book); // it does not fit: refused whole
	g_free(book);
	check_notes(w, GENERAL, "Worn crown.");

	/* The notes of the run in progress go with it to its tab; each tab shows its own */
	ui_signal(w);
	write_notes(w, MEASUREMENT, "Full wind");
	CHECK_TEXT(w->run_notes, "Full wind");
	ui_click(w->snapshot_button);
	ui_select_tab(w, 1);
	check_notes(w, MEASUREMENT, "");
	write_notes(w, MEASUREMENT, "Magnetised?");
	ui_select_tab(w, 0);
	check_notes(w, MEASUREMENT, "Full wind");
	ui_click(w->record_button);
	check_notes(w, MEASUREMENT, "");
	struct output_panel *run = ui_select_tab(w, 1);
	CHECK(run->snst->saved_state);
	check_notes(w, MEASUREMENT, "Full wind");
	CHECK_TEXT(ui_select_tab(w, 2)->snst->notes, "Magnetised?");

	/* A new session has none of it */
	ui_expect("Save the changes to the current session?", GTK_RESPONSE_REJECT);
	ui_menu(w, "New session");
	CHECK(!strcmp(gtk_editable_get_text(GTK_EDITABLE(field(w, TITLE))), "") && !w->project.title);
	check_notes(w, GENERAL, "");
	check_notes(w, MEASUREMENT, "");

	/* Its width: wider to the left, with a minimum. It is remembered, as if it is shown. */
	GtkWidget *grip = gtk_widget_get_first_child(panel);
	CHECK(gtk_widget_has_css_class(grip, "notes-grip"));
	int before, after;
	gtk_widget_get_size_request(panel, &before, NULL);
	CHECK(!ui_mouse(grip, GDK_MOTION_NOTIFY, 400)); // without the button
	ui_drag(grip, 500, 5000);
	gtk_widget_get_size_request(panel, &after, NULL);
	CHECK(after == 240 && before > after);
	ui_drag(grip, 500, 440);
	gtk_widget_get_size_request(panel, &after, NULL);
	CHECK(after == 300);
	ui_click(hide_button(panel));
	CHECK(!gtk_widget_get_visible(panel));
	CHECK(!ui_menu_checked(w, "Project and notes panel"));
	ui_menu(w, "Project and notes panel");
	CHECK(gtk_widget_get_visible(panel));
	save_config(w);
}

static void test_notes_again(struct main_window *w)
{
	GtkWidget *panel = notes_panel_widget(w->notes);
	int width;
	gtk_widget_get_size_request(panel, &width, NULL);
	CHECK(gtk_widget_get_visible(panel) && width == 300);
	CHECK(ui_menu_checked(w, "Project and notes panel"));
}

/* ---- Help ---- */

static void test_help(struct main_window *w)
{
	/* The manual installed, or the page where it is */
	ui_menu(w, "User manual");
	CHECK(ui_shown_uri);
	CHECK(!strcmp(ui_shown_uri, MANUAL_URL) ||
		(g_str_has_prefix(ui_shown_uri, "file://") && strstr(ui_shown_uri, "tg-expert-manual")));
	ui_show_uri_fails = 1;
	ui_expect("Could not open the manual", GTK_RESPONSE_CLOSE);
	ui_menu(w, "User manual");
	ui_show_uri_fails = 0;
	CHECK_DIALOGS_DONE();

	ui_menu(w, "About tg-expert");
	GtkWidget *about = ui_window("About tg-expert");
	CHECK(about);
	CHECK(!strcmp(gtk_about_dialog_get_version(GTK_ABOUT_DIALOG(about)), VERSION));
	gtk_widget_set_visible(about, FALSE);
}

int main(void)
{
	ui_init();
	ui_run("a range of the Trend", test_trend_range);
	ui_run("a range of the Trend of a run", test_trend_range_of_run);
	ui_run("what the Trend shows", test_trend_view);
	ui_run("paperstrip", test_paperstrip);
	ui_run_again("paperstrip, started again", test_paperstrip_again);
	ui_run("stages of the algorithm", test_algorithm_pages);
	ui_run("project and notes", test_notes);
	ui_run_again("project and notes, started again", test_notes_again);
	ui_run("help", test_help);
	ui_finish();
	return 0;
}
