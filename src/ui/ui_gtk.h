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

/* What GTK 3 and GTK 4 do differently, in one place (docs/DESIGN-GUIDE.md,
 * phases 2 and 3): the window calls these instead, and the port to GTK 4
 * changes them here. Only inline functions, so that any file of the window,
 * and the tests that include one, can use them without linking anything. */

#ifndef UI_GTK_H
#define UI_GTK_H

#include <gtk/gtk.h>

/**
 * @brief Draws a drawing area: the signature of GTK 4's draw functions
 * (GtkDrawingAreaDrawFunc), so that the port only changes tg_set_draw_func().
 * @param area The drawing area.
 * @param cr Cairo context.
 * @param width Width of the area, in pixels.
 * @param height Height of the area, in pixels.
 * @param data The data given to tg_set_draw_func().
 */
typedef void (*tg_draw_func)(GtkDrawingArea *area, cairo_t *cr, int width, int height, void *data);

/* GTK 3: the "draw" signal, with the size taken from the allocation */
static inline gboolean tg_draw_trampoline(GtkWidget *widget, cairo_t *cr, void *data)
{
	tg_draw_func draw = (tg_draw_func)g_object_get_data(G_OBJECT(widget), "tg-draw-func");
	draw(GTK_DRAWING_AREA(widget), cr, gtk_widget_get_allocated_width(widget),
		gtk_widget_get_allocated_height(widget), data);
	return FALSE;
}

/**
 * @brief Set the function that draws a drawing area (GTK 4:
 * gtk_drawing_area_set_draw_func()).
 * @param area A GtkDrawingArea.
 * @param draw The function.
 * @param data Passed to it.
 */
static inline void tg_set_draw_func(GtkWidget *area, tg_draw_func draw, void *data)
{
	g_object_set_data(G_OBJECT(area), "tg-draw-func", (gpointer)draw);
	g_signal_connect(area, "draw", G_CALLBACK(tg_draw_trampoline), data);
}

/**
 * @brief Show a widget and its children (GTK 4: children are visible from
 * the start, so only the widget is shown). Children made with
 * tg_keep_hidden() stay hidden.
 * @param widget The widget.
 */
static inline void tg_show_all(GtkWidget *widget)
{
	gtk_widget_show_all(widget);
}

/**
 * @brief A widget that stays hidden until it is shown by itself, even when
 * its parent is shown with tg_show_all() (GTK 4: hidden at once).
 * @param widget The widget.
 */
static inline void tg_keep_hidden(GtkWidget *widget)
{
	gtk_widget_set_no_show_all(widget, TRUE);
	gtk_widget_hide(widget);
}

/**
 * @brief Remove a child from its container; it is destroyed when nothing
 * else holds it (GTK 4: removed from its parent by the parent's own call).
 * @param child The child.
 */
static inline void tg_remove(GtkWidget *child)
{
	GtkWidget *parent = gtk_widget_get_parent(child);
	if(parent) gtk_container_remove(GTK_CONTAINER(parent), child);
}

#endif
