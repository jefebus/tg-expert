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

/* The tabs of the window: the real-time tab, the runs and the snapshots.
 * See interface_internal.h for what the files of the window share. */

#include "interface_internal.h"

struct trend *current_trend(struct main_window *w, GtkWidget **tab)
{
	int page = gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook));
	GtkWidget *current =
		page >= 0 ? gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), page) : NULL;
	if(tab) *tab = current;
	if(!current) return NULL;
	struct output_panel *op = g_object_get_data(G_OBJECT(current), "op-pointer");
	if(op) return op->trend;
	return w->active_panel ? w->active_panel->trend : NULL;
}

struct trend *interface_selected_trend(struct main_window *w, int *kind, const char **name)
{
	GtkWidget *tab;
	struct trend *trend = current_trend(w, &tab);
	struct output_panel *op = tab ? g_object_get_data(G_OBJECT(tab), "op-pointer") : NULL;
	if(kind) *kind = !op ? 0 : op->snst->saved_state ? 1
							 : 2;
	if(name) *name = op ? g_object_get_data(G_OBJECT(tab), "tab-name") : NULL;
	return trend;
}

static int blank_string(char *s)
{
	if(!s) return 1;
	for(; *s; s++)
		if(!isspace((unsigned char)*s)) return 0;
	return 1;
}

/* The snapshot page of the notes panel follows the selected tab */
void notes_refresh_snapshot(struct main_window *w)
{
	if(!w->notes) return;
	int p = gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook));
	GtkWidget *panel = p >= 0 ? gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), p) : NULL;
	struct output_panel *op = panel ? g_object_get_data(G_OBJECT(panel), "op-pointer") : NULL;
	if(op) {
		GtkLabel *label = g_object_get_data(G_OBJECT(panel), "tab-label");
		notes_panel_show_measurement(
			w->notes, &op->snst->notes, label ? gtk_label_get_text(label) : NULL, NULL);
	} else if(w->recording) {
		// The real-time tab: the notes of the run being recorded, which go
		// with it to its tab on Pause and into the file on Save
		gchar *run = measurement_run_title(w->run_number);
		/* TRANSLATORS: the run being recorded, in the notes panel; %s is "Run 2" */
		gchar *title = g_strdup_printf(_("%s (in progress)"), run);
		notes_panel_show_measurement(w->notes, &w->run_notes, title, NULL);
		g_free(title);
		g_free(run);
	} else
		notes_panel_show_measurement(w->notes, NULL, NULL,
			_("Paused: no run is being recorded. Select a run or snapshot tab to write its notes, or press Record."));
}

void handle_tab_changed(GtkNotebook *nbk, GtkWidget *panel, guint x, struct main_window *w)
{
	UNUSED(nbk);
	UNUSED(x);
	// These are NULL for the Real Time tab
	struct output_panel *op = g_object_get_data(G_OBJECT(panel), "op-pointer");
	char *tab_name = g_object_get_data(G_OBJECT(panel), "tab-name");

	controls_active(w, !op);
	positional_window_update(w, 1);

	update_position_combo(w);
	GtkWidget *name_label = g_object_get_data(G_OBJECT(w->snapshot_name_entry), "name-label");
	if(name_label && op)
		gtk_label_set_text(GTK_LABEL(name_label),
			op->snst->saved_state
				?
				/* TRANSLATORS: label of the name field on a run tab */
				_("Current run:")
				: _("Current snapshot:"));

	int bph, cal;
	double la;
	if(op) {
		w->session_updating++; // showing the name is not renaming
		gtk_entry_set_text(GTK_ENTRY(w->snapshot_name_entry), tab_name ? tab_name : "");
		w->session_updating--;
		show_position(w, op->snst->saved_state ? POS_NONE : op->snst->position);
		bph = op->snst->bph;
		cal = op->snst->cal;
		la = op->snst->la;
	} else {
		show_position(w, w->live_position);
		bph = w->bph;
		cal = w->cal;
		la = w->la;
	}

	set_bph_combo(w, bph);

	gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->la_spin_button), la);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->cal_spin_button), cal);
	update_export_item(w);
	notes_refresh_snapshot(w);
	delete_update(w);

	// Snapshot tabs show their own bph/la, so no saved watch is selected there
	if(op)
		watch_select(w, NULL);
	else
		watch_restore(w);
}

void handle_tab_closed(GtkNotebook *nbk, GtkWidget *panel, guint x, struct main_window *w)
{
	UNUSED(x);
	if(gtk_notebook_get_n_pages(nbk) == 1 && !w->zombie) {
		gtk_notebook_set_show_tabs(GTK_NOTEBOOK(nbk), FALSE);
		gtk_notebook_set_show_border(GTK_NOTEBOOK(nbk), FALSE);
	}
	// Now, are we sure that we are not going to segfault?
	struct output_panel *op = g_object_get_data(G_OBJECT(panel), "op-pointer");
	if(op) {
		if(!w->zombie) // when closing, the panel is being destroyed too
			notes_panel_forget(w->notes, &op->snst->notes);
		op_destroy(op);
	}
	free(g_object_get_data(G_OBJECT(panel), "tab-name"));
	g_object_set_data(G_OBJECT(panel), "tab-name", NULL);
	if(op && !w->zombie) session_mark_changed(w); // ignored while the session is being replaced
}

/* The close button of a run or snapshot tab deletes it, after asking, as
 * the delete button of the top bar does (TG-35): a tab is never just hidden */
static void handle_close_tab(GtkButton *b, struct output_panel *p)
{
	UNUSED(b);
	struct main_window *w = g_object_get_data(G_OBJECT(p->panel), "main-window");
	if(w) delete_tab_ask(w, p->panel);
}

/* ---- Watch position of snapshots ---- */

/* The names and codes of the positions are in watch_position.c */

/* The titles of runs and snapshots are made by measurement.c */

void update_tab_label(GtkWidget *panel)
{
	GtkLabel *label = g_object_get_data(G_OBJECT(panel), "tab-label");
	struct output_panel *op = g_object_get_data(G_OBJECT(panel), "op-pointer");
	if(!label || !op) return;

	gchar *text = measurement_title(op->snst, g_object_get_data(G_OBJECT(panel), "tab-name"));
	gtk_label_set_text(label, text);
	g_free(text);
	// A snapshot says which run it was taken in
	gchar *tip = !op->snst->saved_state && op->snst->run > 0 ? measurement_run_title(op->snst->run) : NULL;
	gtk_widget_set_tooltip_text(GTK_WIDGET(label), tip);
	g_free(tip);
}

void handle_name_change(GtkEntry *e, struct main_window *w)
{
	int p = gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook));
	GtkWidget *panel = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), p);
	if(!g_object_get_data(G_OBJECT(panel), "op-pointer")) return; // real-time tab
	if(w->session_updating) return;				      // the entry is only showing the name
	char *old = g_object_get_data(G_OBJECT(panel), "tab-name");
	char *name = (char *)gtk_entry_get_text(e);
	name = blank_string(name) ? NULL : strdup(name);
	int changed = g_strcmp0(old, name) != 0;
	free(old);
	g_object_set_data(G_OBJECT(panel), "tab-name", name);
	update_tab_label(panel);
	notes_refresh_snapshot(w); // the notes show the new title
	if(changed) session_mark_changed(w);
}

void handle_position_change(GtkComboBox *b, struct main_window *w)
{
	if(w->position_updating) return;
	int p = gtk_notebook_get_current_page(GTK_NOTEBOOK(w->notebook));
	GtkWidget *panel = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), p);
	struct output_panel *op = g_object_get_data(G_OBJECT(panel), "op-pointer");

	int pos = gtk_combo_box_get_active(b);
	if(pos < POS_NONE || pos >= POS_COUNT) pos = POS_NONE;
	if(!op) {
		// Real-time tab: remember it for the next snapshot
		if(pos != w->live_position && w->live_position != POS_NONE) {
			trend_start_settling(w->active_panel->trend, w->settling_seconds);
			op_update_settling_status(w->active_panel);
		}
		w->live_position = pos;
		return;
	}
	if(GPOINTER_TO_INT(g_object_get_data(G_OBJECT(panel), "from-file"))) {
		show_position(w, op->snst->position); // kept as it was saved
		return;
	}
	if(op->snst->position == pos) return;
	op->snst->position = pos;
	update_tab_label(panel);
	notes_refresh_snapshot(w);
	session_mark_changed(w);
}

/* Show a position in the combo box without triggering a change */
void show_position(struct main_window *w, int pos)
{
	if(pos < POS_NONE || pos >= POS_COUNT) pos = POS_NONE;
	w->position_updating++;
	gtk_combo_box_set_active(GTK_COMBO_BOX(w->snapshot_position_combo), pos);
	w->position_updating--;
}

#ifdef WIN_XP
static GtkWidget *image_from_file(char *filename)
{
	char *dir = g_win32_get_package_installation_directory_of_module(NULL);
	char *s = dir ? g_build_filename(dir, filename, NULL) : g_strdup(filename);
	GtkWidget *img = gtk_image_new_from_file(s);
	g_free(s);
	g_free(dir);
	return img;
}
#endif

GtkWidget *make_tab_label(char *name, struct output_panel *panel_to_close)
{
	GtkWidget *hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);

	/* TRANSLATORS: tab titles, short. "Real time" is the live measurement tab, "Snapshot" a kept measurement */
	const char *nm = panel_to_close ? name ? name : _("Snapshot") : _("Real time");
	GtkWidget *icon = NULL;
	if(panel_to_close) {
		// A camera on snapshot tabs, so that they stand apart from runs
		// (update_tab_label() hides it on runs)
		icon = gtk_image_new_from_icon_name("camera-photo-symbolic", GTK_ICON_SIZE_MENU);
		gtk_widget_set_margin_start(icon, 4);
		gtk_box_pack_start(GTK_BOX(hbox), icon, FALSE, FALSE, 0);
	}
	GtkWidget *label = gtk_label_new(nm);
	gtk_box_pack_start(GTK_BOX(hbox), label, FALSE, FALSE, 5);

	if(panel_to_close) {
		g_object_set_data(G_OBJECT(panel_to_close->panel), "tab-icon", icon);
#ifdef WIN_XP
		GtkWidget *image = image_from_file("window-close.png");
#else
		GtkWidget *image =
			gtk_image_new_from_icon_name("window-close-symbolic", GTK_ICON_SIZE_MENU);
#endif
		GtkWidget *button = gtk_button_new();
		gtk_button_set_image(GTK_BUTTON(button), image);
		gtk_button_set_relief(GTK_BUTTON(button), GTK_RELIEF_NONE);
		// Closing a run or snapshot tab deletes it, after asking (TG-35)
		gtk_widget_set_tooltip_text(button,
			_("Delete this run or snapshot from the session.\n"
			  "A run is deleted with its snapshots."));
		g_signal_connect(button, "clicked", G_CALLBACK(handle_close_tab), panel_to_close);
		gtk_box_pack_start(GTK_BOX(hbox), button, FALSE, FALSE, 0);
		g_object_set_data(G_OBJECT(panel_to_close->panel), "tab-close", button);
		g_object_set_data(G_OBJECT(panel_to_close->panel), "op-pointer", panel_to_close);
		g_object_set_data(G_OBJECT(panel_to_close->panel), "tab-label", label);
		g_object_set_data(
			G_OBJECT(panel_to_close->panel), "tab-name", name ? strdup(name) : NULL);
		update_tab_label(panel_to_close->panel);
	}

	gtk_widget_show_all(hbox);
	// icon only exists with panel_to_close; runs have no camera
	if(icon && panel_to_close && panel_to_close->snst->saved_state) gtk_widget_hide(icon);

	return hbox;
}

void handle_paperstrip_settings_changed(
	void *data, double tick_seconds, double window_seconds)
{
	struct main_window *w = data;
	w->paperstrip_tick_seconds = tick_seconds;
	w->paperstrip_window_seconds = window_seconds;
	save_on_change(w);
}

/* Readings of the Trend of a tab were deleted (TG-45): the session changed, and what
 * shows that Trend elsewhere follows */
void handle_trend_changed(void *data, struct output_panel *op)
{
	UNUSED(op);
	struct main_window *w = data;
	session_mark_changed(w);
	update_export_item(w);
	positional_window_update(w, 1);
}

void handle_settling_setting_changed(void *data, int seconds)
{
	struct main_window *w = data;
	w->settling_seconds = seconds;
	save_on_change(w);
}

struct output_panel *add_new_tab(struct snapshot *s, char *name, struct main_window *w)
{
	struct output_panel *op = init_output_panel(NULL, s, 5);
	op_set_paperstrip_settings(op, w->active_panel->paperstrip_tick_seconds,
		w->active_panel->paperstrip_window_seconds);
	op_set_trend_changed_callback(op, handle_trend_changed, w);
	g_object_set_data(G_OBJECT(op->panel), "main-window", w); // for its close button
	GtkWidget *label = make_tab_label(name, op);
	gtk_widget_show_all(op->panel);

	op_set_border(w->active_panel, 5);
	gtk_notebook_set_show_tabs(GTK_NOTEBOOK(w->notebook), TRUE);
	gtk_notebook_set_show_border(GTK_NOTEBOOK(w->notebook), TRUE);
	gtk_notebook_append_page(GTK_NOTEBOOK(w->notebook), op->panel, label);
	// The order is kept by tabs_reorder(): not by dragging
	gtk_notebook_set_tab_reorderable(GTK_NOTEBOOK(w->notebook), op->panel, FALSE);
	return op;
}

struct tab_order {
	GtkWidget *tab;
	const struct snapshot *s;
	int index;
};

static int tab_order_compare(const void *pa, const void *pb)
{
	const struct tab_order *a = pa, *b = pb;
	return measurement_order_compare(a->s, a->index, b->s, b->index);
}

void tabs_reorder(struct main_window *w)
{
	int pages = gtk_notebook_get_n_pages(GTK_NOTEBOOK(w->notebook));
	struct tab_order *t = g_new0(struct tab_order, pages + 1);
	int n = 0;
	for(int i = 0; i < pages; i++) {
		GtkWidget *tab = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), i);
		struct output_panel *op = g_object_get_data(G_OBJECT(tab), "op-pointer");
		if(!op) continue; // the real-time tab stays the first one
		t[n].tab = tab;
		t[n].s = op->snst;
		t[n].index = i;
		n++;
	}
	qsort(t, n, sizeof(*t), tab_order_compare);
	gtk_notebook_reorder_child(GTK_NOTEBOOK(w->notebook), w->active_panel->panel, 0);
	for(int i = 0; i < n; i++)
		gtk_notebook_reorder_child(GTK_NOTEBOOK(w->notebook), t[i].tab, i + 1);
	g_free(t);
}

/* The number of the next snapshot of a run: one after the highest taken in
 * it. Closing or deleting a snapshot does not renumber the others. */
static int next_snap_number(struct main_window *w, int run)
{
	int pages = gtk_notebook_get_n_pages(GTK_NOTEBOOK(w->notebook));
	const struct snapshot **taken = g_new0(const struct snapshot *, pages + 1);
	for(int i = 0; i < pages; i++) {
		GtkWidget *tab = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), i);
		struct output_panel *op = g_object_get_data(G_OBJECT(tab), "op-pointer");
		taken[i] = op ? op->snst : NULL;
	}
	int next = measurement_next_snap(
		taken, pages, run, run == w->run_number ? w->run_last_snap : 0);
	g_free(taken);
	w->run_last_snap = next;
	return next;
}

void handle_snapshot(GtkButton *b, struct main_window *w)
{
	UNUSED(b);
	if(w->active_snapshot->calibrate || !w->recording) return;
	struct snapshot *s = snapshot_clone(w->active_snapshot);
	s->timestamp = get_timestamp(s->is_light);
	s->wall_time = g_get_real_time() / G_USEC_PER_SEC; // when it was taken
	s->audio_status = w->active_panel->audio_status;
	s->position = w->live_position; // can still be changed on the snapshot tab
	s->run = w->run_number;
	s->snap = next_snap_number(w, s->run);
	// Titled by its numbers ("2.3"); the user may add a name
	struct output_panel *op = add_new_tab(s, NULL, w);
	// A snapshot is the moment: waveforms and paper strip. The recording goes
	// on, so its Trend belongs to the run, not to the snapshot.
	op->trend = NULL;
	op_update_trend_pages(op);
	update_tab_label(op->panel);
	tabs_reorder(w);
	update_export_item(w);
	session_mark_changed(w);
}

/* Keyboard shortcut for the most frequent action: Ctrl+Space takes a snapshot.
 * A chord is used because a plain key would clash with typing in the entries
 * and with the focused button. It presses the button itself, so it is only
 * available when the button is: real-time tab, measurable signal, not calibrating. */
gboolean handle_key_press(GtkWidget *widget, GdkEventKey *event, struct main_window *w)
{
	UNUSED(widget);
	guint mods = event->state & gtk_accelerator_get_default_mod_mask();
	if(mods == GDK_CONTROL_MASK && event->keyval == GDK_KEY_space) {
		if(gtk_widget_get_visible(w->snapshot_button) &&
			gtk_widget_get_sensitive(w->snapshot_button))
			gtk_button_clicked(GTK_BUTTON(w->snapshot_button));
		return TRUE;
	}
	return FALSE;
}

/* The tab of a run or snapshot whose measurement is kept as it is: its
 * position cannot change. Like any run or snapshot it keeps its close
 * button, which deletes it after a question (delete_tab_ask). */
void tab_keep(struct output_panel *op)
{
	g_object_set_data(G_OBJECT(op->panel), "from-file", GINT_TO_POINTER(1));
}

/* The run and snapshot tabs (not the real-time tab), in their order, and
 * their measurements. Free both with g_free(). */
int session_tabs(struct main_window *w, GtkWidget ***tabs, const struct snapshot ***snaps)
{
	int pages = gtk_notebook_get_n_pages(GTK_NOTEBOOK(w->notebook));
	*tabs = g_new0(GtkWidget *, pages + 1);
	*snaps = g_new0(const struct snapshot *, pages + 1);
	int n = 0;
	for(int i = 0; i < pages; i++) {
		GtkWidget *tab = gtk_notebook_get_nth_page(GTK_NOTEBOOK(w->notebook), i);
		struct output_panel *op = g_object_get_data(G_OBJECT(tab), "op-pointer");
		if(!op) continue;
		(*tabs)[n] = tab;
		(*snaps)[n++] = op->snst;
	}
	return n;
}
