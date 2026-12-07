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

/* Loads the stylesheet of the window. style.css is compiled into the
 * program as a GResource (tg-expert.gresource.xml, built by make). */

#include "tg.h"
#include "ui_style.h"

#define STYLE_RESOURCE "/io/github/jefebus/tg-expert/style.css"

void ui_style_init(void)
{
	static int done = 0;
	if(done) return;
	done = 1;
	GdkScreen *screen = gdk_screen_get_default();
	if(!screen) return;
	GtkCssProvider *provider = gtk_css_provider_new();
	gtk_css_provider_load_from_resource(provider, STYLE_RESOURCE);
	gtk_style_context_add_provider_for_screen(
		screen, GTK_STYLE_PROVIDER(provider), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	g_object_unref(provider);
}

GtkWidget *tg_boxed_list_new(void)
{
	GtkWidget *list = gtk_list_box_new();
	gtk_list_box_set_selection_mode(GTK_LIST_BOX(list), GTK_SELECTION_NONE);
	return tg_add_class(list, TG_CLASS_BOXED_LIST);
}

GtkWidget *tg_list_row(GtkWidget *list, const char *title, GtkWidget *control)
{
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, TG_SPACE_MD);
	GtkWidget *label = NULL;
	if(title) {
		label = gtk_label_new(title);
		gtk_label_set_xalign(GTK_LABEL(label), 0);
		gtk_widget_set_hexpand(label, TRUE);
		gtk_box_pack_start(GTK_BOX(box), label, TRUE, TRUE, 0);
	}
	if(control) {
		gtk_widget_set_valign(control, GTK_ALIGN_CENTER);
		gtk_box_pack_end(GTK_BOX(box), control, !title, !title, 0);
	}
	GtkWidget *row = gtk_list_box_row_new();
	gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(row), FALSE);
	gtk_container_add(GTK_CONTAINER(row), box);
	gtk_container_add(GTK_CONTAINER(list), row);
	return label;
}

GtkWidget *tg_heading_new(const char *text)
{
	GtkWidget *label = tg_add_class(gtk_label_new(text), TG_CLASS_HEADING);
	gtk_label_set_xalign(GTK_LABEL(label), 0);
	return label;
}

GtkWidget *tg_help_label_new(const char *text)
{
	GtkWidget *label = tg_add_class(gtk_label_new(text), TG_CLASS_DIM);
	gtk_label_set_xalign(GTK_LABEL(label), 0);
	gtk_label_set_line_wrap(GTK_LABEL(label), TRUE);
	gtk_label_set_max_width_chars(GTK_LABEL(label), 70);
	return label;
}
