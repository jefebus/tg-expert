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

/* The look of the window (docs/DESIGN-GUIDE.md): the spacing scale and the
 * names of the style classes of src/ui/style.css. Only macros, so that any
 * file of the window can use them without linking ui_style.c. */

#ifndef UI_STYLE_H
#define UI_STYLE_H

#include <gtk/gtk.h>

/* Spacing scale, in pixels (DESIGN-GUIDE.md, section 3) */
#define TG_SPACE_XS 3  /**< Between linked controls (spin and its unit) */
#define TG_SPACE_SM 6  /**< Inside a group, between rows of a list */
#define TG_SPACE_MD 12 /**< Between groups; window and panel margins */
#define TG_SPACE_LG 18 /**< Dialog content margins */
#define TG_SPACE_XL 24 /**< Empty states, around large headings */

/* Style classes of style.css */
#define TG_CLASS_CARD "tg-card"		       /**< Panel of controls on a base background */
#define TG_CLASS_INSTRUMENT "tg-instrument"    /**< Black rounded frame around a drawing */
#define TG_CLASS_PANEL "tg-panel"	       /**< GtkFrame whose label is the caption */
#define TG_CLASS_CAPTION "tg-caption"	       /**< Title above a panel */
#define TG_CLASS_BOXED_LIST "tg-boxed-list"    /**< GtkListBox shown as a card of rows */
#define TG_CLASS_HEADING "tg-heading"	       /**< Section heading in a dialog */
#define TG_CLASS_MEASURE_BAR "tg-measure-bar"  /**< The bar under the header bar */
#define TG_CLASS_COMPACT "compact"	       /**< Spin button with small +/- buttons */
#define TG_CLASS_MODIFIED "algorithm-modified" /**< Parameter changed from its default */

/* GTK's own classes used by the design */
#define TG_CLASS_DIM "dim-label"
#define TG_CLASS_LINKED "linked"
#define TG_CLASS_FLAT "flat"
#define TG_CLASS_SUGGESTED "suggested-action"
#define TG_CLASS_DESTRUCTIVE "destructive-action"

/**
 * @brief Load the stylesheet of the window (src/ui/style.css) for the
 * default screen. Called once, before the main window is built; later calls
 * do nothing.
 */
void ui_style_init(void);

/**
 * @brief A list of settings shown as a card of rows (DESIGN-GUIDE.md, 4.2).
 * @return A GtkListBox without selection, class TG_CLASS_BOXED_LIST.
 */
GtkWidget *tg_boxed_list_new(void);

/**
 * @brief Add a row to a list made by tg_boxed_list_new(): the title on the
 * left, the control on the right.
 * @param list The list.
 * @param title Text of the row, or NULL for a row with the control alone.
 * @param control Widget at the right end of the row, or NULL.
 * @return The label of the title, or NULL.
 */
GtkWidget *tg_list_row(GtkWidget *list, const char *title, GtkWidget *control);

/**
 * @brief A bold heading above a group of settings.
 * @param text Heading.
 * @return The label.
 */
GtkWidget *tg_heading_new(const char *text);

/**
 * @brief Dimmed, wrapped explanatory text below a group of settings.
 * @param text Text.
 * @return The label.
 */
GtkWidget *tg_help_label_new(const char *text);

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
 * @brief Add a style class to a widget.
 * @param widget Widget.
 * @param name Class name, one of the TG_CLASS_ names.
 * @return The widget, so that calls can be nested.
 */
static inline GtkWidget *tg_add_class(GtkWidget *widget, const char *name)
{
	gtk_style_context_add_class(gtk_widget_get_style_context(widget), name);
	return widget;
}

/**
 * @brief Style the button of a dialog response, e.g. the main action as
 * TG_CLASS_SUGGESTED (DESIGN-GUIDE.md, 4.2).
 * @param dialog A GtkDialog.
 * @param response Response of the button.
 * @param name Class name.
 */
static inline void tg_mark_response(GtkWidget *dialog, int response, const char *name)
{
	GtkWidget *button = gtk_dialog_get_widget_for_response(GTK_DIALOG(dialog), response);
	if(button) tg_add_class(button, name);
}

#endif
