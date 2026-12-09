/*
    tg-expert
    Copyright (C) 2026 jefebus

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 2 as
    published by the Free Software Foundation.
*/

/* TG-16: File > Export report. The contents are chosen in a tree of check
 * boxes, run by run as the tabs show them (the newest first): for each run
 * its Trends, its final state and its snapshots; then the current state, the
 * snapshots of older files without a run, the table of the runs, colour or
 * monochrome and whether the owner is included. When Export is pressed the
 * data is copied at once, so that the report shows one moment even while
 * the measurement goes on; then the file is chosen and written. The session
 * and its notes are not changed. */

#include "tg.h"

/* A run in the dialog, with the check boxes of its parts */
struct dialog_run {
	int number;
	const char *name; // given by the user (the tab's), or NULL
	int in_progress;  // the run being recorded (it has no tab yet)
	GtkWidget *tab;	  // the run's tab, NULL for the run in progress
	GtkWidget *check, *trends, *state;
	GtkWidget *children;		// box with the parts, sensitive while the run is checked
	GtkWidget **snaps, **snap_tabs; // newest first, as the tabs
	int snap_count;
};

static const char *tab_title(GtkWidget *tab)
{
	GtkLabel *label = g_object_get_data(G_OBJECT(tab), "tab-label");
	return label ? gtk_label_get_text(label) : _("Snapshot");
}

static void toggle_sensitive(GtkWidget *b, GtkWidget *target)
{
	gtk_widget_set_sensitive(target, tg_toggle_get(b));
}

/* Checked, and not inside an unchecked run or group */
static int chosen(GtkWidget *c)
{
	return c && gtk_widget_is_sensitive(c) &&
		tg_toggle_get(GTK_WIDGET(c));
}

static void message(
	struct main_window *w, GtkMessageType type, const char *text, const char *detail)
{
	tg_message(GTK_WINDOW(w->window), type, text, detail);
}

static GtkWidget *section_label(const char *text)
{
	return tg_heading_new(text);
}

static GtkWidget *check(
	GtkWidget *box, const char *label, int active, int available, const char *unavailable)
{
	GtkWidget *c = gtk_check_button_new_with_label(label);
	tg_toggle_set(GTK_WIDGET(c), active && available);
	if(!available) {
		gtk_widget_set_sensitive(c, FALSE);
		if(unavailable) gtk_widget_set_tooltip_text(c, unavailable);
	}
	tg_box_pack(GTK_BOX(box), c, FALSE, FALSE, 0);
	return c;
}

static struct report_measurement measurement_copy(const struct snapshot *s, const char *title)
{
	struct report_measurement m;
	m.snapshot = snapshot_clone((struct snapshot *)s);
	m.title = g_strdup(title);
	m.negative_span = waveform_negative_span(m.snapshot);
	return m;
}

/* "Run 2", or "Run 3 (in progress)", as in the notes panel. g_free(). */
static char *dialog_run_name(const struct dialog_run *r)
{
	char *name = r->number > 0 ? g_strdup_printf(_("Run %d"), r->number) : g_strdup(_("Run"));
	if(r->name && *r->name) {
		char *t = g_strdup_printf("%s %s", name, r->name);
		g_free(name);
		name = t;
	}
	if(!r->in_progress) return name;
	char *s = g_strdup_printf(_("%s (in progress)"), name);
	g_free(name);
	return s;
}

/* The run's part of the tree: its check box, and indented under it the
 * Trends, the final state and its snapshots */
static void add_run(GtkWidget *tree, struct dialog_run *r, int have_trend, int have_state)
{
	char *name = dialog_run_name(r);
	r->check = check(tree, name, 1, 1, NULL);
	g_free(name);
	r->children = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	gtk_widget_set_margin_start(r->children, 24);
	tg_box_pack(GTK_BOX(tree), r->children, FALSE, FALSE, 0);
	g_signal_connect(r->check, "toggled", G_CALLBACK(toggle_sensitive), r->children);
	/* TRANSLATORS: Export report dialog: the Trend page contents of a run */
	r->trends = check(r->children, _("Trends: statistics, graphs and correlations"), 1,
		have_trend, _("This run has no Trend readings."));
	/* TRANSLATORS: Export report dialog: the real-time tab at the end of a
	 * run. Checked by default only for runs without snapshots */
	r->state = check(r->children, r->in_progress ? _("State when exporting") : _("Final state"),
		r->snap_count == 0, have_state,
		_("There is no measurement with a waveform in this run."));
	for(int k = 0; k < r->snap_count; k++)
		r->snaps[k] = check(r->children, tab_title(r->snap_tabs[k]), 1, 1, NULL);
}

static int snapshot_order(const void *pa, const void *pb)
{
	const struct report_measurement *a = pa, *b = pb;
	if(a->snapshot->snap != b->snapshot->snap)
		return a->snapshot->snap < b->snapshot->snap ? -1 : 1;
	if(a->snapshot->wall_time != b->snapshot->wall_time)
		return a->snapshot->wall_time < b->snapshot->wall_time ? -1 : 1;
	return 0;
}

static int run_order(const void *pa, const void *pb)
{
	const struct report_run *a = pa, *b = pb;
	return a->number - b->number; // chronological
}

/* The chosen parts of a run, copied */
static void copy_run(
	struct main_window *w, const struct dialog_run *dr, struct report_run *run, int64_t now)
{
	memset(run, 0, sizeof(*run));
	run->number = dr->number;
	run->name = dr->name && *dr->name ? g_strdup(dr->name) : NULL;
	run->in_progress = dr->in_progress;
	run->snapshots_taken = dr->snap_count;
	char *name = dialog_run_name(dr);
	/* TRANSLATORS: PDF report: heading of the last state of a run; %s is
	 * "Run 2" or "Run 3 (in progress)" */
	char *title = g_strdup_printf(
		dr->in_progress ? _("%s: state when exporting") : _("%s: final state"), name);
	g_free(name);
	// The state is copied even when it is not shown: it has the run's notes
	struct snapshot *state = NULL;
	const struct trend *trend = NULL;
	if(dr->in_progress) {
		state = session_current_run(w); // already a copy
		if(state)
			run->state = (struct report_measurement){
				state, g_strdup(title), waveform_negative_span(state)};
		run->start = w->run_start;
		run->end = now;
		trend = w->active_panel->trend;
	} else {
		struct output_panel *op = g_object_get_data(G_OBJECT(dr->tab), "op-pointer");
		if(op) {
			run->state = measurement_copy(op->snst, title);
			run->start = op->snst->run_start;
			run->end = op->snst->wall_time;
			trend = op->trend;
		}
	}
	g_free(title);
	if(trend && trend->count) run->trend = trend_clone(trend);
	run->show_trends = chosen(dr->trends) && run->trend;
	run->show_state = chosen(dr->state) && run->state.snapshot;
	run->snapshots = g_new0(struct report_measurement, dr->snap_count + 1);
	for(int k = 0; k < dr->snap_count; k++) {
		if(!chosen(dr->snaps[k])) continue;
		struct output_panel *op =
			g_object_get_data(G_OBJECT(dr->snap_tabs[k]), "op-pointer");
		if(op)
			run->snapshots[run->snapshot_count++] =
				measurement_copy(op->snst, tab_title(dr->snap_tabs[k]));
	}
	qsort(run->snapshots, run->snapshot_count, sizeof(*run->snapshots), snapshot_order);
}

/* The Export report dialog while it is open, for its answer */
struct report_question {
	struct main_window *w;
	struct dialog_run *runs;
	int run_count;
	GtkWidget **others, **other_tabs;
	int other_count;
	GtkWidget *summary, *mono, *owner, *current;
	int current_ok;
	// Two runs side by side on the first page: indexes into runs, in the order recorded
	GtkWidget *compare, *compare_before, *compare_after;
	int *compare_runs, compare_count;
};

static void report_question_free(void *data)
{
	struct report_question *q = data;
	for(int k = 0; k < q->run_count; k++) {
		g_free(q->runs[k].snaps);
		g_free(q->runs[k].snap_tabs);
	}
	g_free(q->runs);
	g_free(q->compare_runs);
	g_free(q->others);
	g_free(q->other_tabs);
	g_free(q);
}

/* The report written to the file chosen; the copy is freed either way */
static void report_path_chosen(struct main_window *w, const char *path, int choice, void *data)
{
	UNUSED(choice);
	struct report_data *d = data;
	if(path) {
		gtk_widget_set_cursor_from_name(w->window, "wait");
		gdk_display_flush(gtk_widget_get_display(w->window));
		int result = report_write_pdf(path, d);
		gtk_widget_set_cursor(w->window, NULL);
		if(result == REPORT_ERROR_NO_PDF)
			message(w, GTK_MESSAGE_ERROR,
				_("This build cannot write PDF files: the Cairo PDF backend is not available."),
				NULL);
		else if(result)
			message(w, GTK_MESSAGE_ERROR,
				_("The report could not be written. The previous file, if any, was not changed."),
				path);
		else {
			char *uri = g_filename_to_uri(path, NULL, NULL);
			if(uri) gtk_recent_manager_add_item(gtk_recent_manager_get_default(), uri);
			g_free(uri);
		}
	}
	report_data_free(d);
	g_free(d);
}

/* The copy of the session, then the file it goes to */
static void report_write(struct main_window *w, struct report_data *d)
{
	// "YYYY-MM-DD project.pdf", or the watch name without a project name
	char day[16];
	snprintf(day, sizeof(day), "%.10s", d->date);
	const char *name =
		d->project.title && *d->project.title ? d->project.title : d->project.watch_label;
	char *suggestion = session_suggest_filename_ext(day, name, ".pdf");
	choose_path_for_save(w, _("Export report"), suggestion, ".pdf", report_path_chosen, d);
	g_free(suggestion);
}

/* The settings of the report and of the session it shows, copied */
static void report_copy_settings(const struct report_question *q, struct report_data *d)
{
	struct main_window *w = q->w;
	project_metadata_copy(&d->project, &w->project);
	d->include_owner = tg_toggle_get(GTK_WIDGET(q->owner));
	d->theme = tg_toggle_get(GTK_WIDGET(q->mono)) ? RENDER_DOC_MONO
						      : RENDER_DOC_COLOR;
	GDateTime *now = g_date_time_new_now_local();
	d->date = now ? g_date_time_format(now, "%Y-%m-%d %H:%M") : g_strdup("");
	if(now) g_date_time_unref(now);
	d->paperstrip_tick_seconds = w->paperstrip_tick_seconds;
	d->paperstrip_window_seconds = w->paperstrip_window_seconds;
	d->summary = chosen(q->summary);
	// The program icon for the page header, in greys for a monochrome report
	d->logo = program_icon(256);
	if(d->logo && d->theme == RENDER_DOC_MONO) {
		GdkPixbuf *grey = gdk_pixbuf_copy(d->logo);
		if(grey) {
			gdk_pixbuf_saturate_and_pixelate(d->logo, grey, 0, FALSE);
			g_object_unref(d->logo);
			d->logo = grey;
		}
	}
}

/* The measurements chosen, copied: the runs in the order recorded, the
 * current state and the other snapshots */
static void report_copy_measurements(const struct report_question *q, struct report_data *d)
{
	struct main_window *w = q->w;
	int64_t now_s = g_get_real_time() / G_USEC_PER_SEC;
	d->runs = g_new0(struct report_run, q->run_count + 1);
	for(int k = 0; k < q->run_count; k++)
		if(chosen(q->runs[k].check))
			copy_run(w, &q->runs[k], &d->runs[d->run_count++], now_s);
	qsort(d->runs, d->run_count, sizeof(*d->runs), run_order);

	// The snapshot shown now; it may have become unusable meanwhile
	const struct snapshot *live = w->active_snapshot;
	if(q->current_ok && chosen(q->current) && live && live->pb && !live->calibrate) {
		d->current = measurement_copy(live, _("Current state"));
		struct snapshot *c = d->current.snapshot;
		if(!c->timestamp) c->timestamp = get_timestamp(c->is_light);
		c->wall_time = now_s;
		c->audio_status = w->active_panel->audio_status;
		c->position = w->live_position;
		free(c->notes);
		c->notes = NULL;
	}
	d->others = g_new0(struct report_measurement, q->other_count + 1);
	for(int i = 0; i < q->other_count; i++) {
		if(!chosen(q->others[i])) continue;
		struct output_panel *op = g_object_get_data(G_OBJECT(q->other_tabs[i]), "op-pointer");
		if(op)
			d->others[d->other_count++] =
				measurement_copy(op->snst, tab_title(q->other_tabs[i]));
	}
}

/* The Trend of a run of the dialog, as it is now */
static const struct trend *dialog_run_trend(struct main_window *w, const struct dialog_run *r)
{
	if(r->in_progress) return w->active_panel->trend;
	struct output_panel *op = g_object_get_data(G_OBJECT(r->tab), "op-pointer");
	return op ? op->trend : NULL;
}

/* The two runs compared, copied, if asked for */
static void report_copy_comparison(const struct report_question *q, struct report_data *d)
{
	if(!q->compare || !tg_toggle_get(q->compare)) return;
	int a = gtk_combo_box_get_active(GTK_COMBO_BOX(q->compare_before));
	int b = gtk_combo_box_get_active(GTK_COMBO_BOX(q->compare_after));
	if(a < 0 || b < 0 || a == b || a >= q->compare_count || b >= q->compare_count) return;
	const struct dialog_run *ra = &q->runs[q->compare_runs[a]], *rb = &q->runs[q->compare_runs[b]];
	const struct trend *ta = dialog_run_trend(q->w, ra), *tb = dialog_run_trend(q->w, rb);
	struct report_comparison *c = g_new0(struct report_comparison, 1);
	c->before = dialog_run_name(ra);
	c->after = dialog_run_name(rb);
	c->before_trend = ta && ta->count ? trend_clone(ta) : NULL;
	c->after_trend = tb && tb->count ? trend_clone(tb) : NULL;
	d->comparison = c;
}

/* Export: the chosen parts copied at once (the report shows this moment),
 * then the file */
static void report_answered(GtkWidget *dialog, int response, void *data)
{
	UNUSED(dialog);
	struct report_question *q = data;
	if(response != GTK_RESPONSE_ACCEPT) return;
	struct report_data *d = g_new0(struct report_data, 1);
	report_copy_settings(q, d);
	report_copy_measurements(q, d);
	report_copy_comparison(q, d);
	report_write(q->w, d); // freed once written
}

void report_dialog_open(struct main_window *w)
{
	int pages = gtk_notebook_get_n_pages(GTK_NOTEBOOK(w->notebook));

	// The runs, as the tabs show them: the one being recorded, then the
	// closed ones (the tabs are already the newest first)
	struct dialog_run *runs = g_new0(struct dialog_run, pages + 2);
	int run_count = 0;
	if(w->recording) {
		runs[run_count].number = w->run_number;
		runs[run_count++].in_progress = 1;
	}
	for(int i = 0; i < pages; i++) {
		GtkWidget *tab = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), i);
		struct output_panel *op = g_object_get_data(G_OBJECT(tab), "op-pointer");
		if(!op || !op->snst->saved_state) continue;
		runs[run_count].number = op->snst->run;
		runs[run_count].name = g_object_get_data(G_OBJECT(tab), "tab-name");
		runs[run_count++].tab = tab;
	}
	// Each snapshot under its run; without one (older files), in a group of its own
	GtkWidget **other_tabs = g_new0(GtkWidget *, pages + 1);
	GtkWidget **others = g_new0(GtkWidget *, pages + 1);
	int other_count = 0;
	for(int k = 0; k < run_count; k++) {
		runs[k].snaps = g_new0(GtkWidget *, pages + 1);
		runs[k].snap_tabs = g_new0(GtkWidget *, pages + 1);
	}
	for(int i = 0; i < pages; i++) {
		GtkWidget *tab = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), i);
		struct output_panel *op = g_object_get_data(G_OBJECT(tab), "op-pointer");
		if(!op || op->snst->saved_state) continue;
		int k;
		for(k = 0; k < run_count; k++)
			if(op->snst->run > 0 && runs[k].number == op->snst->run) break;
		if(k < run_count)
			runs[k].snap_tabs[runs[k].snap_count++] = tab;
		else
			other_tabs[other_count++] = tab;
	}

	GtkWidget *dialog = gtk_dialog_new_with_buttons(_("Export report"), GTK_WINDOW(w->window),
		GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, _("_Cancel"),
		GTK_RESPONSE_CANCEL,
		/* TRANSLATORS: button of the Export report dialog */
		_("_Export"), GTK_RESPONSE_ACCEPT, NULL);
	gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_ACCEPT);
	tg_mark_response(dialog, GTK_RESPONSE_ACCEPT, TG_CLASS_SUGGESTED);
	GtkWidget *area = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
	tg_set_margin(area, TG_SPACE_LG);
	gtk_box_set_spacing(GTK_BOX(area), TG_SPACE_SM);

	/* TRANSLATORS: Export report dialog: the parts of the report */
	tg_box_pack(GTK_BOX(area), section_label(_("Contents")), FALSE, FALSE, 0);
	GtkWidget *tree = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	GtkWidget *scroll = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(
		GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(scroll), 340);
	gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(scroll), TRUE);
	tg_container_add(scroll, tree);
	tg_box_pack(GTK_BOX(area), scroll, TRUE, TRUE, 0);

	for(int k = 0; k < run_count; k++) {
		struct dialog_run *r = &runs[k];
		int have_trend, have_state;
		if(r->in_progress) {
			have_trend = w->active_panel->trend && w->active_panel->trend->count;
			struct snapshot *s = session_current_run(w);
			have_state = s != NULL;
			if(s) snapshot_destroy(s);
		} else {
			struct output_panel *op = g_object_get_data(G_OBJECT(r->tab), "op-pointer");
			have_trend = op->trend && op->trend->count;
			have_state = 1;
		}
		add_run(tree, r, have_trend, have_state);
	}
	if(!run_count) {
		GtkWidget *none = gtk_label_new(_("There are no runs in the session."));
		gtk_label_set_xalign(GTK_LABEL(none), 0);
		gtk_widget_set_sensitive(none, FALSE);
		tg_box_pack(GTK_BOX(tree), none, FALSE, FALSE, 0);
	}

	// Current state: the real-time tab, when it has a measurement. Only
	// checked here: the live snapshot itself is taken after the dialog, since
	// refresh() replaces (and frees) it while the dialog is open.
	const struct snapshot *live = w->active_snapshot;
	int current_ok = live && live->pb && !live->calibrate;
	live = NULL;
	/* TRANSLATORS: Export report dialog; unchecked by default */
	GtkWidget *current = check(tree,
		_("Current state: the real-time tab, frozen when exporting"), 0, current_ok,
		_("Not available: there is no valid measurement on the real-time tab, or it is calibrating."));
	gtk_widget_set_margin_top(current, 6);

	GtkWidget *other_group = NULL;
	if(other_count) {
		/* TRANSLATORS: Export report dialog: snapshots of files written
		 * before runs, which do not say in which run they were taken */
		other_group = check(tree, _("Other snapshots (older files)"), 1, 1, NULL);
		gtk_widget_set_margin_top(other_group, 6);
		GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
		gtk_widget_set_margin_start(box, 24);
		tg_box_pack(GTK_BOX(tree), box, FALSE, FALSE, 0);
		g_signal_connect(other_group, "toggled", G_CALLBACK(toggle_sensitive), box);
		for(int i = 0; i < other_count; i++)
			others[i] = check(box, tab_title(other_tabs[i]), 1, 1, NULL);
	}

	/* TRANSLATORS: Export report dialog: colour, owner */
	tg_box_pack(GTK_BOX(area), section_label(_("Options")), FALSE, FALSE, 6);
	/* TRANSLATORS: Export report dialog: the table of the runs on the first page */
	GtkWidget *summary = check(area, _("Table of the runs on the first page"), 1, run_count > 0,
		_("There are no runs in the session."));
	// Two runs side by side, before and after; checked when Compare runs is open
	int *compare_runs = g_new0(int, run_count + 1);
	for(int k = 0; k < run_count; k++)
		compare_runs[k] = k;
	for(int i = 1; i < run_count; i++) // in the order recorded
		for(int k = i; k > 0 && runs[compare_runs[k - 1]].number > runs[compare_runs[k]].number; k--) {
			int t = compare_runs[k];
			compare_runs[k] = compare_runs[k - 1];
			compare_runs[k - 1] = t;
		}
	/* TRANSLATORS: Export report dialog: two runs side by side on the first page */
	GtkWidget *compare = check(area, _("Comparison of two runs on the first page"),
		compare_window_choice(w, &(int){0}, &(int){0}), run_count >= 2, _("There are not two runs in the session."));
	GtkWidget *compare_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, TG_SPACE_SM);
	gtk_widget_set_margin_start(compare_box, 24);
	GtkWidget *before = gtk_combo_box_text_new(), *after = gtk_combo_box_text_new();
	for(int k = 0; k < run_count; k++) {
		char *name = dialog_run_name(&runs[compare_runs[k]]);
		gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(before), name);
		gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(after), name);
		g_free(name);
	}
	// Those of Compare runs, if it is open; otherwise the last two
	int ia = run_count >= 2 ? run_count - 2 : -1, ib = run_count >= 2 ? run_count - 1 : -1;
	int na, nb;
	if(compare_window_choice(w, &na, &nb))
		for(int k = 0; k < run_count; k++) {
			if(runs[compare_runs[k]].number == na) ia = k;
			if(runs[compare_runs[k]].number == nb) ib = k;
		}
	gtk_combo_box_set_active(GTK_COMBO_BOX(before), ia);
	gtk_combo_box_set_active(GTK_COMBO_BOX(after), ib);
	/* TRANSLATORS: Export report dialog: the run measured first in the comparison */
	tg_box_pack(GTK_BOX(compare_box), gtk_label_new(_("Before")), FALSE, FALSE, 0);
	tg_box_pack(GTK_BOX(compare_box), before, FALSE, FALSE, 0);
	/* TRANSLATORS: Export report dialog: the run measured later in the comparison */
	tg_box_pack(GTK_BOX(compare_box), gtk_label_new(_("After")), FALSE, FALSE, 0);
	tg_box_pack(GTK_BOX(compare_box), after, FALSE, FALSE, 0);
	tg_box_pack(GTK_BOX(area), compare_box, FALSE, FALSE, 0);
	gtk_widget_set_sensitive(compare_box, tg_toggle_get(compare));
	g_signal_connect(compare, "toggled", G_CALLBACK(toggle_sensitive), compare_box);

	GtkWidget *colour_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
	/* TRANSLATORS: Export report dialog: graphs in colour */
	GtkWidget *colour = gtk_check_button_new_with_label(_("Colour"));
	gtk_check_button_set_active(GTK_CHECK_BUTTON(colour), TRUE);
	/* TRANSLATORS: Export report dialog: graphs in black and grey, for printing */
	GtkWidget *mono = gtk_check_button_new_with_label(_("Monochrome"));
	gtk_check_button_set_group(GTK_CHECK_BUTTON(mono), GTK_CHECK_BUTTON(colour));
	tg_box_pack(GTK_BOX(colour_box), colour, FALSE, FALSE, 0);
	tg_box_pack(GTK_BOX(colour_box), mono, FALSE, FALSE, 0);
	tg_box_pack(GTK_BOX(area), colour_box, FALSE, FALSE, 0);
	/* TRANSLATORS: Export report dialog; unchecked by default */
	GtkWidget *owner = gtk_check_button_new_with_label(_("Include the owner"));
	gtk_widget_set_sensitive(owner, w->project.owner && *w->project.owner);
	tg_box_pack(GTK_BOX(area), owner, FALSE, FALSE, 0);

	tg_show_all(area);
	struct report_question *q = g_new0(struct report_question, 1);
	q->w = w;
	q->runs = runs;
	q->run_count = run_count;
	q->others = others;
	q->other_tabs = other_tabs;
	q->other_count = other_count;
	q->summary = summary;
	q->mono = mono;
	q->owner = owner;
	q->current = current;
	q->current_ok = current_ok;
	q->compare = compare;
	q->compare_before = before;
	q->compare_after = after;
	q->compare_runs = compare_runs;
	q->compare_count = run_count;
	tg_dialog_open(dialog, report_answered, q, report_question_free);
}
