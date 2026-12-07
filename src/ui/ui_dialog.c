/*
    tg-expert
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

/* Dialogs that do not block: see ui_dialog.h */

#include "ui_dialog.h"
#include "ui_gtk.h"

struct pending_dialog {
	tg_dialog_done done;
	void *data;
	GDestroyNotify free_data;
	int answered;	   // done was called (or is being called)
	int busy;	   // inside handle_response
	int destroyed;	   // the dialog was destroyed while busy
	GApplication *app; // held while the dialog is open, or NULL
};

#define KEEP_OPEN "tg-dialog-keep-open"

void tg_dialog_keep_open(GtkWidget *dialog)
{
	g_object_set_data(G_OBJECT(dialog), KEEP_OPEN, GINT_TO_POINTER(1));
}

static void pending_free(struct pending_dialog *p)
{
	if(p->free_data) p->free_data(p->data);
	if(p->app) {
		g_application_release(p->app);
		g_object_unref(p->app);
	}
	g_free(p);
}

/* The answer. The callback may destroy the dialog itself, or its parent
 * (and with it the dialog): it is kept alive, and p freed once, either here
 * or by handle_destroy. */
static void handle_response(GtkDialog *dialog, gint response, struct pending_dialog *p)
{
	if(p->answered) return;
	GtkWidget *d = GTK_WIDGET(dialog);
	g_object_ref(d);
	p->answered = 1;
	p->busy = 1;
	if(p->done) p->done(d, response, p->data);
	p->busy = 0;
	if(!p->destroyed && g_object_get_data(G_OBJECT(d), KEEP_OPEN)) {
		// Asked to stay open: wait for the next answer
		g_object_set_data(G_OBJECT(d), KEEP_OPEN, NULL);
		p->answered = 0;
	} else if(p->destroyed) {
		pending_free(p);
	} else {
		gtk_widget_destroy(d); // handle_destroy frees p
	}
	g_object_unref(d);
}

/* Destroyed: after an answer, or without one (its parent closed), which is
 * then the answer "none" */
static void handle_destroy(GtkWidget *dialog, struct pending_dialog *p)
{
	(void)dialog;
	if(p->busy) {
		p->destroyed = 1; // handle_response finishes
		return;
	}
	if(!p->answered) {
		p->answered = 1;
		if(p->done) p->done(NULL, GTK_RESPONSE_NONE, p->data);
	}
	pending_free(p);
}

void tg_dialog_open(GtkWidget *dialog, tg_dialog_done done, void *data, GDestroyNotify free_data)
{
	struct pending_dialog *p = g_new0(struct pending_dialog, 1);
	p->done = done;
	p->data = data;
	p->free_data = free_data;
	p->app = g_application_get_default();
	if(p->app) {
		g_object_ref(p->app);
		g_application_hold(p->app);
	}
	if(gtk_window_get_transient_for(GTK_WINDOW(dialog)))
		gtk_window_set_modal(GTK_WINDOW(dialog), TRUE);
	g_signal_connect(dialog, "response", G_CALLBACK(handle_response), p);
	g_signal_connect(dialog, "destroy", G_CALLBACK(handle_destroy), p);
	tg_show_all(dialog);
	gtk_window_present(GTK_WINDOW(dialog));
}

void tg_message_then(GtkWindow *parent, GtkMessageType type, const char *text,
	const char *detail, tg_dialog_done done, void *data)
{
	GtkWidget *d = gtk_message_dialog_new(parent,
		parent ? GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT : 0, type,
		GTK_BUTTONS_CLOSE, "%s", text);
	if(detail) gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d), "%s", detail);
	tg_dialog_open(d, done, data, NULL);
}

void tg_message(GtkWindow *parent, GtkMessageType type, const char *text, const char *detail)
{
	tg_message_then(parent, type, text, detail, NULL, NULL);
}
