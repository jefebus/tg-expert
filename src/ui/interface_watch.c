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

/* The saved watches of the top bar (interface.c).
 * See interface_internal.h for what the files of the window share. */

#include "interface_internal.h"

/* ---- Saved watches (bph + lift angle presets stored in the config file) ---- */

/* Name of the watch selected in the combo box, or NULL for "(none)" */
const char *selected_watch(struct main_window *w)
{
	const gchar *id = gtk_combo_box_get_active_id(GTK_COMBO_BOX(w->watch_combo_box));
	return id && *id ? id : NULL;
}

void watch_update_buttons(struct main_window *w)
{
	// Watches change bph and lift angle, which are locked while calibrating
	int enabled = w->controls_active && !w->calibrate && !w->calibration_stop_pending;
	gtk_widget_set_sensitive(w->watch_combo_box, enabled);
	gtk_widget_set_sensitive(w->watch_save_button, enabled);
	gtk_widget_set_sensitive(w->watch_delete_button, enabled && selected_watch(w));
}

/* Select a watch by name without applying it (NULL selects "(none)") */
void watch_select(struct main_window *w, const char *name)
{
	w->watch_updating++;
	if(!name || !gtk_combo_box_set_active_id(GTK_COMBO_BOX(w->watch_combo_box), name))
		gtk_combo_box_set_active_id(GTK_COMBO_BOX(w->watch_combo_box), "");
	w->watch_updating--;
	watch_update_buttons(w);
}

/* Rebuild the combo box from the config file and select `name` */
void watch_populate(struct main_window *w, const char *name)
{
	GtkComboBoxText *c = GTK_COMBO_BOX_TEXT(w->watch_combo_box);
	w->watch_updating++;
	gtk_combo_box_text_remove_all(c);
	gtk_combo_box_text_append(c, "", _(WATCH_NONE_LABEL));
	gchar **names = list_watches(w);
	int i;
	for(i = 0; names[i]; i++)
		gtk_combo_box_text_append(c, names[i], names[i]);
	g_strfreev(names);
	w->watch_updating--;
	watch_select(w, name);
}

/* Select the remembered watch if the current bph/lift angle still match it */
void watch_restore(struct main_window *w)
{
	gchar *name = watch_remembered(w);
	watch_select(w, watch_matches(w, name, w->bph, w->la) ? name : NULL);
	g_free(name);
}

/* After a manual bph/lift angle edit, drop the selection if it no longer matches */
void watch_sync_selection(struct main_window *w)
{
	if(w->watch_updating) return;
	const char *name = selected_watch(w);
	if(name && !watch_matches(w, name, w->bph, w->la)) watch_select(w, NULL);
}

void watch_apply(struct main_window *w, int bph, double la)
{
	w->watch_updating++;
	set_bph_combo(w, bph);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->la_spin_button), la);
	w->watch_updating--;

	w->bph = bph;
	w->la = la;
	computer_clear_zero(w->computer); // even with the same bph and lift angle
	refresh_results(w);
	tg_queue_draw_tree(w->notebook);
}

/* A watch picked in the selector, and its settings */
struct watch_choice {
	gchar *name;
	int bph;
	double la;
};

static void watch_choice_free(void *data)
{
	struct watch_choice *c = data;
	g_free(c->name);
	g_free(c);
}

static void watch_choice_apply(struct main_window *w, void *data)
{
	struct watch_choice *c = data;
	watch_remember(w, c->name);
	watch_apply(w, c->bph, c->la);
}

/* Cancelled: the watch that matches the settings in use, if any, is shown */
static void watch_choice_restore(struct main_window *w, void *data)
{
	UNUSED(data);
	watch_restore(w);
}

/* The watch picked in the selector, allowed for the session: its bph and
 * lift angle are applied */
static void watch_change_allowed(struct main_window *w, int ok, void *data)
{
	UNUSED(data);
	if(!ok) return;
	const char *name = selected_watch(w);
	if(!name) {
		watch_remember(w, NULL);
		return;
	}

	int bph;
	double la;
	if(get_watch(w, name, &bph, &la)) {
		watch_populate(w, NULL);
		return;
	}
	// Another bph or lift angle starts a long Trend over: asked first
	const struct trend *t = w->active_panel->trend;
	struct watch_choice *c = g_new(struct watch_choice, 1);
	*c = (struct watch_choice){g_strdup(name), bph, la};
	if((bph && bph != t->bph) || la != t->la)
		run_confirm_trend_reset(w, watch_choice_apply, watch_choice_restore, c, watch_choice_free);
	else {
		watch_choice_apply(w, c);
		watch_choice_free(c);
	}
}

void handle_watch_change(GtkComboBox *b, struct main_window *w)
{
	UNUSED(b);
	if(w->watch_updating || !w->controls_active) return;
	watch_update_buttons(w);

	// The selected watch is the watch of the session: ask before changing it
	// when the session already has measurements (or put the selection back)
	session_watch_change(w, selected_watch(w), watch_change_allowed, NULL, NULL);
}

/* A yes/no question about a watch; @p done gets GTK_RESPONSE_YES or another */
static void watch_confirm(GtkWindow *parent, const char *text, tg_dialog_done done, void *data,
	GDestroyNotify free_data)
{
	GtkWidget *d = gtk_message_dialog_new(parent,
		GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_QUESTION,
		GTK_BUTTONS_YES_NO, "%s", text);
	tg_dialog_open(d, done, data, free_data);
}

/* The new watch, saved with the current bph and lift angle and selected */
static void watch_save_as(struct main_window *w, const char *name)
{
	watch_remember(w, name);
	set_watch(w, name, w->bph, w->la); // also writes the config file
	watch_populate(w, name);
	// The new watch is now selected: it becomes the watch of the session
	// as if picked in the selector (it has the current bph and lift angle)
	session_watch_change(w, name, NULL, NULL, NULL);
}

/* "Replace it?" for a name already saved, with the Save watch dialog open */
struct watch_replace {
	struct main_window *w;
	GtkWidget *save_dialog; // a reference is held
	gchar *name;
};

static void watch_replace_free(void *data)
{
	struct watch_replace *r = data;
	g_object_unref(r->save_dialog);
	g_free(r->name);
	g_free(r);
}

static void watch_replace_answered(GtkWidget *dialog, int response, void *data)
{
	UNUSED(dialog);
	struct watch_replace *r = data;
	// No: the Save watch dialog stays open for another name
	if(response != GTK_RESPONSE_YES) return;
	tg_window_destroy(r->save_dialog);
	watch_save_as(r->w, r->name);
}

/* Save in the Save watch dialog: a valid name new or confirmed */
static void watch_save_answered(GtkWidget *dialog, int response, void *data)
{
	struct main_window *w = data;
	if(response != GTK_RESPONSE_ACCEPT) return;
	GtkWidget *entry = g_object_get_data(G_OBJECT(dialog), "name-entry");
	gchar *t = g_strstrip(g_strdup(gtk_editable_get_text(GTK_EDITABLE(entry))));
	if(!watch_name_valid(t)) {
		gchar *msg = g_strdup_printf(
			_("Please enter a name of up to %d characters, without '[' or ']'."),
			WATCH_NAME_MAX);
		tg_message(GTK_WINDOW(dialog), GTK_MESSAGE_ERROR, msg, NULL);
		g_free(msg);
		g_free(t);
		tg_dialog_keep_open(dialog);
		return;
	}
	if(watch_exists(w, t)) {
		gchar *msg = g_strdup_printf(
			_("A watch named \"%s\" already exists.\nReplace it with the current settings?"),
			t);
		struct watch_replace *r = g_new(struct watch_replace, 1);
		r->w = w;
		r->save_dialog = g_object_ref(dialog);
		r->name = t;
		tg_dialog_keep_open(dialog);
		watch_confirm(GTK_WINDOW(dialog), msg, watch_replace_answered, r, watch_replace_free);
		g_free(msg);
		return;
	}
	watch_save_as(w, t);
	g_free(t);
}

void handle_watch_save(GtkButton *b, struct main_window *w)
{
	UNUSED(b);
	if(!w->controls_active) return;

	const char *sel = selected_watch(w);
	gchar *prefill = sel ? g_strdup(sel) : watch_remembered(w);

	GtkWidget *dialog = gtk_dialog_new_with_buttons(_("Save watch"), GTK_WINDOW(w->window),
		GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, _("_Cancel"),
		GTK_RESPONSE_CANCEL, _("_Save"), GTK_RESPONSE_ACCEPT, NULL);
	gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_ACCEPT);
	tg_mark_response(dialog, GTK_RESPONSE_ACCEPT, TG_CLASS_SUGGESTED);

	GtkWidget *area = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
	tg_set_margin(area, 10);
	gtk_box_set_spacing(GTK_BOX(area), 6);

	/* TRANSLATORS: "bph auto" is the text shown for automatic beat rate detection; it replaces %s in the next message */
	gchar *bph_text = w->bph ? g_strdup_printf("%d bph", w->bph) : g_strdup(_("bph auto"));
	gchar *text = g_strdup_printf(
		_("Save the current settings (%s, lift angle %g deg) as:"), bph_text, w->la);
	GtkWidget *label = gtk_label_new(text);
	gtk_label_set_xalign(GTK_LABEL(label), 0);
	tg_box_pack(GTK_BOX(area), label, FALSE, FALSE, 0);
	g_free(text);
	g_free(bph_text);

	GtkWidget *entry = gtk_entry_new();
	gtk_entry_set_max_length(GTK_ENTRY(entry), WATCH_NAME_MAX);
	gtk_entry_set_activates_default(GTK_ENTRY(entry), TRUE);
	gtk_entry_set_placeholder_text(GTK_ENTRY(entry), _("Watch name"));
	if(prefill) gtk_editable_set_text(GTK_EDITABLE(entry), prefill);
	tg_box_pack(GTK_BOX(area), entry, FALSE, FALSE, 0);
	g_free(prefill);

	tg_show_all(area);
	gtk_widget_grab_focus(entry);
	g_object_set_data(G_OBJECT(dialog), "name-entry", entry);
	tg_dialog_open(dialog, watch_save_answered, w, NULL);
}

/* The watch to delete, once confirmed */
struct watch_deletion {
	struct main_window *w;
	gchar *name;
};

static void watch_deletion_free(void *data)
{
	struct watch_deletion *d = data;
	g_free(d->name);
	g_free(d);
}

static void watch_delete_answered(GtkWidget *dialog, int response, void *data)
{
	UNUSED(dialog);
	struct watch_deletion *d = data;
	if(response != GTK_RESPONSE_YES) return;
	struct main_window *w = d->w;
	gchar *remembered = watch_remembered(w);
	if(remembered && !strcmp(remembered, d->name)) watch_remember(w, NULL);
	g_free(remembered);
	delete_watch(w, d->name); // also writes the config file
	watch_populate(w, NULL);
}

void handle_watch_delete(GtkButton *b, struct main_window *w)
{
	UNUSED(b);
	if(!w->controls_active) return;
	const char *sel = selected_watch(w);
	if(!sel) return;

	struct watch_deletion *d = g_new(struct watch_deletion, 1);
	d->w = w;
	d->name = g_strdup(sel);
	gchar *msg = g_strdup_printf(
		_("Delete the saved watch \"%s\"?\nThe current bph and lift angle are kept."),
		d->name);
	watch_confirm(GTK_WINDOW(w->window), msg, watch_delete_answered, d, watch_deletion_free);
	g_free(msg);
}
