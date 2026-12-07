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
	header_update(w);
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
	refresh_results(w);
	gtk_widget_queue_draw(w->notebook);
}

void handle_watch_change(GtkComboBox *b, struct main_window *w)
{
	UNUSED(b);
	if(w->watch_updating || !w->controls_active) return;
	watch_update_buttons(w);

	// The selected watch is the watch of the session: ask before changing it
	// when the session already has measurements (or put the selection back)
	if(!session_watch_change_allowed(w, selected_watch(w))) return;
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
	watch_remember(w, name);
	watch_apply(w, bph, la);
}

static void watch_message(struct main_window *w, GtkMessageType type, const char *text)
{
	GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(w->window),
		GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, type, GTK_BUTTONS_CLOSE, "%s",
		text);
	gtk_dialog_run(GTK_DIALOG(d));
	gtk_widget_destroy(d);
}

static int watch_confirm(struct main_window *w, const char *text)
{
	GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(w->window),
		GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_QUESTION,
		GTK_BUTTONS_YES_NO, "%s", text);
	int ret = gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_YES;
	gtk_widget_destroy(d);
	return ret;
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
	gtk_container_set_border_width(GTK_CONTAINER(area), 10);
	gtk_box_set_spacing(GTK_BOX(area), 6);

	/* TRANSLATORS: "bph guess" is the text shown for automatic beat rate detection; it replaces %s in the next message */
	gchar *bph_text = w->bph ? g_strdup_printf("%d bph", w->bph) : g_strdup(_("bph guess"));
	gchar *text = g_strdup_printf(
		_("Save the current settings (%s, lift angle %g deg) as:"), bph_text, w->la);
	GtkWidget *label = gtk_label_new(text);
	gtk_label_set_xalign(GTK_LABEL(label), 0);
	gtk_box_pack_start(GTK_BOX(area), label, FALSE, FALSE, 0);
	g_free(text);
	g_free(bph_text);

	GtkWidget *entry = gtk_entry_new();
	gtk_entry_set_max_length(GTK_ENTRY(entry), WATCH_NAME_MAX);
	gtk_entry_set_activates_default(GTK_ENTRY(entry), TRUE);
	gtk_entry_set_placeholder_text(GTK_ENTRY(entry), _("Watch name"));
	if(prefill) gtk_entry_set_text(GTK_ENTRY(entry), prefill);
	gtk_box_pack_start(GTK_BOX(area), entry, FALSE, FALSE, 0);
	g_free(prefill);

	gtk_widget_show_all(area);
	gtk_widget_grab_focus(entry);

	gchar *name = NULL;
	while(gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
		gchar *t = g_strstrip(g_strdup(gtk_entry_get_text(GTK_ENTRY(entry))));
		if(!watch_name_valid(t)) {
			gchar *msg = g_strdup_printf(
				_("Please enter a name of up to %d characters, without '[' or ']'."),
				WATCH_NAME_MAX);
			watch_message(w, GTK_MESSAGE_ERROR, msg);
			g_free(msg);
			g_free(t);
			continue;
		}
		if(watch_exists(w, t)) {
			gchar *msg = g_strdup_printf(
				_("A watch named \"%s\" already exists.\nReplace it with the current settings?"),
				t);
			int ok = watch_confirm(w, msg);
			g_free(msg);
			if(!ok) {
				g_free(t);
				continue;
			}
		}
		name = t;
		break;
	}
	gtk_widget_destroy(dialog);

	if(name) {
		watch_remember(w, name);
		set_watch(w, name, w->bph, w->la); // also writes the config file
		watch_populate(w, name);
		// The new watch is now selected: it becomes the watch of the session
		// as if picked in the selector (it has the current bph and lift angle)
		session_watch_change_allowed(w, name);
		g_free(name);
	}
}

void handle_watch_delete(GtkButton *b, struct main_window *w)
{
	UNUSED(b);
	if(!w->controls_active) return;
	const char *sel = selected_watch(w);
	if(!sel) return;

	gchar *name = g_strdup(sel);
	gchar *msg = g_strdup_printf(
		_("Delete the saved watch \"%s\"?\nThe current bph and lift angle are kept."),
		name);
	if(watch_confirm(w, msg)) {
		gchar *remembered = watch_remembered(w);
		if(remembered && !strcmp(remembered, name)) watch_remember(w, NULL);
		g_free(remembered);
		delete_watch(w, name); // also writes the config file
		watch_populate(w, NULL);
	}
	g_free(msg);
	g_free(name);
}
