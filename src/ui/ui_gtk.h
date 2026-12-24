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

/* Small helpers for what GTK 4 does differently from GTK 3, which the window
 * was written for (docs/DESIGN-GUIDE.md, phases 2 and 3): packing children
 * into boxes, containers, margins, buttons with an icon and a label, and
 * drawing areas. Only inline functions, so that any file of the window, and
 * the tests that include one, can use them without linking anything. */

#ifndef UI_GTK_H
#define UI_GTK_H

#include <gtk/gtk.h>

/**
 * @brief Draws a drawing area: GtkDrawingAreaDrawFunc.
 * @param area The drawing area.
 * @param cr Cairo context.
 * @param width Width of the area, in pixels.
 * @param height Height of the area, in pixels.
 * @param data The data given to tg_set_draw_func().
 */
typedef void (*tg_draw_func)(GtkDrawingArea *area, cairo_t *cr, int width, int height, void *data);

/**
 * @brief Set the function that draws a drawing area.
 * @param area A GtkDrawingArea.
 * @param draw The function.
 * @param data Passed to it.
 */
static inline void tg_set_draw_func(GtkWidget *area, tg_draw_func draw, void *data)
{
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(area), draw, data, NULL);
}

/**
 * @brief Redraw a widget and the drawings in it. GTK 4 keeps what a drawing
 * area drew until the area itself asks again: redrawing a container no
 * longer redraws its drawing areas, as it did in GTK 3. Only the drawings on
 * the screen (mapped) are redrawn; the others are when they are shown.
 * @param widget The widget.
 */
static inline void tg_queue_draw_tree(GtkWidget *widget)
{
	if(!gtk_widget_get_mapped(widget)) return;
	gtk_widget_queue_draw(widget);
	for(GtkWidget *c = gtk_widget_get_first_child(widget); c; c = gtk_widget_get_next_sibling(c))
		tg_queue_draw_tree(c);
}

/**
 * @brief Leave a widget out of tg_queue_draw_live(): who draws it queues it
 * itself, when what it shows changes.
 * @param widget The widget.
 */
static inline void tg_draw_on_change(GtkWidget *widget)
{
	g_object_set_data(G_OBJECT(widget), "tg-draw-on-change", GINT_TO_POINTER(1));
}

/**
 * @brief Draw the visible widgets again after an analysis cycle, but not those
 * of tg_draw_on_change(): GTK shows these as they were drawn last.
 * @param widget The top of the tree of widgets.
 */
static inline void tg_queue_draw_live(GtkWidget *widget)
{
	if(!gtk_widget_get_mapped(widget)) return;
	if(g_object_get_data(G_OBJECT(widget), "tg-draw-on-change")) return;
	gtk_widget_queue_draw(widget);
	for(GtkWidget *c = gtk_widget_get_first_child(widget); c; c = gtk_widget_get_next_sibling(c))
		tg_queue_draw_live(c);
}

/**
 * @brief Show a widget. Its children are visible from the start, except
 * those made with tg_keep_hidden().
 * @param widget The widget.
 */
static inline void tg_show_all(GtkWidget *widget)
{
	gtk_widget_set_visible(widget, TRUE);
}

/**
 * @brief A widget that stays hidden until it is shown by itself.
 * @param widget The widget.
 */
static inline void tg_keep_hidden(GtkWidget *widget)
{
	gtk_widget_set_visible(widget, FALSE);
}

/**
 * @brief Remove a child from its parent; it is destroyed when nothing else
 * holds it.
 * @param child The child.
 */
static inline void tg_remove(GtkWidget *child)
{
	GtkWidget *parent = gtk_widget_get_parent(child);
	if(!parent) return;
	// A page of a notebook has the notebook's internal stack as its parent
	GtkWidget *notebook = gtk_widget_get_ancestor(parent, GTK_TYPE_NOTEBOOK);
	int page = notebook ? gtk_notebook_page_num(GTK_NOTEBOOK(notebook), child) : -1;
	if(page >= 0)
		gtk_notebook_remove_page(GTK_NOTEBOOK(notebook), page);
	else if(GTK_IS_BOX(parent))
		gtk_box_remove(GTK_BOX(parent), child);
	else if(GTK_IS_FLOW_BOX(parent))
		gtk_flow_box_remove(GTK_FLOW_BOX(parent), child);
	else if(GTK_IS_LIST_BOX(parent))
		gtk_list_box_remove(GTK_LIST_BOX(parent), child);
	else if(GTK_IS_GRID(parent))
		gtk_grid_remove(GTK_GRID(parent), child);
	else
		gtk_widget_unparent(child);
}

/**
 * @brief Remove every child of a widget (to rebuild its contents).
 * @param parent The widget.
 */
static inline void tg_remove_children(GtkWidget *parent)
{
	GtkWidget *child;
	while((child = gtk_widget_get_first_child(parent)))
		tg_remove(child);
}

/**
 * @brief Put a child in a container, whatever its kind: appended to a box,
 * a list or a flow box, the child of a window, frame, button...
 * @param parent The container.
 * @param child The child.
 */
static inline void tg_container_add(GtkWidget *parent, GtkWidget *child)
{
	if(GTK_IS_BOX(parent))
		gtk_box_append(GTK_BOX(parent), child);
	else if(GTK_IS_WINDOW(parent))
		gtk_window_set_child(GTK_WINDOW(parent), child);
	else if(GTK_IS_FRAME(parent))
		gtk_frame_set_child(GTK_FRAME(parent), child);
	else if(GTK_IS_SCROLLED_WINDOW(parent))
		gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(parent), child);
	else if(GTK_IS_CHECK_BUTTON(parent))
		gtk_check_button_set_child(GTK_CHECK_BUTTON(parent), child);
	else if(GTK_IS_BUTTON(parent))
		gtk_button_set_child(GTK_BUTTON(parent), child);
	else if(GTK_IS_POPOVER(parent))
		gtk_popover_set_child(GTK_POPOVER(parent), child);
	else if(GTK_IS_OVERLAY(parent))
		gtk_overlay_set_child(GTK_OVERLAY(parent), child);
	else if(GTK_IS_FLOW_BOX(parent))
		gtk_flow_box_insert(GTK_FLOW_BOX(parent), child, -1);
	else if(GTK_IS_LIST_BOX(parent))
		gtk_list_box_append(GTK_LIST_BOX(parent), child);
	else if(GTK_IS_LIST_BOX_ROW(parent))
		gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(parent), child);
	else if(GTK_IS_EXPANDER(parent))
		gtk_expander_set_child(GTK_EXPANDER(parent), child);
	else if(GTK_IS_INFO_BAR(parent))
		gtk_info_bar_add_child(GTK_INFO_BAR(parent), child);
	else
		g_warning("tg_container_add: %s takes no child", G_OBJECT_TYPE_NAME(parent));
}

/* GTK 3's gtk_box_pack_start(): expand gives the child the extra space of
 * the box along its orientation, fill makes it use that space (otherwise it
 * is centred in it), padding is a margin on both sides */
static inline void tg_box_pack_options(
	GtkBox *box, GtkWidget *child, gboolean expand, gboolean fill, guint padding)
{
	int horizontal =
		gtk_orientable_get_orientation(GTK_ORIENTABLE(box)) == GTK_ORIENTATION_HORIZONTAL;
	// Not expanding is said explicitly: GTK 4 would otherwise let the child
	// expand when one of its own children does
	if(horizontal) {
		gtk_widget_set_hexpand(child, expand);
		if(expand && !fill) gtk_widget_set_halign(child, GTK_ALIGN_CENTER);
		if(padding) {
			gtk_widget_set_margin_start(child, padding);
			gtk_widget_set_margin_end(child, padding);
		}
	} else {
		gtk_widget_set_vexpand(child, expand);
		if(expand && !fill) gtk_widget_set_valign(child, GTK_ALIGN_CENTER);
		if(padding) {
			gtk_widget_set_margin_top(child, padding);
			gtk_widget_set_margin_bottom(child, padding);
		}
	}
}

/**
 * @brief Append a child to a box, as gtk_box_pack_start() did in GTK 3.
 * @param box A GtkBox.
 * @param child The child.
 * @param expand Give it the extra space along the box.
 * @param fill Fill that space (otherwise centred in it).
 * @param padding Margin on both sides along the box.
 */
static inline void tg_box_pack(
	GtkBox *box, GtkWidget *child, gboolean expand, gboolean fill, guint padding)
{
	tg_box_pack_options(box, child, expand, fill, padding);
	gtk_box_append(box, child);
}

/**
 * @brief Add a child at the end of a box, as gtk_box_pack_end() did: it
 * goes to the far end, after a gap that takes the extra space. Children
 * added with it come in the order given, the last one at the end.
 * @param box A GtkBox.
 * @param child The child.
 * @param expand Give it the extra space along the box.
 * @param fill Fill that space.
 * @param padding Margin on both sides along the box.
 */
static inline void tg_box_pack_end(
	GtkBox *box, GtkWidget *child, gboolean expand, gboolean fill, guint padding)
{
	tg_box_pack_options(box, child, expand, fill, padding);
	int horizontal =
		gtk_orientable_get_orientation(GTK_ORIENTABLE(box)) == GTK_ORIENTATION_HORIZONTAL;
	// A gap before the first child packed at the end
	if(!g_object_get_data(G_OBJECT(box), "tg-end-gap")) {
		GtkWidget *gap = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
		if(horizontal)
			gtk_widget_set_hexpand(gap, TRUE);
		else
			gtk_widget_set_vexpand(gap, TRUE);
		gtk_box_append(box, gap);
		g_object_set_data(G_OBJECT(box), "tg-end-gap", gap);
	}
	gtk_box_append(box, child);
}

/**
 * @brief The four margins of a widget (GTK 3: gtk_container_set_border_width).
 * @param widget The widget.
 * @param margin Pixels.
 */
static inline void tg_set_margin(GtkWidget *widget, int margin)
{
	gtk_widget_set_margin_start(widget, margin);
	gtk_widget_set_margin_end(widget, margin);
	gtk_widget_set_margin_top(widget, margin);
	gtk_widget_set_margin_bottom(widget, margin);
}

/**
 * @brief A button shows an icon and a label (or only the icon with label
 * NULL). Can be called again to change them.
 * @param button A GtkButton or GtkToggleButton.
 * @param icon Symbolic icon name.
 * @param label Text, or NULL.
 */
static inline void tg_button_set_icon_label(GtkWidget *button, const char *icon, const char *label)
{
	gchar *key = g_strconcat(icon, "|", label ? label : "", NULL);
	if(!g_strcmp0(g_object_get_data(G_OBJECT(button), "tg-icon-label"), key)) {
		g_free(key);
		return; // already so
	}
	g_object_set_data_full(G_OBJECT(button), "tg-icon-label", key, g_free);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_box_append(GTK_BOX(box), gtk_image_new_from_icon_name(icon));
	if(label) gtk_box_append(GTK_BOX(box), gtk_label_new_with_mnemonic(label));
	gtk_button_set_child(GTK_BUTTON(button), box);
}

/**
 * @brief Press a button, as the user would.
 * @param button A GtkButton.
 */
static inline void tg_button_click(GtkWidget *button)
{
	g_signal_emit_by_name(button, "clicked");
}

/**
 * @brief Destroy a window (GTK 3: gtk_widget_destroy on a toplevel).
 * @param window A GtkWindow.
 */
static inline void tg_window_destroy(GtkWidget *window)
{
	gtk_window_destroy(GTK_WINDOW(window));
}

/**
 * @brief The window a widget is in, or NULL.
 * @param widget The widget.
 * @return The GtkWindow.
 */
static inline GtkWindow *tg_widget_window(GtkWidget *widget)
{
	GtkRoot *root = gtk_widget_get_root(widget);
	return root && GTK_IS_WINDOW(root) ? GTK_WINDOW(root) : NULL;
}

/**
 * @brief Whether a check button or a toggle button is active (in GTK 4 a
 * check button is no longer a toggle button).
 * @param button A GtkCheckButton or GtkToggleButton.
 * @return TRUE if active.
 */
static inline gboolean tg_toggle_get(GtkWidget *button)
{
	return GTK_IS_CHECK_BUTTON(button) ? gtk_check_button_get_active(GTK_CHECK_BUTTON(button))
					   : gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(button));
}

/**
 * @brief Make a check button or a toggle button active or not.
 * @param button A GtkCheckButton or GtkToggleButton.
 * @param active TRUE to make it active.
 */
static inline void tg_toggle_set(GtkWidget *button, gboolean active)
{
	if(GTK_IS_CHECK_BUTTON(button))
		gtk_check_button_set_active(GTK_CHECK_BUTTON(button), active);
	else
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(button), active);
}

/**
 * @brief The folder a file chooser opens in.
 * @param chooser A GtkFileChooser.
 * @param folder Its path (in the encoding of file names).
 */
static inline void tg_chooser_set_folder(GtkFileChooser *chooser, const char *folder)
{
	GFile *f = g_file_new_for_path(folder);
	gtk_file_chooser_set_current_folder(chooser, f, NULL);
	g_object_unref(f);
}

/**
 * @brief The width of the window a widget is in (text sizes follow it).
 * @param widget The widget.
 * @return Pixels, 0 if it is in no window yet.
 */
static inline int tg_window_width(GtkWidget *widget)
{
	GtkRoot *root = gtk_widget_get_root(widget);
	return root ? gtk_widget_get_width(GTK_WIDGET(root)) : 0;
}

#endif
