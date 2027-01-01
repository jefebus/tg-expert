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

/* Recording runs (Record, Pause and Stop), deleting runs and snapshots and correcting their lift angle.
 * See interface_internal.h for what the files of the window share. */

#include "interface_internal.h"

/* ---- Deleting runs and snapshots (TG-35) ---- */

/* The tab shown, if it is a run or a snapshot (not the real-time tab) */
static GtkWidget *current_measurement_tab(struct main_window *w)
{
	if(!w->notebook) return NULL;
	int p = gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook));
	GtkWidget *tab = p >= 0 ? gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), p) : NULL;
	return tab && g_object_get_data(G_OBJECT(tab), "op-pointer") ? tab : NULL;
}

/* Delete is offered on run and snapshot tabs. The run being recorded is the
 * real-time tab: it cannot be deleted, it becomes a run tab on Stop. */
void delete_update(struct main_window *w)
{
	int enabled = current_measurement_tab(w) != NULL;
	set_menu_item_enabled(w, w->delete_action, enabled);
	set_menu_item_enabled(w, w->lift_angle_action, enabled);
	if(w->delete_button)
		gtk_widget_set_sensitive(
			w->delete_button, enabled && !w->calibrate && !w->calibration_stop_pending);
	combine_update(w);
}

/* ---- Correcting the lift angle of a run or snapshot ---- */

/* A run or snapshot measured with the wrong lift angle (another watch chosen)
 * gets the right one: its amplitudes are proportional to the lift angle and are
 * recalculated, exactly; rates and beat errors do not change. The snapshot keeps
 * its amplitude unitless (compute_results), its Trend in degrees (rescaled). */
static void apply_lift_angle(struct output_panel *op, double la)
{
	struct snapshot *s = op->snst;
	double old = s->la;
	s->la = la;
	compute_results(s);
	if(op->trend) trend_rescale_lift_angle(op->trend, la);
	/* TRANSLATORS: line added to the notes of a run or snapshot whose lift angle
	 * was corrected; the numbers are lift angles in degrees */
	gchar *line = g_strdup_printf(_("Lift angle corrected from %.0f\xC2\xB0 to %.0f\xC2\xB0: "
					"amplitudes recalculated."),
		old, la);
	gchar *notes =
		s->notes && *s->notes ? g_strdup_printf("%s\n%s", s->notes, line) : g_strdup(line);
	free(s->notes);
	s->notes = strdup(notes);
	g_free(notes);
	g_free(line);
	tg_queue_draw_tree(op->panel);
}

struct lift_dialog {
	struct main_window *w;
	const struct snapshot *s; // of the selected tab
	GtkWidget *dialog, *watch_combo, *spin, *warning, *session_check;
	GtkWidget *all; // "All the runs and snapshots measured with..." or NULL
	GtkWidget *tab; // the tab it corrects (a reference is held)
	double old;	// its lift angle
	int watch_bph;	// of the watch chosen, -1 = none (lift angle only)
};

static void lift_dialog_free(void *data)
{
	struct lift_dialog *ld = data;
	g_object_unref(ld->tab);
	g_free(ld);
}

static void lift_dialog_changed(struct lift_dialog *ld)
{
	const char *name = gtk_combo_box_get_active_id(GTK_COMBO_BOX(ld->watch_combo));
	int bph = -1;
	double la = 0;
	if(name && *name && !get_watch(ld->w, name, &bph, &la)) {
		gtk_spin_button_set_value(GTK_SPIN_BUTTON(ld->spin), la);
		gtk_widget_set_sensitive(ld->spin, FALSE);
	} else {
		bph = -1;
		gtk_widget_set_sensitive(ld->spin, TRUE);
	}
	ld->watch_bph = bph;
	int fits = bph < 0 || measurement_watch_fits(bph, ld->s);
	gchar *text = fits
		? NULL
		:
		/* TRANSLATORS: Edit > Correct watch or lift angle; the numbers are beat rates */
		g_strdup_printf(
			_("This watch is set to %d bph, but the measurement was taken at %d bph: "
			  "only the lift angle can be corrected. Measure again with the right watch."),
			bph, measurement_bph(ld->s));
	gtk_label_set_text(GTK_LABEL(ld->warning), text ? text : "");
	gtk_widget_set_visible(ld->warning, text != NULL);
	g_free(text);
	gtk_widget_set_visible(ld->session_check, bph >= 0);
	gtk_dialog_set_response_sensitive(GTK_DIALOG(ld->dialog), GTK_RESPONSE_ACCEPT, fits);
}

/* The lift angle la applied to the tab of op and, with every, to the
 * others measured with its old lift angle, except those of another beat
 * rate than watch_bph (when a watch was chosen): they were measured on
 * another watch. Returns 1 if a tab was changed. */
static int correct_tabs(
	struct main_window *w, struct output_panel *op, double la, double old, int every, int watch_bph)
{
	int changed = 0;
	int pages = gtk_notebook_get_n_pages(GTK_NOTEBOOK(w->notebook));
	for(int i = 0; i < pages; i++) {
		GtkWidget *t = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), i);
		struct output_panel *o = g_object_get_data(G_OBJECT(t), "op-pointer");
		if(!o || (o != op && !(every && measurement_same_lift_angle(o->snst->la, old))))
			continue;
		if(watch_bph >= 0 && !measurement_watch_fits(watch_bph, o->snst)) continue;
		apply_lift_angle(o, la);
		changed = 1;
	}
	return changed;
}

/* The correction chosen, applied to the tab and, if asked, to the others
 * measured with the same lift angle */
static void lift_dialog_answered(GtkWidget *dialog, int response, void *data)
{
	UNUSED(dialog);
	struct lift_dialog *ld = data;
	if(response != GTK_RESPONSE_ACCEPT) return;
	struct main_window *w = ld->w;
	GtkWidget *tab = ld->tab;
	struct output_panel *op = g_object_get_data(G_OBJECT(tab), "op-pointer");
	double old = ld->old;
	double la = gtk_spin_button_get_value(GTK_SPIN_BUTTON(ld->spin));
	int every = ld->all && tg_toggle_get(GTK_WIDGET(ld->all));
	gchar *watch = ld->watch_bph >= 0 &&
			tg_toggle_get(GTK_WIDGET(ld->session_check))
		? g_strdup(gtk_combo_box_get_active_id(GTK_COMBO_BOX(ld->watch_combo)))
		: NULL;
	int watch_bph = ld->watch_bph;
	// The tab may have been closed meanwhile
	if(current_measurement_tab(w) != tab) {
		g_free(watch);
		return;
	}

	int changed = 0;
	if(!measurement_same_lift_angle(la, old)) {
		changed = correct_tabs(w, op, la, old, every, watch_bph);
		gtk_spin_button_set_value(
			GTK_SPIN_BUTTON(w->la_spin_button), la); // the tab's, shown
	}
	if(watch && g_strcmp0(watch, w->project.watch_label)) {
		session_set_watch_label(w, watch);
		changed = 1;
	}
	g_free(watch);
	if(!changed) return;
	session_mark_changed(w);
	notes_refresh_snapshot(w);
	positional_window_update(w, 1);
	tg_queue_draw_tree(w->notebook);
}

/* How many runs and snapshots were measured with this lift angle */
static int count_lift_angle(struct main_window *w, double la)
{
	int pages = gtk_notebook_get_n_pages(GTK_NOTEBOOK(w->notebook)), same = 0;
	for(int i = 0; i < pages; i++) {
		GtkWidget *t = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), i);
		struct output_panel *o = g_object_get_data(G_OBJECT(t), "op-pointer");
		if(o && measurement_same_lift_angle(o->snst->la, la)) same++;
	}
	return same;
}

static GtkWidget *add_lift_label(GtkWidget *box, const char *text)
{
	GtkWidget *l = gtk_label_new(text);
	gtk_label_set_xalign(GTK_LABEL(l), 0);
	tg_box_pack(GTK_BOX(box), l, FALSE, FALSE, 0);
	return l;
}

static void wrap_lift_label(GtkWidget *l)
{
	gtk_label_set_wrap(GTK_LABEL(l), TRUE);
	gtk_label_set_max_width_chars(GTK_LABEL(l), 55);
}

/* A row of the grid: what it is, and its control */
static void add_lift_row(GtkWidget *grid, int row, const char *text, GtkWidget *control)
{
	GtkWidget *l = gtk_label_new(text);
	gtk_label_set_xalign(GTK_LABEL(l), 0);
	gtk_grid_attach(GTK_GRID(grid), l, 0, row, 1, 1);
	gtk_grid_attach(GTK_GRID(grid), control, 1, row, 1, 1);
}

/* The right watch, or the right lift angle */
static void add_lift_choices(struct lift_dialog *ld, GtkWidget *box)
{
	GtkWidget *grid = gtk_grid_new();
	gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
	gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
	tg_box_pack(GTK_BOX(box), grid, FALSE, FALSE, 0);

	ld->watch_combo = gtk_combo_box_text_new();
	/* TRANSLATORS: Edit > Correct watch or lift angle: no saved watch, only the lift angle typed */
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(ld->watch_combo), "", _("(lift angle only)"));
	gchar **names = list_watches(ld->w);
	for(int i = 0; names[i]; i++)
		gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(ld->watch_combo), names[i], names[i]);
	g_strfreev(names);
	gtk_combo_box_set_active_id(GTK_COMBO_BOX(ld->watch_combo), "");
	/* TRANSLATORS: Edit > Correct watch or lift angle: the saved watch it was measured on */
	add_lift_row(grid, 0, _("Watch"), ld->watch_combo);

	ld->spin = gtk_spin_button_new_with_range(MIN_LA, MAX_LA, 1);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(ld->spin), ld->old);
	// Enter accepts: a spin button is no entry in GTK 4, its text is
	gtk_text_set_activates_default(
		GTK_TEXT(gtk_editable_get_delegate(GTK_EDITABLE(ld->spin))), TRUE);
	/* TRANSLATORS: Edit > Correct watch or lift angle: the right lift angle, in degrees */
	add_lift_row(grid, 1, _("Correct lift angle (\xC2\xB0)"), ld->spin);
}

/* Only this measurement, or all those with the same lift angle, if there are others */
static void add_lift_scope(struct lift_dialog *ld, GtkWidget *box)
{
	int same = count_lift_angle(ld->w, ld->old);
	if(same <= 1) return;
	/* TRANSLATORS: Edit > Correct watch or lift angle: apply to the selected tab only */
	GtkWidget *only = gtk_check_button_new_with_label(_("Only this run or snapshot"));
	/* TRANSLATORS: Edit > Correct watch or lift angle; %d is how many runs and
	 * snapshots (2 or more), the other number their lift angle in degrees */
	gchar *text = g_strdup_printf(
		_("All the %d runs and snapshots measured with %.0f\xC2\xB0"), same, ld->old);
	ld->all = gtk_check_button_new_with_label(text);
	g_free(text);
	gtk_check_button_set_group(GTK_CHECK_BUTTON(ld->all), GTK_CHECK_BUTTON(only));
	gtk_check_button_set_active(GTK_CHECK_BUTTON(ld->all), TRUE);
	tg_box_pack(GTK_BOX(box), only, FALSE, FALSE, 0);
	tg_box_pack(GTK_BOX(box), ld->all, FALSE, FALSE, 0);
}

/* The dialog, empty. Returns the box of its contents. */
static GtkWidget *create_lift_dialog(struct lift_dialog *ld)
{
	/* TRANSLATORS: title of the dialog of Edit > Correct watch or lift angle */
	ld->dialog = gtk_dialog_new_with_buttons(_("Correct watch or lift angle"),
		GTK_WINDOW(ld->w->window), GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
		_("_Cancel"), GTK_RESPONSE_CANCEL,
		/* TRANSLATORS: button of Edit > Correct watch or lift angle */
		_("_Apply"), GTK_RESPONSE_ACCEPT, NULL);
	gtk_dialog_set_default_response(GTK_DIALOG(ld->dialog), GTK_RESPONSE_ACCEPT);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	tg_set_margin(box, 12);
	tg_box_pack(
		GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(ld->dialog))), box, TRUE, TRUE, 0);
	return box;
}

void handle_lift_angle(GtkWidget *m, struct main_window *w)
{
	UNUSED(m);
	GtkWidget *tab = current_measurement_tab(w);
	struct output_panel *op = tab ? g_object_get_data(G_OBJECT(tab), "op-pointer") : NULL;
	if(!op || w->calibrate || w->calibration_stop_pending) return;

	struct lift_dialog *ld = g_new0(struct lift_dialog, 1);
	ld->w = w;
	ld->s = op->snst;
	ld->watch_bph = -1;
	ld->tab = g_object_ref(tab);
	ld->old = op->snst->la;
	GtkWidget *box = create_lift_dialog(ld);

	GtkLabel *label = g_object_get_data(G_OBJECT(tab), "tab-label");
	/* TRANSLATORS: Edit > Correct watch or lift angle; %s is the tab title
	 * ("Run 2"), %d the beat rate, the other number the lift angle in degrees */
	gchar *text = g_strdup_printf(
		_("%s was measured at %d bph with a lift angle of %.0f\xC2\xB0."),
		label ? gtk_label_get_text(label) : "", measurement_bph(ld->s), ld->old);
	add_lift_label(box, text);
	g_free(text);
	add_lift_choices(ld, box);
	ld->warning = add_lift_label(box, NULL);
	wrap_lift_label(ld->warning);
	add_lift_scope(ld, box);
	/* TRANSLATORS: Edit > Correct watch or lift angle: the watch chosen also
	 * becomes the watch of the session (in the project details and the report) */
	ld->session_check =
		gtk_check_button_new_with_label(_("Also make it the watch of the session"));
	tg_toggle_set(GTK_WIDGET(ld->session_check), TRUE);
	tg_box_pack(GTK_BOX(box), ld->session_check, FALSE, FALSE, 0);
	wrap_lift_label(add_lift_label(box,
		_("The amplitudes are recalculated for the new lift angle; rates and beat "
		  "errors do not change. An amplitude that falls outside the accepted range becomes "
		  "unavailable. A line is added to the notes. The file changes only when you save.")));

	tg_show_all(ld->dialog);
	g_signal_connect_swapped(ld->watch_combo, "changed", G_CALLBACK(lift_dialog_changed), ld);
	lift_dialog_changed(ld);
	tg_dialog_open(ld->dialog, lift_dialog_answered, ld, lift_dialog_free);
}

/* Which tabs go when `tab` is deleted: itself and, for a run, its
 * snapshots. Returns how many (0 if tab is not a run or snapshot tab); the
 * list is to be freed with g_free(). */
static int delete_targets(struct main_window *w, GtkWidget *tab, GtkWidget ***targets)
{
	GtkWidget **tabs;
	const struct snapshot **snaps;
	int n = session_tabs(w, &tabs, &snaps);
	int index = -1;
	for(int i = 0; i < n; i++)
		if(tabs[i] == tab) index = i;
	unsigned char *deleted = g_new0(unsigned char, n + 1);
	int count = index >= 0 ? session_delete_marks(snaps, n, index, deleted) : 0;
	*targets = g_new0(GtkWidget *, count + 1);
	int k = 0;
	for(int i = 0; i < n; i++)
		if(deleted[i] && i != index) (*targets)[k++] = tabs[i];
	if(count) (*targets)[k++] = tab; // the run itself last, after its snapshots
	g_free(deleted);
	g_free(tabs);
	g_free(snaps);
	return count;
}

/* The tab whose deletion is asked, held until the answer */
struct delete_question {
	struct main_window *w;
	GtkWidget *tab;
};

static void delete_question_free(void *data)
{
	struct delete_question *q = data;
	g_object_unref(q->tab);
	g_free(q);
}

static void delete_answered(GtkWidget *dialog, int response, void *data)
{
	UNUSED(dialog);
	struct delete_question *q = data;
	struct main_window *w = q->w;
	GtkWidget *tab = q->tab;
	if(response != GTK_RESPONSE_ACCEPT) return;

	/* The main loop ran meanwhile: look the tabs up again (the end of a
	 * recording may have closed a run into a new tab meanwhile). A snapshot
	 * of the run being recorded may be deleted; the run itself is not a tab. */
	if(gtk_notebook_page_num(GTK_NOTEBOOK(w->notebook), tab) < 0) return;
	GtkWidget **targets;
	int count = delete_targets(w, tab, &targets);
	// Each tab, once removed, forgets its notes and marks the session
	// changed (handle_tab_closed)
	for(int i = 0; i < count; i++)
		tg_remove(targets[i]); // destroyed with its last reference
	g_free(targets);
	tabs_reorder(w);
	update_export_item(w);
	notes_refresh_snapshot(w);
	delete_update(w);
}

/* Delete the run or snapshot of `tab`, after asking. A run goes with the
 * snapshots taken in it. Nothing is renumbered, and the file on disk is
 * only changed by the next Save. The close button of a tab, the delete
 * button of the top bar and File > Delete… all come here. */
void delete_tab_ask(struct main_window *w, GtkWidget *tab)
{
	if(w->calibrate || w->calibration_stop_pending) return;
	struct output_panel *op = tab ? g_object_get_data(G_OBJECT(tab), "op-pointer") : NULL;
	if(!op) return; // the real-time tab (the run being recorded)
	int is_run = op->snst->saved_state;
	gchar *title = measurement_title(op->snst, g_object_get_data(G_OBJECT(tab), "tab-name"));
	GtkWidget **targets;
	int count = delete_targets(w, tab, &targets);
	g_free(targets);
	int snapshots = count - 1;

	gchar *question = is_run
		?
		/* TRANSLATORS: question before deleting a run; %s is its title, "Run 2 name" */
		g_strdup_printf(_("Delete the run \"%s\"?"), title)
		:
		/* TRANSLATORS: question before deleting a snapshot; %s is its title, "2.3 name (DU)" */
		g_strdup_printf(_("Delete the snapshot \"%s\"?"), title);
	gchar *detail;
	const char *file_note = _("The session file is not changed until it is saved.");
	if(!is_run)
		detail = g_strdup(file_note);
	else if(snapshots == 0)
		detail = g_strdup_printf("%s %s", _("It has no snapshots."), file_note);
	else if(snapshots == 1)
		detail = g_strdup_printf("%s %s", _("Its snapshot is deleted with it."), file_note);
	else {
		/* TRANSLATORS: before deleting a run; %d is the number of its snapshots, 2 or more */
		gchar *n = g_strdup_printf(_("Its %d snapshots are deleted with it."), snapshots);
		detail = g_strdup_printf("%s %s", n, file_note);
		g_free(n);
	}
	g_free(title);

	GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(w->window),
		GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_QUESTION,
		GTK_BUTTONS_NONE, "%s", question);
	gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d), "%s", detail);
	gtk_dialog_add_button(GTK_DIALOG(d), _("_Cancel"), GTK_RESPONSE_CANCEL);
	/* TRANSLATORS: button of the question before deleting a run or snapshot */
	GtkWidget *yes = gtk_dialog_add_button(GTK_DIALOG(d), _("_Delete"), GTK_RESPONSE_ACCEPT);
	tg_add_class(yes, TG_CLASS_DESTRUCTIVE);
	gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_CANCEL);
	g_free(question);
	g_free(detail);
	struct delete_question *q = g_new(struct delete_question, 1);
	q->w = w;
	q->tab = g_object_ref(tab);
	tg_dialog_open(d, delete_answered, q, delete_question_free);
}

/* The delete button of the top bar and File > Delete…: the tab shown */
void handle_delete(GtkWidget *widget, struct main_window *w)
{
	UNUSED(widget);
	delete_tab_ask(w, current_measurement_tab(w));
}

/* When the last closed run ended, 0 if unknown */
static int64_t last_run_end(struct main_window *w)
{
	GtkWidget **tabs;
	const struct snapshot **snaps;
	int n = session_tabs(w, &tabs, &snaps);
	int64_t end = session_last_run_end(snaps, n);
	g_free(tabs);
	g_free(snaps);
	return end;
}

/* Record or Pause, with its colour and tooltip */
static void record_button_update(struct main_window *w, int live)
{
	if(!w->record_button) return;
	tg_button_set_icon_label(w->record_button,
		live ? "media-playback-pause-symbolic" : "media-record-symbolic",
		live ?
		     /* TRANSLATORS: button: pause the run being recorded, without ending it. Short */
			_("Pause")
		     :
		     /* TRANSLATORS: button: start recording a run, or go on with a paused one. Short */
			_("Record"));
	// Red while a run is being recorded, the accent colour otherwise
	gtk_widget_remove_css_class(
		w->record_button, live ? TG_CLASS_SUGGESTED : TG_CLASS_DESTRUCTIVE);
	gtk_widget_add_css_class(
		w->record_button, live ? TG_CLASS_DESTRUCTIVE : TG_CLASS_SUGGESTED);
	gtk_widget_set_tooltip_text(w->record_button,
		live ? _("Pause the run.\n"
			 "No readings are recorded\n"
			 "until Record. The run\n"
			 "goes on, it does not end.")
			: w->recording ? _("Go on recording the\n"
					   "paused run. Settling\n"
					   "starts again.")
				       : _("Start recording a\n"
					   "new run. Its Trend\n"
					   "starts from zero."));
}

/* The title of the real-time tab */
static void live_tab_update(struct main_window *w, int live)
{
	if(!w->live_tab_label) return;
	/* TRANSLATORS: title of the real-time tab: "Real time ● Run 2" while
	 * recording, "Real time ❚❚ Run 2" while paused, "Real time ■ stopped"
	 * while no run is open */
	gchar *run = measurement_run_title(w->run_number);
	gchar *text = live ? g_strdup_printf("%s \xE2\x97\x8F %s", _("Real time"), run)
		: w->recording
		? g_strdup_printf("%s \xE2\x9D\x9A\xE2\x9D\x9A %s", _("Real time"), run)
		: g_strdup_printf("%s \xE2\x96\xA0 %s", _("Real time"), _("stopped"));
	gtk_label_set_text(GTK_LABEL(w->live_tab_label), text);
	g_free(text);
	g_free(run);
}

/* The Record / Pause and Stop buttons and the title of the real-time tab */
void record_update(struct main_window *w)
{
	keep_awake(w, w->recording && !w->zombie);
	int live = w->recording && !w->run_paused; // readings go to the run
	record_button_update(w, live);
	// A guided measurement can pause its run, but only its own Stop ends it
	mark_update(w);
	if(w->stop_button && w->record_button)
		gtk_widget_set_sensitive(w->stop_button, w->recording && gtk_widget_get_sensitive(w->record_button) && !test_window_active(w));
	live_tab_update(w, live);
	w->active_panel->paused = !w->recording ? OP_STOPPED : w->run_paused ? OP_PAUSED
									     : 0;
	gtk_widget_queue_draw(w->active_panel->trend_drawing_area);
	correlations_queue_draw(w->active_panel);
}

/* A run recorded from a WAV or FLAC file is named after the file and its
 * notes say so, as their first line (session_recording_run_name/_note).
 * Without a recording as the input, the run has no name. */
static void run_name_from_recording(struct main_window *w)
{
	free(w->run_name);
	w->run_name = NULL;
	const struct audio_file_info *info = audio_file_get_info();
	if(!info || !info->path) return;
	w->run_name = session_recording_run_name(info->path);

	gchar *origin = session_recording_note(info->path);
	// Notes kept from before (see run_start_new) may already say it
	if(!w->run_notes || !g_str_has_prefix(w->run_notes, origin)) {
		char *notes = session_note_prepend(origin, w->run_notes);
		free(w->run_notes);
		w->run_notes = notes;
	}
	g_free(origin);
}

/* Start recording a new run: its Trend starts from zero */
void run_start_new(struct main_window *w, int number)
{
	w->recording = 1;
	w->run_paused = 0;
	w->guided_hold = 0;
	w->run_number = number;
	if(number > w->run_number_used) w->run_number_used = number;
	w->run_start = g_get_real_time() / G_USEC_PER_SEC;
	w->run_last_snap = 0;
	// w->run_notes is kept: empty after a Stop that closed a run, or the
	// notes written in a run that had nothing to keep, which are not lost
	run_name_from_recording(w);
	if(w->last_live) {
		snapshot_destroy(w->last_live);
		w->last_live = NULL;
	}
	w->last_live_us = 0;
	trend_reset(w->active_panel->trend);
	trend_start_settling(w->active_panel->trend, w->settling_seconds);
	op_update_settling_status(w->active_panel);
	record_update(w);
	update_export_item(w);
	notes_refresh_snapshot(w);
}

/* Stop: the current run ends and goes to its own tab, kept as it is. A
 * run without any waveform has nothing to keep and leaves no tab. */
void run_close(struct main_window *w)
{
	struct snapshot *s = session_current_run(w);
	if(s) {
		struct output_panel *op = add_new_tab(s, w->run_name, w);
		op->trend = trend_clone(w->active_panel->trend);
		op_update_trend_pages(op);
		tab_keep(op);
		update_tab_label(op->panel);
		tabs_reorder(w);
		session_mark_changed(w);
		// Its notes went with it to its tab
		free(w->run_notes);
		w->run_notes = NULL;
	}
	// The name belongs to this run only
	free(w->run_name);
	w->run_name = NULL;
	w->recording = 0;
	w->run_paused = 0;
	w->guided_hold = 0;
	if(w->last_live) {
		snapshot_destroy(w->last_live);
		w->last_live = NULL;
	}
	trend_reset(w->active_panel->trend);
	op_update_settling_status(w->active_panel);
	record_update(w);
	update_export_item(w);
	gtk_widget_set_sensitive(w->snapshot_button, FALSE);
	notes_refresh_snapshot(w);
}

/* Pause: the run stays open, but its Trend gets no readings (and no
 * snapshot is taken) until Record, while the live display goes on. A guided
 * measurement pauses its position with it */
void run_pause(struct main_window *w)
{
	w->run_paused = 1;
	record_update(w);
	gtk_widget_set_sensitive(w->snapshot_button, FALSE);
	guided_window_update(w);
}

/* Record after Pause: the same run goes on, after a new settling time, as
 * the watch may have been moved or touched (settle). A mark of an event that
 * was not added, or a note, goes on without it. */
void run_resume(struct main_window *w, int settle)
{
	w->run_paused = 0;
	if(settle) trend_start_settling(w->active_panel->trend, w->settling_seconds);
	op_update_settling_status(w->active_panel);
	record_update(w);
	guided_window_update(w);
}

static int run_buttons_locked(struct main_window *w)
{
	return w->calibrate || w->calibration_stop_pending || test_window_active(w);
}

void handle_stop(GtkButton *b, struct main_window *w)
{
	UNUSED(b);
	if(run_buttons_locked(w) || !w->recording) return;
	run_close(w);
}

void handle_record(GtkButton *b, struct main_window *w)
{
	UNUSED(b);
	// During a guided measurement only its position can be paused and go on
	int guided_pause = w->recording && guided_window_can_pause(w);
	if(run_buttons_locked(w) && !guided_pause) return;
	if(w->recording) {
		if(w->run_paused)
			run_resume(w, 1);
		else
			run_pause(w);
		return;
	}
	// A new run; after a long break, say how long it was: the runs are
	// separate measurements and are not joined
	int64_t end = last_run_end(w);
	run_start_new(w, next_run_number(w));
	int64_t gap = w->run_start - end;
	if(session_gap_is_long(end, w->run_start) && w->session_bar) {
		char d[32];
		format_duration(d, sizeof(d), (double)gap);
		/* TRANSLATORS: notice when a new run starts; %s is a duration such as 3:10:00 */
		gchar *text = g_strdup_printf(
			_("The last run ended %s ago. The new run is a separate measurement: its Trend starts from zero."),
			d);
		gtk_info_bar_set_message_type(GTK_INFO_BAR(w->session_bar), GTK_MESSAGE_INFO);
		gtk_label_set_text(GTK_LABEL(w->session_bar_label), text);
		gtk_widget_set_visible(w->session_bar_use, FALSE);
		gtk_widget_show(w->session_bar);
		g_free(text);
	}
}

/* ---- A change that starts the Trend of the run over ---- */

/* From this length on, the Trend of the run in progress is not deleted
 * without asking */
#define LONG_TREND_S (10 * 60)

struct trend_change {
	struct main_window *w;
	trend_change_fn apply, restore;
	void *data;
	GDestroyNotify free_data;
};

static void trend_change_free(void *data)
{
	struct trend_change *c = data;
	if(c->free_data) c->free_data(c->data);
	g_free(c);
}

/* How long the Trend of the run being recorded is, in seconds; 0 if none */
static double recording_trend_seconds(struct main_window *w)
{
	const struct trend *t = w->active_panel ? w->active_panel->trend : NULL;
	if(!w->recording || !t || t->count < 1) return 0;
	return (double)(t->last_us - t->start_us) / G_USEC_PER_SEC;
}

static void trend_change_answered(GtkWidget *dialog, int response, void *data)
{
	UNUSED(dialog);
	struct trend_change *c = data;
	struct main_window *w = c->w;
	if(w->zombie) return;
	if(response == GTK_RESPONSE_REJECT) { // the Trend starts over, now
		op_reset_trend(w->active_panel);
		c->apply(w, c->data);
		return;
	}
	if(response != GTK_RESPONSE_ACCEPT && c->restore) { // Cancel, or closed
		c->restore(w, c->data);
		return;
	}
	// Close the run first (also when closed and nothing can be put back):
	// its Trend is kept in its tab, and a new run goes on
	if(w->recording && !test_window_active(w)) {
		run_close(w);
		run_start_new(w, next_run_number(w));
	}
	c->apply(w, c->data);
}

void run_confirm_trend_reset(struct main_window *w, trend_change_fn apply,
	trend_change_fn restore, void *data, GDestroyNotify free_data)
{
	double seconds = recording_trend_seconds(w);
	if(seconds < LONG_TREND_S) {
		apply(w, data);
		if(free_data) free_data(data);
		return;
	}
	struct trend_change *c = g_new(struct trend_change, 1);
	*c = (struct trend_change){w, apply, restore, data, free_data};
	int guided = test_window_active(w);
	char d[32];
	format_duration(d, sizeof(d), seconds);
	gchar *run = measurement_run_title(w->run_number);
	/* TRANSLATORS: question before a change of setting; %1$s is a run ("Run 3"), %2$s a duration such as 2:10:00 */
	gchar *text = g_strdup_printf(
		_("This change starts the Trend of %1$s over: its %2$s of readings would be deleted."),
		run, d);
	GtkWidget *q = gtk_message_dialog_new(GTK_WINDOW(w->window),
		GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_QUESTION,
		GTK_BUTTONS_NONE, "%s", text);
	gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(q), "%s",
		reserve_window_active(w)
			? _("The power reserve test ends, and its readings so far are lost.")
			: guided ? _("The guided measurement stops, and the positions measured so far are lost.")
				 : _("Close the run first to keep it, with its Trend, in its own tab, as Stop does. The new readings go to a new run."));
	if(restore) gtk_dialog_add_button(GTK_DIALOG(q), _("_Cancel"), GTK_RESPONSE_CANCEL);
	gtk_dialog_add_button(GTK_DIALOG(q), _("_Delete the Trend"), GTK_RESPONSE_REJECT);
	tg_mark_response(q, GTK_RESPONSE_REJECT, TG_CLASS_DESTRUCTIVE);
	if(!guided) {
		gtk_dialog_add_button(GTK_DIALOG(q), _("_Close the run first"), GTK_RESPONSE_ACCEPT);
		tg_mark_response(q, GTK_RESPONSE_ACCEPT, TG_CLASS_SUGGESTED);
	}
	gtk_dialog_set_default_response(
		GTK_DIALOG(q), guided ? (restore ? GTK_RESPONSE_CANCEL : GTK_RESPONSE_REJECT) : GTK_RESPONSE_ACCEPT);
	tg_dialog_open(q, trend_change_answered, c, trend_change_free);
	g_free(run);
	g_free(text);
}

/* ---- What the guided measurement (TG-11, guided_dialog.c) asks ---- */

int interface_guided_prepare_run(struct main_window *w, const char *note, const char *name)
{
	int empty = w->recording &&
		guided_run_is_empty(w->active_panel->trend->count, w->run_last_snap, w->run_notes);
	if(!empty) {
		if(w->recording) run_close(w);
		run_start_new(w, next_run_number(w));
	}
	w->run_paused = 0; // an empty run that was paused records the measurement
	if(name && *name) {
		free(w->run_name);
		w->run_name = strdup(name);
	}
	if(note && *note) {
		char *notes = session_note_prepend(note, w->run_notes);
		free(w->run_notes);
		w->run_notes = notes;
		notes_refresh_snapshot(w);
		session_mark_changed(w);
	}
	return w->run_number;
}

/* The position of the real-time tab, shown in the selector if it is the
 * selected tab; the caller starts the settling */
void interface_set_live_position(struct main_window *w, int position)
{
	if(position < POS_NONE || position >= POS_COUNT) position = POS_NONE;
	w->live_position = position;
	int p = gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook));
	GtkWidget *panel = p >= 0 ? gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), p) : NULL;
	if(panel && !g_object_get_data(G_OBJECT(panel), "op-pointer")) show_position(w, position);
}

/* Select the real-time tab (the only one without an output panel of its own) */
void interface_select_live_tab(struct main_window *w)
{
	int pages = gtk_notebook_get_n_pages(GTK_NOTEBOOK(w->notebook));
	for(int i = 0; i < pages; i++) {
		GtkWidget *panel = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), i);
		if(!g_object_get_data(G_OBJECT(panel), "op-pointer")) {
			gtk_notebook_set_current_page(GTK_NOTEBOOK(w->notebook), i);
			return;
		}
	}
}

void interface_toggle_pause(struct main_window *w)
{
	handle_record(NULL, w);
}

void interface_close_run(struct main_window *w)
{
	w->guided_hold = 0;
	if(w->recording) run_close(w);
}
