/*
    tg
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

/* Edit > Combine runs…: two closed runs become one. The readings of the second
 * go right after those of the first, in the run of the first (its number, name
 * and start), and the second run is gone. So a position that went wrong can be
 * measured again on its own and joined to the rest, without repeating them all:
 * the evaluation by positions of the combined run has the positions of both.
 * The real-time tab of the combined run is that of the second, where it ended;
 * the notes of both are kept, the snapshots taken in the second go to the
 * combined run, and a note marks where the second starts on the Trend. */

#include "interface_internal.h"

static struct output_panel *tab_op(GtkWidget *tab);

static int by_run_number(const void *x, const void *y)
{
	struct output_panel *a = tab_op(*(GtkWidget *const *)x), *b = tab_op(*(GtkWidget *const *)y);
	return (a->snst->run > b->snst->run) - (a->snst->run < b->snst->run);
}

/* The closed runs of the session, in the order they were recorded */
static int run_tabs(struct main_window *w, GtkWidget ***runs)
{
	GtkWidget **tabs;
	const struct snapshot **snaps;
	int n = session_tabs(w, &tabs, &snaps);
	*runs = g_new0(GtkWidget *, n + 1);
	int k = 0;
	for(int i = 0; i < n; i++)
		if(snaps[i]->saved_state) (*runs)[k++] = tabs[i];
	g_free(tabs);
	g_free(snaps);
	qsort(*runs, k, sizeof(**runs), by_run_number);
	return k;
}

static struct output_panel *tab_op(GtkWidget *tab)
{
	return g_object_get_data(G_OBJECT(tab), "op-pointer");
}

static gchar *tab_title(GtkWidget *tab)
{
	return measurement_title(tab_op(tab)->snst, g_object_get_data(G_OBJECT(tab), "tab-name"));
}

/* Offered with two closed runs or more, but not while calibrating */
void combine_update(struct main_window *w)
{
	if(!w->combine_action) return;
	GtkWidget **runs;
	int n = run_tabs(w, &runs);
	g_free(runs);
	int enabled = n >= 2 && !w->calibrate && !w->calibration_stop_pending;
	if(menu_item_wanted(w->combine_action) != enabled)
		set_menu_item_enabled(w, w->combine_action, enabled);
}

/* The snapshots taken in run `from` now belong to run `to`, numbered after its own */
static void move_snapshots(struct main_window *w, int from, int to)
{
	GtkWidget **tabs;
	const struct snapshot **snaps;
	int n = session_tabs(w, &tabs, &snaps);
	int last = 0;
	for(int i = 0; i < n; i++)
		if(!snaps[i]->saved_state && snaps[i]->run == to) last = MAX(last, snaps[i]->snap);
	for(int i = 0; i < n; i++) {
		struct snapshot *s = tab_op(tabs[i])->snst;
		if(s->saved_state || s->run != from) continue;
		s->run = to;
		if(s->snap > 0) s->snap += last;
		update_tab_label(tabs[i]);
	}
	g_free(tabs);
	g_free(snaps);
}

static void combine_failed(struct main_window *w, int error, const struct trend *a, const struct trend *b)
{
	gchar *detail = error == TREND_APPEND_BPH
		/* TRANSLATORS: why two runs cannot be combined; the numbers are beat rates */
		? g_strdup_printf(_("They were measured at different beat rates, %d and %d bph."), a->bph, b->bph)
		: error == TREND_APPEND_FULL
			/* TRANSLATORS: why two runs cannot be combined */
			? g_strdup(_("Together they would have more readings or marks than a Trend can hold."))
			: g_strdup(_("There is not enough memory."));
	tg_message(GTK_WINDOW(w->window), GTK_MESSAGE_WARNING, _("The runs cannot be combined"), detail);
	g_free(detail);
}

/* The readings of `second` go after those of `first`, in a run that replaces both */
static void combine_runs(struct main_window *w, GtkWidget *first, GtkWidget *second)
{
	struct output_panel *a = tab_op(first), *b = tab_op(second);
	struct trend *t = trend_clone(a->trend);
	double join = 0;
	int error = t ? trend_append(t, b->trend, &join) : TREND_APPEND_MEMORY;
	if(error) {
		trend_free(t);
		combine_failed(w, error, a->trend, b->trend);
		return;
	}
	// Where the second starts, marked with its title
	gchar *title = tab_title(second);
	trend_add_mark(t, join, TREND_MARK_NOTE, title);

	/* The real-time tab of the second, where the combined run ended, with the lift
	 * angle of the first (the Trend has it too); the number, start and name of the
	 * first, and the notes of both */
	struct snapshot *s = snapshot_clone(b->snst);
	if(a->snst->la > 0 && s->la != a->snst->la) {
		s->la = a->snst->la;
		compute_results(s);
	}
	s->saved_state = 1;
	s->run = a->snst->run;
	s->run_start = a->snst->run_start ? a->snst->run_start : b->snst->run_start;
	const char *na = a->snst->notes && *a->snst->notes ? a->snst->notes : NULL;
	const char *nb = b->snst->notes && *b->snst->notes ? b->snst->notes : NULL;
	gchar *notes = na && nb ? g_strdup_printf("%s\n\n%s:\n%s", na, title, nb)
				: g_strdup(na ? na : nb ? nb
							: "");
	free(s->notes);
	s->notes = *notes ? strdup(notes) : NULL;
	g_free(notes);
	g_free(title);

	/* A new tab, as a run that ends, in place of the two: their tabs go, and the
	 * session is marked changed */
	int from = b->snst->run, to = a->snst->run;
	struct output_panel *op = add_new_tab(s, g_object_get_data(G_OBJECT(first), "tab-name"), w);
	op->trend = t;
	op_update_trend_pages(op);
	tab_keep(op);
	update_tab_label(op->panel);
	tg_remove(first);
	tg_remove(second);
	move_snapshots(w, from, to);
	tabs_reorder(w);
	gtk_notebook_set_current_page(GTK_NOTEBOOK(w->notebook),
		gtk_notebook_page_num(GTK_NOTEBOOK(w->notebook), op->panel));
	session_mark_changed(w);
	update_export_item(w);
	notes_refresh_snapshot(w);
	delete_update(w);
}

struct combine_dialog {
	struct main_window *w;
	GtkWidget *dialog, *first, *second, *ok;
	GtkWidget **runs; // references held while the dialog is open
	int count;
};

static void combine_dialog_free(void *data)
{
	struct combine_dialog *cd = data;
	for(int i = 0; i < cd->count; i++)
		g_object_unref(cd->runs[i]);
	g_free(cd->runs);
	g_free(cd);
}

static void combine_changed(GtkComboBox *combo, struct combine_dialog *cd)
{
	UNUSED(combo);
	int a = gtk_combo_box_get_active(GTK_COMBO_BOX(cd->first));
	int b = gtk_combo_box_get_active(GTK_COMBO_BOX(cd->second));
	gtk_widget_set_sensitive(cd->ok, a >= 0 && b >= 0 && a != b);
}

static void combine_answered(GtkWidget *dialog, int response, void *data)
{
	UNUSED(dialog);
	struct combine_dialog *cd = data;
	struct main_window *w = cd->w;
	if(response != GTK_RESPONSE_ACCEPT) return;
	int a = gtk_combo_box_get_active(GTK_COMBO_BOX(cd->first));
	int b = gtk_combo_box_get_active(GTK_COMBO_BOX(cd->second));
	if(a < 0 || b < 0 || a == b) return;
	// The main loop ran meanwhile: both must still be there
	GtkNotebook *nb = GTK_NOTEBOOK(w->notebook);
	if(gtk_notebook_page_num(nb, cd->runs[a]) < 0 || gtk_notebook_page_num(nb, cd->runs[b]) < 0)
		return;
	combine_runs(w, cd->runs[a], cd->runs[b]);
}

static GtkWidget *runs_combo(struct combine_dialog *cd, int active)
{
	GtkWidget *combo = gtk_combo_box_text_new();
	for(int i = 0; i < cd->count; i++) {
		gchar *title = tab_title(cd->runs[i]);
		char length[32];
		format_duration(length, sizeof(length), trend_elapsed(tab_op(cd->runs[i])->trend));
		gchar *text = g_strdup_printf("%s \xE2\x80\x94 %s", title, length);
		gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), text);
		g_free(text);
		g_free(title);
	}
	gtk_combo_box_set_active(GTK_COMBO_BOX(combo), active);
	g_signal_connect(combo, "changed", G_CALLBACK(combine_changed), cd);
	return combo;
}

void handle_combine(GtkWidget *widget, struct main_window *w)
{
	UNUSED(widget);
	if(w->calibrate || w->calibration_stop_pending) return;
	struct combine_dialog *cd = g_new0(struct combine_dialog, 1);
	cd->w = w;
	cd->count = run_tabs(w, &cd->runs);
	if(cd->count < 2) {
		combine_dialog_free(cd);
		return;
	}
	for(int i = 0; i < cd->count; i++)
		g_object_ref(cd->runs[i]);
	/* The run shown is added to the one recorded before it (the usual case: a position
	 * measured again after the rest); without one, the last two runs */
	int second = cd->count - 1;
	GtkWidget *shown = gtk_notebook_get_nth_page(
		GTK_NOTEBOOK(w->notebook), gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook)));
	for(int i = 1; i < cd->count; i++)
		if(cd->runs[i] == shown) second = i;
	int first = second - 1;
	if(cd->runs[0] == shown) {
		first = 0;
		second = 1;
	}

	/* TRANSLATORS: title of the dialog that joins two runs into one */
	cd->dialog = gtk_dialog_new_with_buttons(_("Combine runs"), GTK_WINDOW(w->window),
		GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, _("_Cancel"), GTK_RESPONSE_CANCEL,
		NULL);
	/* TRANSLATORS: button of the dialog that joins two runs into one */
	cd->ok = gtk_dialog_add_button(GTK_DIALOG(cd->dialog), _("C_ombine"), GTK_RESPONSE_ACCEPT);
	tg_add_class(cd->ok, TG_CLASS_SUGGESTED);
	gtk_dialog_set_default_response(GTK_DIALOG(cd->dialog), GTK_RESPONSE_ACCEPT);
	gtk_window_set_resizable(GTK_WINDOW(cd->dialog), FALSE);

	GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, TG_SPACE_MD);
	tg_set_margin(content, TG_SPACE_LG);
	tg_container_add(gtk_dialog_get_content_area(GTK_DIALOG(cd->dialog)), content);
	tg_box_pack(GTK_BOX(content),
		tg_help_label_new(_("The readings of the second run go right after those of the "
				    "first, in a single run with the number and name of the first. "
				    "The evaluation by positions then has the positions of both: a "
				    "position measured again in a run of its own completes the rest.")),
		FALSE, FALSE, 0);
	GtkWidget *list = tg_boxed_list_new();
	cd->first = runs_combo(cd, first);
	cd->second = runs_combo(cd, second);
	/* TRANSLATORS: dialog that joins two runs: the run that comes first */
	tg_list_row(list, _("First"), cd->first);
	/* TRANSLATORS: dialog that joins two runs: the run added after the first */
	tg_list_row(list, _("Then"), cd->second);
	tg_box_pack(GTK_BOX(content), list, FALSE, FALSE, 0);
	tg_box_pack(GTK_BOX(content),
		tg_help_label_new(_("The two runs are replaced by the combined one, and the "
				    "snapshots of the second go to it. To leave out a position that "
				    "went wrong, delete its range of the Trend first. The session "
				    "file is not changed until it is saved.")),
		FALSE, FALSE, 0);
	combine_changed(NULL, cd);
	tg_dialog_open(cd->dialog, combine_answered, cd, combine_dialog_free);
}
