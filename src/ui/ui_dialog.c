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

struct pending_dialog {
	tg_dialog_done done;
	void *data;
	GDestroyNotify free_data;
	int answered;
	GApplication *app; // held while the dialog is open, or NULL
};

static void pending_finish(GtkWidget *dialog, struct pending_dialog *p, int response)
{
	if(p->answered) return;
	p->answered = 1;
	if(p->done) p->done(dialog, response, p->data);
	if(p->free_data) p->free_data(p->data);
	p->data = NULL;
	if(dialog) gtk_widget_destroy(dialog);
}

static void handle_response(GtkDialog *dialog, gint response, struct pending_dialog *p)
{
	pending_finish(GTK_WIDGET(dialog), p, response);
}

/* Destroyed without an answer (its parent closed): the answer is "none" */
static void handle_destroy(GtkWidget *dialog, struct pending_dialog *p)
{
	(void)dialog;
	pending_finish(NULL, p, GTK_RESPONSE_NONE);
	if(p->app) {
		g_application_release(p->app);
		g_object_unref(p->app);
	}
	g_free(p);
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
	gtk_widget_show_all(dialog);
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
