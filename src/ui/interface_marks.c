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

/* Marks of events on the Trend of the run being recorded: the watch adjusted
 * (regulator, stud), wound, or anything else, with an optional text. The Mark
 * button of the measurement bar, Edit > Mark an event… (Ctrl+M, from any tab)
 * and the button of the live Trend page ask for the kind and the text;
 * the mark is at the moment the button was pressed, also while the run is
 * paused (winding the watch during a pause is usual). While the dialog is
 * open the run is paused, so that the mark and what follows it meet: after an
 * adjustment or winding the readings settle again from when the dialog closes,
 * as after a change of position, and nothing is recorded in between. */

#include "interface_internal.h"

struct mark_dialog {
	struct main_window *w;
	GtkWidget *kinds[TREND_MARK_KINDS], *entry;
	double t;	       // when it was asked, s since the start of the Trend
	gint64 trend_start_us; // of that Trend, to see if it started over meanwhile
	int run;
	int paused_here; // the dialog paused the run, and goes on with it when it closes
};

/* Marks can be set on the run being recorded, also paused, but not while calibrating */
static int marks_available(struct main_window *w)
{
	return w->recording && !w->calibrate && !w->calibration_stop_pending &&
		w->active_panel && w->active_panel->trend;
}

/* The Mark button, Edit > Mark an event… and the button of the live Trend page */
void mark_update(struct main_window *w)
{
	int available = marks_available(w);
	if(w->mark_button) gtk_widget_set_sensitive(w->mark_button, available);
	if(w->active_panel && w->active_panel->trend_mark_button)
		gtk_widget_set_sensitive(w->active_panel->trend_mark_button, available);
	if(w->mark_action && menu_item_wanted(w->mark_action) != available)
		set_menu_item_enabled(w, w->mark_action, available);
}

/* The mark added (accepted), with its kind; 0 if none */
static int add_mark(struct mark_dialog *md, int *kind)
{
	struct main_window *w = md->w;
	*kind = TREND_MARK_NOTE;
	for(int k = 0; k < TREND_MARK_KINDS; k++)
		if(tg_toggle_get(md->kinds[k])) *kind = k;
	w->mark_kind = *kind; // proposed next time
	// The run may have ended meanwhile, or its Trend started over: then it is now
	if(!marks_available(w) || w->run_number != md->run) return 0;
	struct trend *t = w->active_panel->trend;
	double at = md->trend_start_us && t->start_us != md->trend_start_us ? trend_now_s(t) : md->t;
	if(trend_add_mark(t, at, *kind, gtk_editable_get_text(GTK_EDITABLE(md->entry)))) {
		tg_message(GTK_WINDOW(w->window), GTK_MESSAGE_WARNING, _("The mark was not added"),
			_("A Trend has at most 1000 marks."));
		return 0;
	}
	session_mark_changed(w);
	gtk_widget_queue_draw(w->active_panel->trend_drawing_area);
	return 1;
}

static void mark_answered(GtkWidget *dialog, int response, void *data)
{
	UNUSED(dialog);
	struct mark_dialog *md = data;
	struct main_window *w = md->w;
	int kind = TREND_MARK_NOTE;
	int added = response == GTK_RESPONSE_ACCEPT && add_mark(md, &kind);
	/* The run paused by the dialog goes on, if it is still the one paused. The watch
	 * was touched after an adjustment or winding: the readings settle again from now,
	 * right after the mark. A run paused by the user stays paused; Record settles. */
	if(md->paused_here && w->recording && w->run_paused && w->run_number == md->run)
		run_resume(w, added && kind != TREND_MARK_NOTE);
}

void handle_mark(GtkButton *b, struct main_window *w)
{
	UNUSED(b);
	if(!marks_available(w)) return;
	struct trend *t = w->active_panel->trend;
	struct mark_dialog *md = g_new0(struct mark_dialog, 1);
	md->w = w;
	md->t = trend_now_s(t);
	md->trend_start_us = t->count || t->emptied ? t->start_us : 0;
	md->run = w->run_number;
	/* Nothing is recorded while the dialog is open (see above); but a power reserve
	 * test follows the watch as it runs down, and is not paused */
	if(!w->run_paused && !reserve_window_active(w)) {
		run_pause(w);
		md->paused_here = 1;
	}

	/* TRANSLATORS: title of the dialog that adds a mark of an event to the Trend */
	GtkWidget *dialog = gtk_dialog_new_with_buttons(_("Mark on the Trend"),
		GTK_WINDOW(w->window), GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
		_("_Cancel"), GTK_RESPONSE_CANCEL,
		/* TRANSLATORS: button of the dialog that adds a mark to the Trend */
		_("Add _Mark"), GTK_RESPONSE_ACCEPT, NULL);
	gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_ACCEPT);
	tg_mark_response(dialog, GTK_RESPONSE_ACCEPT, TG_CLASS_SUGGESTED);
	gtk_window_set_resizable(GTK_WINDOW(dialog), FALSE);

	GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, TG_SPACE_SM);
	tg_set_margin(content, TG_SPACE_LG);
	tg_container_add(gtk_dialog_get_content_area(GTK_DIALOG(dialog)), content);
	char at[32];
	format_duration(at, sizeof(at), md->t);
	gchar *run = measurement_run_title(w->run_number);
	/* TRANSLATORS: the dialog that adds a mark to the Trend; the first %s is a time
	 * since the start such as 1:05:30, the second the run ("Run 2") */
	gchar *when = g_strdup_printf(_("At %s of %s."), at, run);
	tg_box_pack(GTK_BOX(content), tg_help_label_new(when), FALSE, FALSE, 0);
	g_free(when);
	g_free(run);

	static const char *const kinds[TREND_MARK_KINDS] = {
		/* TRANSLATORS: kind of mark in the dialog that adds one: anything else */
		[TREND_MARK_NOTE] = N_("_Note"),
		/* TRANSLATORS: kind of mark in the dialog that adds one */
		[TREND_MARK_ADJUST] = N_("_Adjustment (regulator, stud)"),
		/* TRANSLATORS: kind of mark in the dialog that adds one */
		[TREND_MARK_WIND] = N_("_Winding"),
	};
	static const int order[TREND_MARK_KINDS] = {
		TREND_MARK_ADJUST, TREND_MARK_WIND, TREND_MARK_NOTE};
	GtkWidget *first = NULL;
	for(int i = 0; i < TREND_MARK_KINDS; i++) {
		int k = order[i];
		GtkWidget *radio = gtk_check_button_new_with_mnemonic(_(kinds[k]));
		if(first)
			gtk_check_button_set_group(GTK_CHECK_BUTTON(radio), GTK_CHECK_BUTTON(first));
		else
			first = radio;
		md->kinds[k] = radio;
		tg_box_pack(GTK_BOX(content), radio, FALSE, FALSE, 0);
	}
	int kind = w->mark_kind >= 0 && w->mark_kind < TREND_MARK_KINDS ? w->mark_kind
									  : TREND_MARK_ADJUST;
	gtk_check_button_set_active(GTK_CHECK_BUTTON(md->kinds[kind]), TRUE);

	md->entry = gtk_entry_new();
	gtk_entry_set_max_length(GTK_ENTRY(md->entry), TREND_MARK_TEXT_MAX / 2);
	/* TRANSLATORS: placeholder of the optional text of a mark on the Trend */
	gtk_entry_set_placeholder_text(GTK_ENTRY(md->entry), _("Text (optional), as \"regulator +2\""));
	gtk_entry_set_activates_default(GTK_ENTRY(md->entry), TRUE);
	gtk_widget_set_margin_top(md->entry, TG_SPACE_SM);
	tg_box_pack(GTK_BOX(content), md->entry, FALSE, FALSE, 0);
	tg_box_pack(GTK_BOX(content),
		tg_help_label_new(_("The run is paused until this closes. After an adjustment or "
				    "winding the readings settle again, and the Trend page shows "
				    "the averages since the last mark.")),
		FALSE, FALSE, 0);
	gtk_widget_grab_focus(md->entry);
	tg_dialog_open(dialog, mark_answered, md, g_free);
}
