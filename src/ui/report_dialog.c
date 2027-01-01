/*
    tg-expert
    Copyright (C) 2026 jefebus

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 2 as
    published by the Free Software Foundation.
*/

/* TG-16: File > Export report. At the top, the kind of report: Compact (the
 * first page alone), Complete (everything) or Custom, which any change below
 * turns into. Then whether the workshop's letterhead (report_settings.c) is
 * used, what goes on the first page (the owner, the notes, the table of the
 * runs, the positional evaluation, the comparison of two runs); then the runs in the order recorded, one row each, with the parts that get
 * pages of their own (Trends, final state, and the snapshots in a menu); the
 * current state and the snapshots of older files; and colour or monochrome.
 * When Export is pressed the data is copied at once, so that the report shows
 * one moment even while the measurement goes on; then the file is chosen and
 * written. The session and its notes are not changed. */

#include "tg.h"

/* A run in the dialog, with the check boxes of its parts */
struct dialog_run {
	int number;
	const char *name; // given by the user (the tab's), or NULL
	int in_progress;  // the run being recorded (it has no tab yet)
	GtkWidget *tab;	  // the run's tab, NULL for the run in progress
	GtkWidget *check, *trends, *state;
	GtkWidget *children;		// box with the parts, sensitive while the run is checked
	GtkWidget **snaps, **snap_tabs; // in the order taken
	GtkWidget *snaps_button;	// "Snapshots 2/2", their menu
	int snap_count;
	int have_trend, have_state;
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

/* Under a run: its parts with pages of their own, side by side */
static GtkWidget *part(GtkWidget *box, const char *label, int available, const char *unavailable)
{
	GtkWidget *c = gtk_check_button_new_with_label(label);
	if(!available) {
		gtk_widget_set_sensitive(c, FALSE);
		gtk_widget_set_tooltip_text(c, unavailable);
	}
	tg_box_pack(GTK_BOX(box), c, FALSE, FALSE, 0);
	return c;
}

/* "Snapshots 2/2" on the button of their menu */
static void snaps_label(struct dialog_run *r)
{
	int n = 0;
	for(int k = 0; k < r->snap_count; k++)
		n += tg_toggle_get(r->snaps[k]);
	/* TRANSLATORS: Export report dialog: the snapshots of a run chosen, "Snapshots 2/3" */
	char *label = g_strdup_printf(_("Snapshots %d/%d"), n, r->snap_count);
	gtk_menu_button_set_label(GTK_MENU_BUTTON(r->snaps_button), label);
	g_free(label);
}

/* All the snapshots of the run, or none */
static void snaps_all(GtkWidget *button, void *all)
{
	struct dialog_run *r = g_object_get_data(G_OBJECT(button), "run");
	for(int k = 0; k < r->snap_count; k++)
		tg_toggle_set(r->snaps[k], GPOINTER_TO_INT(all));
}

/* A row for the run: its check box with its length, and under it the Trends, the
 * final state and a menu with its snapshots */
static void add_run(GtkWidget *list, struct dialog_run *r, const char *length)
{
	GtkWidget *row = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, TG_SPACE_SM);
	char *name = dialog_run_name(r);
	r->check = gtk_check_button_new_with_label(name);
	g_free(name);
	tg_box_pack(GTK_BOX(top), r->check, FALSE, FALSE, 0);
	if(length) tg_box_pack(GTK_BOX(top), tg_add_class(gtk_label_new(length), TG_CLASS_DIM), FALSE, FALSE, 0);
	tg_box_pack(GTK_BOX(row), top, FALSE, FALSE, 0);

	r->children = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, TG_SPACE_MD);
	gtk_widget_set_margin_start(r->children, 28);
	tg_box_pack(GTK_BOX(row), r->children, FALSE, FALSE, 0);
	g_signal_connect(r->check, "toggled", G_CALLBACK(toggle_sensitive), r->children);
	/* TRANSLATORS: Export report dialog: the Trend page of a run: statistics, graphs, correlations */
	r->trends = part(r->children, _("Trends"), r->have_trend, _("This run has no Trend readings."));
	/* TRANSLATORS: Export report dialog: the real-time tab at the end of a run */
	r->state = part(r->children, r->in_progress ? _("State when exporting") : _("Final state"),
		r->have_state, _("There is no measurement with a waveform in this run."));
	r->snaps_button = gtk_menu_button_new();
	if(r->snap_count) {
		GtkWidget *menu = gtk_box_new(GTK_ORIENTATION_VERTICAL, TG_SPACE_SM);
		tg_set_margin(menu, TG_SPACE_SM);
		GtkWidget *all_none = tg_add_class(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0), TG_CLASS_LINKED);
		/* TRANSLATORS: Export report dialog: choose all the snapshots of a run */
		GtkWidget *all = gtk_button_new_with_label(_("Check all"));
		/* TRANSLATORS: Export report dialog: choose none of the snapshots of a run */
		GtkWidget *none = gtk_button_new_with_label(_("Uncheck all"));
		g_object_set_data(G_OBJECT(all), "run", r);
		g_object_set_data(G_OBJECT(none), "run", r);
		g_signal_connect(all, "clicked", G_CALLBACK(snaps_all), GINT_TO_POINTER(1));
		g_signal_connect(none, "clicked", G_CALLBACK(snaps_all), GINT_TO_POINTER(0));
		tg_box_pack(GTK_BOX(all_none), all, TRUE, TRUE, 0);
		tg_box_pack(GTK_BOX(all_none), none, TRUE, TRUE, 0);
		tg_box_pack(GTK_BOX(menu), all_none, FALSE, FALSE, 0);
		GtkWidget *items = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
		for(int k = 0; k < r->snap_count; k++) {
			r->snaps[k] = gtk_check_button_new_with_label(tab_title(r->snap_tabs[k]));
			tg_box_pack(GTK_BOX(items), r->snaps[k], FALSE, FALSE, 0);
			g_signal_connect_swapped(r->snaps[k], "toggled", G_CALLBACK(snaps_label), r);
		}
		// Many snapshots scroll, instead of going off the screen
		GtkWidget *scroll = gtk_scrolled_window_new();
		gtk_scrolled_window_set_policy(
			GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
		gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(scroll), 320);
		gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(scroll), TRUE);
		gtk_scrolled_window_set_propagate_natural_width(GTK_SCROLLED_WINDOW(scroll), TRUE);
		tg_container_add(scroll, items);
		tg_box_pack(GTK_BOX(menu), scroll, TRUE, TRUE, 0);
		GtkWidget *popover = gtk_popover_new();
		gtk_popover_set_child(GTK_POPOVER(popover), menu);
		gtk_menu_button_set_popover(GTK_MENU_BUTTON(r->snaps_button), popover);
		snaps_label(r);
	} else {
		/* TRANSLATORS: Export report dialog: a run without snapshots */
		gtk_menu_button_set_label(GTK_MENU_BUTTON(r->snaps_button), _("No snapshots"));
		gtk_widget_set_sensitive(r->snaps_button, FALSE);
	}
	tg_box_pack(GTK_BOX(r->children), r->snaps_button, FALSE, FALSE, 0);
	tg_box_pack(GTK_BOX(list), row, FALSE, FALSE, 0);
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

/* The last state of a run, with its times; returns its Trend. The state is
 * copied even when it is not shown: it has the run's notes. */
static const struct trend *copy_run_state(
	struct main_window *w, const struct dialog_run *dr, struct report_run *run, int64_t now)
{
	char *name = dialog_run_name(dr);
	/* TRANSLATORS: PDF report: heading of the last state of a run; %s is
	 * "Run 2" or "Run 3 (in progress)" */
	char *title = g_strdup_printf(
		dr->in_progress ? _("%s: state when exporting") : _("%s: final state"), name);
	g_free(name);
	const struct trend *trend = NULL;
	if(dr->in_progress) {
		struct snapshot *state = session_current_run(w); // already a copy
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
	return trend;
}

/* The snapshots of a run chosen, in the order taken */
static void copy_run_snapshots(const struct dialog_run *dr, struct report_run *run)
{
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

/* The chosen parts of a run, copied */
static void copy_run(
	struct main_window *w, const struct dialog_run *dr, struct report_run *run, int64_t now)
{
	memset(run, 0, sizeof(*run));
	run->number = dr->number;
	run->name = dr->name && *dr->name ? g_strdup(dr->name) : NULL;
	run->in_progress = dr->in_progress;
	run->snapshots_taken = dr->snap_count;
	const struct trend *trend = copy_run_state(w, dr, run, now);
	if(trend && trend->count) run->trend = trend_clone(trend);
	run->show_trends = chosen(dr->trends) && run->trend;
	run->show_state = chosen(dr->state) && run->state.snapshot;
	copy_run_snapshots(dr, run);
	run->show_pages = run->show_trends || run->show_state || run->snapshot_count;
}

/* The kinds of report, the buttons at the top of the dialog */
enum report_kind {
	REPORT_COMPACT,	 // the first page alone
	REPORT_COMPLETE, // everything, with the Trends and the snapshots
	REPORT_CUSTOM,	 // what the boxes below say
	REPORT_KINDS
};

/* The Export report dialog while it is open, for its answer */
struct report_question {
	struct main_window *w;
	struct dialog_run *runs;
	int run_count;
	GtkWidget **others, **other_tabs;
	int other_count;
	GtkWidget *summary, *notes, *positional, *mono, *owner, *current, *other_group;
	GtkWidget *letterhead; // the workshop's, from Settings > Report letterhead
	int current_ok;
	GtkWidget *kinds[REPORT_KINDS]; // Compact, Complete, Custom
	int applying;			// a kind is being applied: the changes are its own
	GtkWidget *kind_text, *pages;	// what the kind gives; the pages of the report
	guint count_source;		// the pages counted again after a change
	// Two runs side by side on the first page: indexes into runs, in the order recorded
	GtkWidget *compare, *compare_before, *compare_after, *compare_box;
	int *compare_runs, compare_count; // the runs checked, in the order recorded
	int before_number, after_number;  // the runs chosen, -1 = none
	int filling;			  // the lists are being filled: not a choice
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
	if(q->count_source) g_source_remove(q->count_source);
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
/* A picture of the report as the theme has it: in greys for a monochrome
 * one. Takes @p pb and returns the one to use (NULL stays NULL). */
static GdkPixbuf *in_theme(GdkPixbuf *pb, enum render_theme_id theme)
{
	if(!pb || theme != RENDER_DOC_MONO) return pb;
	GdkPixbuf *grey = gdk_pixbuf_copy(pb);
	if(!grey) return pb;
	gdk_pixbuf_saturate_and_pixelate(pb, grey, 0, FALSE);
	g_object_unref(pb);
	return grey;
}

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
	d->notes = chosen(q->notes);
	d->positional = chosen(q->positional);
	// The program icon for the page header, and the workshop's letterhead if
	// asked for; the pictures in greys for a monochrome report
	d->logo = in_theme(program_icon(256), d->theme);
	if(chosen(q->letterhead)) {
		report_letterhead_load(w, &d->letterhead);
		d->letterhead.logo = in_theme(d->letterhead.logo, d->theme);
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
	if(!chosen(q->compare)) return;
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

/* "3 pages", for the report as the dialog is now */
static gboolean count_pages(void *data)
{
	struct report_question *q = data;
	q->count_source = 0;
	struct report_data d = {0};
	report_copy_settings(q, &d);
	report_copy_measurements(q, &d);
	report_copy_comparison(q, &d);
	int n = report_count_pages(&d);
	report_data_free(&d);
	/* TRANSLATORS: Export report dialog: the length of the report */
	char *text = g_strdup_printf(ngettext("%d page", "%d pages", n), n);
	gtk_label_set_text(GTK_LABEL(q->pages), text);
	g_free(text);
	return G_SOURCE_REMOVE;
}

/* Counted once the changes stop: drawing a long report takes a moment */
static void count_later(struct report_question *q)
{
	if(q->count_source) g_source_remove(q->count_source);
	q->count_source = g_timeout_add(250, count_pages, q);
}

static void set(GtkWidget *c, int active)
{
	if(c && gtk_widget_get_sensitive(c)) tg_toggle_set(c, active);
}

static const char *kind_text(int kind)
{
	switch(kind) {
	case REPORT_COMPACT:
		/* TRANSLATORS: Export report dialog: what the Compact report has */
		return _("The first page alone: the project, the notes, the runs, the positional "
			 "evaluation and the comparison.");
	case REPORT_COMPLETE:
		/* TRANSLATORS: Export report dialog: what the Complete report has */
		return _("The first page, then each run with its Trends, its final state and its snapshots.");
	default:
		/* TRANSLATORS: Export report dialog: what the Custom report has */
		return _("The parts chosen below.");
	}
}

/* The boxes as a kind of report has them; the owner is always the user's choice */
static void apply_kind(struct report_question *q, int kind)
{
	gtk_label_set_text(GTK_LABEL(q->kind_text), kind_text(kind));
	if(kind == REPORT_CUSTOM) return;
	int all = kind == REPORT_COMPLETE;
	q->applying = 1;
	set(q->notes, 1);
	set(q->summary, 1);
	set(q->positional, 1);
	set(q->compare, 1);
	for(int k = 0; k < q->run_count; k++) {
		struct dialog_run *r = &q->runs[k];
		set(r->check, 1);
		set(r->trends, all);
		set(r->state, all);
		for(int i = 0; i < r->snap_count; i++)
			set(r->snaps[i], all);
	}
	set(q->current, 0);
	set(q->other_group, all);
	for(int i = 0; i < q->other_count; i++)
		set(q->others[i], 1);
	q->applying = 0;
}

static void kind_toggled(GtkWidget *b, struct report_question *q)
{
	if(!tg_toggle_get(b)) return;
	for(int k = 0; k < REPORT_KINDS; k++)
		if(q->kinds[k] == b) apply_kind(q, k);
	count_later(q);
}

/* A box changed by hand: the report is now Custom */
static void part_toggled(GtkWidget *b, struct report_question *q)
{
	UNUSED(b);
	if(q->applying) return;
	if(!tg_toggle_get(q->kinds[REPORT_CUSTOM])) {
		q->applying = 1; // Custom changes no box
		tg_toggle_set(q->kinds[REPORT_CUSTOM], TRUE);
		q->applying = 0;
		gtk_label_set_text(GTK_LABEL(q->kind_text), kind_text(REPORT_CUSTOM));
	}
	count_later(q);
}

static void watch(struct report_question *q, GtkWidget *c)
{
	if(c) g_signal_connect(c, "toggled", G_CALLBACK(part_toggled), q);
}

/* A row of buttons of which one is down */
static GtkWidget *choice(GtkWidget **buttons, const char **labels, int n)
{
	GtkWidget *box = tg_add_class(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0), TG_CLASS_LINKED);
	for(int k = 0; k < n; k++) {
		buttons[k] = gtk_toggle_button_new_with_label(labels[k]);
		if(k) gtk_toggle_button_set_group(
			GTK_TOGGLE_BUTTON(buttons[k]), GTK_TOGGLE_BUTTON(buttons[0]));
		tg_box_pack(GTK_BOX(box), buttons[k], FALSE, FALSE, 0);
	}
	return box;
}

/* The length of a run, "2 h 05 min" */
static char *run_length(struct main_window *w, const struct dialog_run *r)
{
	int64_t start, end;
	if(r->in_progress) {
		start = w->run_start;
		end = g_get_real_time() / G_USEC_PER_SEC;
	} else {
		struct output_panel *op = g_object_get_data(G_OBJECT(r->tab), "op-pointer");
		if(!op) return NULL;
		start = op->snst->run_start;
		end = op->snst->wall_time;
	}
	if(start <= 0 || end < start) return NULL;
	char text[32];
	format_duration(text, sizeof(text), (double)(end - start));
	return g_strdup(text);
}

/* The entry of a run in the lists of the comparison, or -1 */
static int compare_index(const struct report_question *q, int number)
{
	for(int i = 0; i < q->compare_count; i++)
		if(q->runs[q->compare_runs[i]].number == number) return i;
	return -1;
}

static int compare_number(const struct report_question *q, GtkWidget *combo)
{
	int i = gtk_combo_box_get_active(GTK_COMBO_BOX(combo));
	return i >= 0 && i < q->compare_count ? q->runs[q->compare_runs[i]].number : -1;
}

/* Before and After offer the runs checked; the choice is kept while its runs
 * are there, otherwise the last two */
static void fill_compare(struct report_question *q)
{
	q->filling = 1;
	gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(q->compare_before));
	gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(q->compare_after));
	q->compare_count = 0;
	for(int k = 0; k < q->run_count; k++) {
		if(!tg_toggle_get(q->runs[k].check)) continue;
		q->compare_runs[q->compare_count++] = k;
		char *name = dialog_run_name(&q->runs[k]);
		gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(q->compare_before), name);
		gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(q->compare_after), name);
		g_free(name);
	}
	int n = q->compare_count, ia = -1, ib = -1;
	if(n >= 2) {
		ia = compare_index(q, q->before_number);
		ib = compare_index(q, q->after_number);
		if(ia == ib) ia = ib = -1;
		if(ib < 0) ib = ia != n - 1 ? n - 1 : n - 2;
		if(ia < 0) ia = ib != n - 2 ? n - 2 : n - 1;
		q->before_number = q->runs[q->compare_runs[ia]].number;
		q->after_number = q->runs[q->compare_runs[ib]].number;
	}
	gtk_combo_box_set_active(GTK_COMBO_BOX(q->compare_before), ia);
	gtk_combo_box_set_active(GTK_COMBO_BOX(q->compare_after), ib);
	gtk_widget_set_sensitive(q->compare, n >= 2);
	gtk_widget_set_tooltip_text(q->compare, n >= 2 ? NULL : _("Check two runs to compare them."));
	gtk_widget_set_sensitive(q->compare_box, n >= 2 && tg_toggle_get(q->compare));
	q->filling = 0;
}

static void compare_runs_changed(GtkWidget *check, struct report_question *q)
{
	UNUSED(check);
	fill_compare(q);
}

/* The same run on both sides: the other side takes the run this one had */
static void compare_changed(GtkWidget *combo, struct report_question *q)
{
	if(q->filling) return;
	int before = compare_number(q, q->compare_before), after = compare_number(q, q->compare_after);
	if(before == after && before >= 0) {
		int to = combo == q->compare_before ? q->before_number : q->after_number;
		GtkWidget *other = combo == q->compare_before ? q->compare_after : q->compare_before;
		q->filling = 1;
		gtk_combo_box_set_active(GTK_COMBO_BOX(other), compare_index(q, to));
		q->filling = 0;
		before = compare_number(q, q->compare_before);
		after = compare_number(q, q->compare_after);
	}
	q->before_number = before;
	q->after_number = after;
	count_later(q);
}

static int run_number_order(const void *a, const void *b)
{
	const struct dialog_run *x = a, *y = b;
	return (x->number > y->number) - (x->number < y->number);
}

/* The tab i of the window, and its panel: NULL for the real-time tab */
static struct output_panel *session_tab(struct main_window *w, int i, GtkWidget **tab)
{
	*tab = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), i);
	return g_object_get_data(G_OBJECT(*tab), "op-pointer");
}

/* The runs in the order recorded: the closed ones, then the one being recorded */
static void collect_runs(struct report_question *q, int pages)
{
	struct main_window *w = q->w;
	q->runs = g_new0(struct dialog_run, pages + 2);
	if(w->recording) {
		q->runs[q->run_count].number = w->run_number;
		q->runs[q->run_count++].in_progress = 1;
	}
	for(int i = 0; i < pages; i++) {
		GtkWidget *tab;
		struct output_panel *op = session_tab(w, i, &tab);
		if(!op || !op->snst->saved_state) continue;
		struct dialog_run *r = &q->runs[q->run_count++];
		r->number = op->snst->run;
		r->name = g_object_get_data(G_OBJECT(tab), "tab-name");
		r->tab = tab;
	}
	qsort(q->runs, q->run_count, sizeof(*q->runs), run_number_order);
	for(int k = 0; k < q->run_count; k++) {
		q->runs[k].snaps = g_new0(GtkWidget *, pages + 1);
		q->runs[k].snap_tabs = g_new0(GtkWidget *, pages + 1);
	}
}

static struct dialog_run *run_with_number(const struct report_question *q, int number)
{
	for(int k = 0; number > 0 && k < q->run_count; k++)
		if(q->runs[k].number == number) return &q->runs[k];
	return NULL;
}

/* Each snapshot under its run, in the order taken (the tabs are the newest
 * first); without one (older files), in a group of its own */
static void collect_snapshots(struct report_question *q, int pages)
{
	q->other_tabs = g_new0(GtkWidget *, pages + 1);
	q->others = g_new0(GtkWidget *, pages + 1);
	for(int i = pages - 1; i >= 0; i--) {
		GtkWidget *tab;
		struct output_panel *op = session_tab(q->w, i, &tab);
		if(!op || op->snst->saved_state) continue;
		struct dialog_run *r = run_with_number(q, op->snst->run);
		if(r)
			r->snap_tabs[r->snap_count++] = tab;
		else
			q->other_tabs[q->other_count++] = tab;
	}
}

static GtkWidget *create_report_dialog(struct main_window *w)
{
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
	return dialog;
}

/* The kind of report, and what it gives */
static void add_kinds(struct report_question *q, GtkWidget *area)
{
	const char *kind_labels[REPORT_KINDS] = {
		/* TRANSLATORS: Export report dialog: a report of one page */
		_("Compact"),
		/* TRANSLATORS: Export report dialog: a report with everything */
		_("Complete"),
		/* TRANSLATORS: Export report dialog: a report with the parts chosen */
		_("Custom")};
	GtkWidget *kinds = choice(q->kinds, kind_labels, REPORT_KINDS);
	gtk_widget_set_halign(kinds, GTK_ALIGN_START);
	tg_box_pack(GTK_BOX(area), kinds, FALSE, FALSE, 0);
	q->kind_text = tg_add_class(gtk_label_new(NULL), TG_CLASS_DIM);
	gtk_label_set_xalign(GTK_LABEL(q->kind_text), 0);
	gtk_label_set_wrap(GTK_LABEL(q->kind_text), TRUE);
	gtk_label_set_max_width_chars(GTK_LABEL(q->kind_text), 56);
	tg_box_pack(GTK_BOX(area), q->kind_text, FALSE, FALSE, 0);
}

/* The workshop's letterhead, on every page; checked when it is in use and
 * has something to show */
static void add_letterhead(struct report_question *q, GtkWidget *area)
{
	struct report_letterhead lh;
	report_letterhead_load(q->w, &lh);
	/* TRANSLATORS: Export report dialog: the workshop's logo and company on every
	 * page, and its details on the first one */
	q->letterhead = check(area, _("Workshop letterhead"), 1,
		report_letterhead_enabled(q->w) && report_letterhead_set(&lh),
		/* TRANSLATORS: Export report dialog, when no letterhead was set */
		_("Set the letterhead in Settings > Report letterhead…"));
	gtk_widget_set_margin_top(q->letterhead, TG_SPACE_SM);
	report_letterhead_clear(&lh);
}

/* Two runs side by side on the first page, and which ones */
static void add_comparison(struct report_question *q, GtkWidget *area)
{
	/* TRANSLATORS: Export report dialog: two runs side by side on the first page */
	q->compare = check(area, _("Comparison of two runs"), 1, q->run_count >= 2,
		_("There are not two runs in the session."));
	GtkWidget *compare_box = q->compare_box =
		gtk_box_new(GTK_ORIENTATION_HORIZONTAL, TG_SPACE_SM);
	gtk_widget_set_margin_start(compare_box, 28);
	q->compare_before = gtk_combo_box_text_new();
	q->compare_after = gtk_combo_box_text_new();
	q->compare_runs = g_new0(int, q->run_count + 1);
	// Those of Compare runs, if it is open; otherwise the last two
	q->before_number = q->after_number = -1;
	compare_window_choice(q->w, &q->before_number, &q->after_number);
	/* TRANSLATORS: Export report dialog: the run measured first in the comparison */
	tg_box_pack(GTK_BOX(compare_box), gtk_label_new(_("Before")), FALSE, FALSE, 0);
	tg_box_pack(GTK_BOX(compare_box), q->compare_before, FALSE, FALSE, 0);
	/* TRANSLATORS: Export report dialog: the run measured later in the comparison */
	tg_box_pack(GTK_BOX(compare_box), gtk_label_new(_("After")), FALSE, FALSE, 0);
	tg_box_pack(GTK_BOX(compare_box), q->compare_after, FALSE, FALSE, 0);
	tg_box_pack(GTK_BOX(area), compare_box, FALSE, FALSE, 0);
	gtk_widget_set_sensitive(compare_box, tg_toggle_get(q->compare));
	g_signal_connect(q->compare, "toggled", G_CALLBACK(toggle_sensitive), compare_box);
	g_signal_connect(q->compare_before, "changed", G_CALLBACK(compare_changed), q);
	g_signal_connect(q->compare_after, "changed", G_CALLBACK(compare_changed), q);
}

static void add_heading(GtkWidget *area, const char *title)
{
	GtkWidget *heading = section_label(title);
	gtk_widget_set_margin_top(heading, TG_SPACE_SM);
	tg_box_pack(GTK_BOX(area), heading, FALSE, FALSE, 0);
}

static int has_text(const char *text)
{
	return text && *text;
}

/* What the first page has */
static void add_first_page(struct report_question *q, GtkWidget *area)
{
	const struct project_metadata *project = &q->w->project;
	/* TRANSLATORS: Export report dialog: what the first page of the report has */
	add_heading(area, _("First page"));
	/* TRANSLATORS: Export report dialog: the owner in the project data; unchecked by default */
	q->owner = check(area, _("Include the owner"), 0, has_text(project->owner),
		_("The project has no owner."));
	/* TRANSLATORS: Export report dialog: the notes of the project on the first page */
	q->notes = check(area, _("Notes of the project"), 1, has_text(project->notes),
		_("The project has no notes."));
	/* TRANSLATORS: Export report dialog: the table of the runs on the first page */
	q->summary = check(area, _("Table of the runs"), 1, q->run_count > 0,
		_("There are no runs in the session."));
	/* TRANSLATORS: Export report dialog: the evaluation of the positions on the first page */
	q->positional = check(area, _("Positional evaluation"), 1, q->run_count > 0,
		_("There are no runs in the session."));
	add_comparison(q, area);
}

/* Whether the run has a Trend and a state to show */
static void find_run_parts(struct main_window *w, struct dialog_run *r)
{
	const struct trend *trend;
	if(r->in_progress) {
		trend = w->active_panel->trend;
		struct snapshot *s = session_current_run(w);
		r->have_state = s != NULL;
		if(s) snapshot_destroy(s);
	} else {
		struct output_panel *op = g_object_get_data(G_OBJECT(r->tab), "op-pointer");
		trend = op->trend;
		r->have_state = 1;
	}
	r->have_trend = trend && trend->count;
}

/* The runs, each with the parts that have pages of their own. Returns the
 * list, which scrolls, for the measurements that follow them. */
static GtkWidget *add_runs(struct report_question *q, GtkWidget *area)
{
	/* TRANSLATORS: Export report dialog: the runs, with their pages */
	add_heading(area, _("Runs"));
	GtkWidget *list = gtk_box_new(GTK_ORIENTATION_VERTICAL, TG_SPACE_SM);
	GtkWidget *scroll = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(
		GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(scroll), 260);
	gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(scroll), TRUE);
	tg_container_add(scroll, list);
	tg_box_pack(GTK_BOX(area), scroll, TRUE, TRUE, 0);
	for(int k = 0; k < q->run_count; k++) {
		struct dialog_run *r = &q->runs[k];
		find_run_parts(q->w, r);
		char *length = run_length(q->w, r);
		add_run(list, r, length);
		g_free(length);
	}
	if(!q->run_count) {
		GtkWidget *none = gtk_label_new(_("There are no runs in the session."));
		gtk_label_set_xalign(GTK_LABEL(none), 0);
		gtk_widget_set_sensitive(none, FALSE);
		tg_box_pack(GTK_BOX(list), none, FALSE, FALSE, 0);
	}
	return list;
}

/* Current state: the real-time tab, when it has a measurement. Only
 * checked here: the live snapshot itself is taken after the dialog, since
 * refresh() replaces (and frees) it while the dialog is open. */
static void add_current_state(struct report_question *q, GtkWidget *list)
{
	const struct snapshot *live = q->w->active_snapshot;
	q->current_ok = live && live->pb && !live->calibrate;
	/* TRANSLATORS: Export report dialog; unchecked by default */
	q->current = check(list, _("Current state: the real-time tab, frozen when exporting"), 0,
		q->current_ok,
		_("Not available: there is no valid measurement on the real-time tab, or it is calibrating."));
}

static void add_other_snapshots(struct report_question *q, GtkWidget *list)
{
	if(!q->other_count) return;
	/* TRANSLATORS: Export report dialog: snapshots of files written
	 * before runs, which do not say in which run they were taken */
	q->other_group = check(list, _("Other snapshots (older files)"), 1, 1, NULL);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	gtk_widget_set_margin_start(box, 28);
	tg_box_pack(GTK_BOX(list), box, FALSE, FALSE, 0);
	g_signal_connect(q->other_group, "toggled", G_CALLBACK(toggle_sensitive), box);
	for(int i = 0; i < q->other_count; i++)
		q->others[i] = check(box, tab_title(q->other_tabs[i]), 1, 1, NULL);
}

/* Colour or monochrome, and the length of the report */
static void add_footer(struct report_question *q, GtkWidget *area)
{
	GtkWidget *footer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, TG_SPACE_MD);
	gtk_widget_set_margin_top(footer, TG_SPACE_SM);
	GtkWidget *themes[2];
	const char *theme_labels[2] = {
		/* TRANSLATORS: Export report dialog: graphs in colour */
		_("Colour"),
		/* TRANSLATORS: Export report dialog: graphs in black and grey, for printing */
		_("Monochrome")};
	tg_box_pack(GTK_BOX(footer), choice(themes, theme_labels, 2), FALSE, FALSE, 0);
	tg_toggle_set(themes[0], TRUE);
	q->mono = themes[1];
	q->pages = tg_add_class(gtk_label_new(""), TG_CLASS_DIM);
	gtk_label_set_xalign(GTK_LABEL(q->pages), 1);
	gtk_widget_set_hexpand(q->pages, TRUE);
	tg_box_pack(GTK_BOX(footer), q->pages, TRUE, TRUE, 0);
	tg_box_pack(GTK_BOX(area), footer, FALSE, FALSE, 0);
}

/* A change of any of these boxes makes the report Custom */
static void watch_parts(struct report_question *q)
{
	GtkWidget *parts[] = {q->notes, q->summary, q->positional, q->compare, q->current,
		q->other_group};
	for(size_t i = 0; i < G_N_ELEMENTS(parts); i++)
		watch(q, parts[i]);
	for(int k = 0; k < q->run_count; k++) {
		const struct dialog_run *r = &q->runs[k];
		watch(q, r->check);
		watch(q, r->trends);
		watch(q, r->state);
		for(int i = 0; i < r->snap_count; i++)
			watch(q, r->snaps[i]);
	}
	for(int i = 0; i < q->other_count; i++)
		watch(q, q->others[i]);
}

/* Follow the choices, starting with the Complete report */
static void connect_choices(struct report_question *q)
{
	fill_compare(q);
	for(int k = 0; k < q->run_count; k++)
		g_signal_connect(
			q->runs[k].check, "toggled", G_CALLBACK(compare_runs_changed), q);

	// Complete to begin with; any box changed after that makes it Custom
	tg_toggle_set(q->kinds[REPORT_COMPLETE], TRUE);
	apply_kind(q, REPORT_COMPLETE);
	for(int k = 0; k < REPORT_KINDS; k++)
		g_signal_connect(q->kinds[k], "toggled", G_CALLBACK(kind_toggled), q);
	watch_parts(q);
	g_signal_connect_swapped(q->owner, "toggled", G_CALLBACK(count_later), q);
	g_signal_connect_swapped(q->letterhead, "toggled", G_CALLBACK(count_later), q);
	g_signal_connect_swapped(q->mono, "toggled", G_CALLBACK(count_later), q);
}

void report_dialog_open(struct main_window *w)
{
	struct report_question *q = g_new0(struct report_question, 1);
	q->w = w;
	int pages = gtk_notebook_get_n_pages(GTK_NOTEBOOK(w->notebook));
	collect_runs(q, pages);
	collect_snapshots(q, pages);

	GtkWidget *dialog = create_report_dialog(w);
	GtkWidget *area = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
	add_kinds(q, area);
	add_letterhead(q, area);
	add_first_page(q, area);
	GtkWidget *list = add_runs(q, area);
	add_current_state(q, list);
	add_other_snapshots(q, list);
	add_footer(q, area);

	connect_choices(q);
	gtk_label_set_text(GTK_LABEL(q->pages), "\xE2\x80\xA6");
	count_later(q);

	tg_show_all(area);
	tg_dialog_open(dialog, report_answered, q, report_question_free);
}
