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

/* TG-29: the project and notes panel, floating over the right part of the
 * tabs (hidden by default, shown from Tools, resizable), so that the graphs
 * stay visible while writing. Two pages:
 *  - Project: name, job reference, owner, last-service date (foldable), the
 *    watch of the session (shown, not edited: it is the one chosen in the
 *    saved watches list) and the general notes;
 *  - Measurement: the notes of the run or snapshot shown in the selected
 *    tab; on the real-time tab, those of the run being recorded.
 * Editing changes the session at once (no Apply). Programmatic updates of
 * the widgets never change the session. */

#include "tg.h"

#define CONFIG_KEY_VISIBLE "notes_panel"
#define CONFIG_KEY_WIDTH "notes_panel_width"
#define PANEL_MIN_WIDTH 240	// px: below this the fields are not usable
#define PANEL_DEFAULT_WIDTH 340 // px: until the user resizes it
#define PANEL_UNCOVERED 120	// px of the tabs always left uncovered at the left

enum project_entry {
	ENTRY_TITLE,
	ENTRY_REFERENCE,
	ENTRY_OWNER,
	ENTRY_DATE,
	ENTRY_COUNT
};

struct notes_panel {
	struct main_window *w;
	GtkWidget *box;
	GtkWidget *stack;
	GtkWidget *entries[ENTRY_COUNT];
	GtkWidget *watch_label;
	GtkWidget *project_view;
	GtkTextBuffer *project_buffer;
	GtkWidget *measurement_stack; // "none" or "notes"
	GtkWidget *none_label;	      // why there are no notes to write
	GtkWidget *measurement_title;
	GtkWidget *measurement_view;
	GtkTextBuffer *measurement_buffer;
	GSimpleAction *toggle; // View > Project and notes panel (boolean state), or NULL
	char **target;	       // the notes shown (of a run or snapshot), NULL if none
	int updating;	       // the widgets are being filled from the session
	int width;	       // px, chosen by dragging the grip at the left edge
	int dragging;
	double drag_x; // pointer x (window) and width when the drag started
	int drag_width;
	double drag_origin; // x of the grip in the window then
};

static char **entry_field(struct notes_panel *np, int i)
{
	struct project_metadata *m = &np->w->project;
	switch(i) {
	case ENTRY_TITLE: return &m->title;
	case ENTRY_REFERENCE: return &m->project_reference;
	case ENTRY_OWNER: return &m->owner;
	default: return &m->last_service_date;
	}
}

/* Replace *field with text (NULL or "" = not set). 1 if it changed. */
static int set_text_field(char **field, const char *text)
{
	if(!text || !*text) text = NULL;
	if(!g_strcmp0(*field, text)) return 0;
	char *copy = text ? strdup(text) : NULL;
	if(text && !copy) return 0;
	free(*field);
	*field = copy;
	return 1;
}

static void show_date_validity(GtkWidget *entry, int valid)
{
	GtkStyleContext *style = gtk_widget_get_style_context(entry);
	if(valid) {
		gtk_style_context_remove_class(style, "error");
		gtk_widget_set_tooltip_text(entry,
			_("Date of the last service: a year, a month or a day (YYYY, YYYY-MM or YYYY-MM-DD). It is kept as typed."));
	} else {
		gtk_style_context_add_class(style, "error");
		gtk_widget_set_tooltip_text(entry,
			_("Not a valid date. Use YYYY, YYYY-MM or YYYY-MM-DD; it is not saved until it is valid."));
	}
}

static void handle_entry_changed(GtkEntry *e, struct notes_panel *np)
{
	if(np->updating) return;
	int i = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(e), "project-entry"));
	const char *text = gtk_editable_get_text(GTK_EDITABLE(e));
	if(i == ENTRY_DATE) {
		int valid = project_date_valid(text);
		show_date_validity(GTK_WIDGET(e), valid);
		if(!valid) return; // the session keeps the last valid date
	}
	// Too long in bytes (possible with many non-ASCII characters): shown in red
	// and not stored, the session keeps the last text that fits
	GtkStyleContext *style = gtk_widget_get_style_context(GTK_WIDGET(e));
	if(!project_text_valid(text, PROJECT_FIELD_MAX)) {
		gtk_style_context_add_class(style, "error");
		return;
	}
	if(i != ENTRY_DATE) gtk_style_context_remove_class(style, "error");
	if(set_text_field(entry_field(np, i), text)) session_mark_changed(np->w);
}

static char *buffer_text(GtkTextBuffer *b)
{
	GtkTextIter start, end;
	gtk_text_buffer_get_bounds(b, &start, &end);
	return gtk_text_buffer_get_text(b, &start, &end, FALSE);
}

/* Notes are limited to PROJECT_NOTES_MAX bytes: refuse what would not fit */
static void handle_insert_text(
	GtkTextBuffer *b, GtkTextIter *at, gchar *text, gint len, GtkWidget *view)
{
	UNUSED(at);
	char *now = buffer_text(b);
	size_t size = strlen(now);
	g_free(now);
	if(size + (size_t)(len < 0 ? strlen(text) : (size_t)len) > PROJECT_NOTES_MAX) {
		g_signal_stop_emission_by_name(b, "insert-text");
		gtk_widget_error_bell(view);
	}
}

static void handle_project_notes_changed(GtkTextBuffer *b, struct notes_panel *np)
{
	if(np->updating) return;
	char *text = buffer_text(b);
	if(set_text_field(&np->w->project.notes, text)) session_mark_changed(np->w);
	g_free(text);
}

static void handle_measurement_notes_changed(GtkTextBuffer *b, struct notes_panel *np)
{
	if(np->updating || !np->target) return;
	char *text = buffer_text(b);
	if(set_text_field(np->target, text)) session_mark_changed(np->w);
	g_free(text);
}

static void set_buffer(struct notes_panel *np, GtkTextBuffer *b, const char *text)
{
	np->updating++;
	gtk_text_buffer_set_text(b, text ? text : "", -1);
	np->updating--;
}

static GtkWidget *notes_view(GtkTextBuffer **buffer, GCallback changed, struct notes_panel *np)
{
	GtkWidget *view = gtk_text_view_new();
	gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(view), GTK_WRAP_WORD_CHAR);
	gtk_text_view_set_left_margin(GTK_TEXT_VIEW(view), 4);
	gtk_text_view_set_right_margin(GTK_TEXT_VIEW(view), 4);
	*buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(view));
	g_signal_connect(*buffer, "insert-text", G_CALLBACK(handle_insert_text), view);
	g_signal_connect(*buffer, "changed", changed, np);
	return view;
}

static GtkWidget *scrolled(GtkWidget *child)
{
	GtkWidget *s = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(
		GTK_SCROLLED_WINDOW(s), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_has_frame(GTK_SCROLLED_WINDOW(s), TRUE);
	gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(s), 90);
	tg_container_add(s, child);
	return s;
}

static GtkWidget *left_label(const char *text)
{
	GtkWidget *l = gtk_label_new(text);
	gtk_label_set_xalign(GTK_LABEL(l), 0);
	return l;
}

static void handle_hide(GtkButton *b, struct notes_panel *np)
{
	UNUSED(b);
	notes_panel_set_visible(np, 0);
}

/* The check entry of the menu, chosen: its state is what is asked */
static void handle_toggle(GSimpleAction *action, GVariant *state, struct notes_panel *np)
{
	g_simple_action_set_state(action, state);
	if(np->updating) return;
	notes_panel_set_visible(np, g_variant_get_boolean(state));
}

static int remembered_width(struct main_window *w)
{
	GError *err = NULL;
	int width = g_key_file_get_integer(w->config_file, "tg", CONFIG_KEY_WIDTH, &err);
	if(err) {
		g_error_free(err);
		return PANEL_DEFAULT_WIDTH;
	}
	return width < PANEL_MIN_WIDTH ? PANEL_MIN_WIDTH : width;
}

/* Keep the width usable, and leave part of the tabs uncovered */
static int clamp_width(struct notes_panel *np, int width)
{
	GtkWidget *parent = gtk_widget_get_parent(np->box);
	int room = parent ? gtk_widget_get_allocated_width(parent) - PANEL_UNCOVERED : 0;
	if(room > PANEL_MIN_WIDTH && width > room) width = room;
	if(width < PANEL_MIN_WIDTH) width = PANEL_MIN_WIDTH;
	return width;
}

static void set_width(struct notes_panel *np, int width)
{
	np->width = clamp_width(np, width);
	gtk_widget_set_size_request(np->box, np->width, -1);
}

/* Dragging the grip with the first button; x is in the window, since the
 * grip moves with the panel. The panel is at the right: moving the grip left
 * widens it. Shown live; the width is remembered on release. A GtkGestureDrag
 * passes the pointer on (handle_grip_*). */
static void grip_press(struct notes_panel *np, double x)
{
	np->dragging = 1;
	np->drag_x = x;
	np->drag_width = np->width;
}

static int grip_drag(struct notes_panel *np, double x)
{
	if(!np->dragging) return 0;
	set_width(np, np->drag_width + (int)(np->drag_x - x));
	return 1;
}

static int grip_release(struct notes_panel *np)
{
	if(!np->dragging) return 0;
	np->dragging = 0;
	g_key_file_set_integer(np->w->config_file, "tg", CONFIG_KEY_WIDTH, np->width);
	return 1;
}

/* Where the grip is in the window: it moves as the panel gets wider */
static double grip_origin(GtkGesture *gesture)
{
	GtkWidget *widget = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(gesture));
	double wx = 0, wy = 0;
	gtk_widget_translate_coordinates(
		widget, GTK_WIDGET(gtk_widget_get_root(widget)), 0, 0, &wx, &wy);
	return wx;
}

static void handle_grip_press(GtkGestureDrag *g, double x, double y, struct notes_panel *np)
{
	UNUSED(y);
	np->drag_origin = grip_origin(GTK_GESTURE(g));
	grip_press(np, np->drag_origin + x);
}

/* The gesture's offset is between points in the coordinates of the grip, which has moved
 * since: in the window, the pointer is at the start + the offset + what the grip moved */
static void handle_grip_motion(GtkGestureDrag *g, double dx, double dy, struct notes_panel *np)
{
	UNUSED(dy);
	grip_drag(np, np->drag_x + dx + grip_origin(GTK_GESTURE(g)) - np->drag_origin);
}

static void handle_grip_release(GtkGestureDrag *g, double dx, double dy, struct notes_panel *np)
{
	UNUSED(g);
	UNUSED(dx);
	UNUSED(dy);
	grip_release(np);
}

/* The left edge of the panel, dragged to change its width */
static GtkWidget *create_grip(struct notes_panel *np)
{
	GtkWidget *grip = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(grip, "notes-grip");
	gtk_widget_set_size_request(grip, 6, -1);
	gtk_widget_set_tooltip_text(grip, _("Drag to change the width of the panel"));
	gtk_widget_set_cursor_from_name(grip, "ew-resize");
	GtkGesture *drag = gtk_gesture_drag_new(); // the first button
	g_signal_connect(drag, "drag-begin", G_CALLBACK(handle_grip_press), np);
	g_signal_connect(drag, "drag-update", G_CALLBACK(handle_grip_motion), np);
	g_signal_connect(drag, "drag-end", G_CALLBACK(handle_grip_release), np);
	gtk_widget_add_controller(grip, GTK_EVENT_CONTROLLER(drag));
	return grip;
}

/* The page selector, a button to hide the panel, and the pages */
static void add_pages(struct notes_panel *np, GtkWidget *content)
{
	GtkWidget *head = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	tg_box_pack(GTK_BOX(content), head, FALSE, FALSE, 0);
	np->stack = gtk_stack_new();
	GtkWidget *switcher = gtk_stack_switcher_new();
	gtk_stack_switcher_set_stack(GTK_STACK_SWITCHER(switcher), GTK_STACK(np->stack));
	tg_box_pack(GTK_BOX(head), switcher, FALSE, FALSE, 0);
	GtkWidget *hide =
		gtk_button_new_from_icon_name("window-close-symbolic");
	gtk_button_set_has_frame(GTK_BUTTON(hide), FALSE);
	gtk_widget_set_tooltip_text(hide, _("Hide the panel"));
	g_signal_connect(hide, "clicked", G_CALLBACK(handle_hide), np);
	tg_box_pack_end(GTK_BOX(head), hide, FALSE, FALSE, 0);
	tg_box_pack(GTK_BOX(content), np->stack, TRUE, TRUE, 0);
}

/* The fields of the project. Each label above its field, so that the panel
 * stays narrow. */
static void add_project_entries(struct notes_panel *np, GtkWidget *grid)
{
	const char *labels[ENTRY_COUNT] = {
		_("Project name"), _("Job reference"), _("Owner"), _("Last service")};
	for(int i = 0; i < ENTRY_COUNT; i++) {
		GtkWidget *e = gtk_entry_new();
		// In characters, so that any stored text (at most PROJECT_FIELD_MAX bytes)
		// fits without being cut; the byte limit is checked on every change
		gtk_entry_set_max_length(GTK_ENTRY(e), i == ENTRY_DATE ? 10 : PROJECT_FIELD_MAX);
		gtk_editable_set_width_chars(GTK_EDITABLE(e), i == ENTRY_DATE ? 12 : 20);
		gtk_widget_set_hexpand(e, i != ENTRY_DATE);
		g_object_set_data(G_OBJECT(e), "project-entry", GINT_TO_POINTER(i));
		g_signal_connect(e, "changed", G_CALLBACK(handle_entry_changed), np);
		GtkWidget *l = left_label(labels[i]);
		if(i) gtk_widget_set_margin_top(l, 4);
		gtk_grid_attach(GTK_GRID(grid), l, 0, 2 * i, 1, 1);
		gtk_grid_attach(GTK_GRID(grid), e, 0, 2 * i + 1, 1, 1);
		np->entries[i] = e;
	}
	gtk_entry_set_placeholder_text(
		GTK_ENTRY(np->entries[ENTRY_DATE]), _("YYYY, YYYY-MM or YYYY-MM-DD"));
	gtk_widget_set_halign(np->entries[ENTRY_DATE], GTK_ALIGN_START);
	show_date_validity(np->entries[ENTRY_DATE], 1);
}

static void add_project_watch(struct notes_panel *np, GtkWidget *grid)
{
	/* TRANSLATORS: label of the watch of the session on the project page */
	GtkWidget *watch = left_label(_("Watch"));
	gtk_widget_set_margin_top(watch, 4);
	gtk_grid_attach(GTK_GRID(grid), watch, 0, 2 * ENTRY_COUNT, 1, 1);
	np->watch_label = left_label("");
	gtk_label_set_ellipsize(GTK_LABEL(np->watch_label), PANGO_ELLIPSIZE_END);
	gtk_widget_set_tooltip_text(np->watch_label,
		_("The watch of the session: the one chosen in the saved watches list."));
	gtk_grid_attach(GTK_GRID(grid), np->watch_label, 0, 2 * ENTRY_COUNT + 1, 1, 1);
}

/* Project page: identification on top (foldable), notes below */
static void add_project_page(struct notes_panel *np)
{
	GtkWidget *project = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	/* TRANSLATORS: page of the notes panel with the project details and notes. Short */
	gtk_stack_add_titled(GTK_STACK(np->stack), project, "project", _("Project"));

	/* TRANSLATORS: foldable group of the project page: name, reference, owner... */
	GtkWidget *expander = gtk_expander_new(_("Identification"));
	gtk_expander_set_expanded(GTK_EXPANDER(expander), TRUE);
	tg_box_pack(GTK_BOX(project), expander, FALSE, FALSE, 0);
	GtkWidget *grid = gtk_grid_new();
	gtk_grid_set_row_spacing(GTK_GRID(grid), 2);
	gtk_widget_set_margin_top(grid, 4);
	tg_container_add(expander, grid);
	add_project_entries(np, grid);
	add_project_watch(np, grid);

	GtkWidget *general = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
	tg_box_pack(GTK_BOX(project), general, TRUE, TRUE, 0);
	tg_box_pack(GTK_BOX(general), left_label(_("General notes")), FALSE, FALSE, 0);
	np->project_view =
		notes_view(&np->project_buffer, G_CALLBACK(handle_project_notes_changed), np);
	tg_box_pack(GTK_BOX(general), scrolled(np->project_view), TRUE, TRUE, 0);
}

/* Measurement page: the notes of the run or snapshot of the selected tab
 * (on the real-time tab, of the run being recorded), or why there are none */
static void add_measurement_page(struct notes_panel *np)
{
	np->measurement_stack = gtk_stack_new();
	/* TRANSLATORS: page of the notes panel with the notes of the selected
	 * run or snapshot. Short */
	gtk_stack_add_titled(
		GTK_STACK(np->stack), np->measurement_stack, "measurement", _("Measurement"));
	np->none_label = left_label("");
	gtk_label_set_wrap(GTK_LABEL(np->none_label), TRUE);
	gtk_widget_set_valign(np->none_label, GTK_ALIGN_START);
	gtk_widget_set_sensitive(np->none_label, FALSE);
	gtk_stack_add_named(GTK_STACK(np->measurement_stack), np->none_label, "none");
	GtkWidget *notes = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
	np->measurement_title = left_label("");
	gtk_label_set_ellipsize(GTK_LABEL(np->measurement_title), PANGO_ELLIPSIZE_END);
	tg_box_pack(GTK_BOX(notes), np->measurement_title, FALSE, FALSE, 0);
	np->measurement_view = notes_view(
		&np->measurement_buffer, G_CALLBACK(handle_measurement_notes_changed), np);
	tg_box_pack(GTK_BOX(notes), scrolled(np->measurement_view), TRUE, TRUE, 0);
	gtk_stack_add_named(GTK_STACK(np->measurement_stack), notes, "notes");
}

struct notes_panel *notes_panel_new(struct main_window *w)
{
	struct notes_panel *np = g_new0(struct notes_panel, 1);
	np->w = w;

	/* np->box floats over the right part of the tabs (GtkOverlay): a grip at
	 * its left edge to change the width, then the contents, which scroll if
	 * they do not fit. */
	np->box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_set_halign(np->box, GTK_ALIGN_END);
	gtk_widget_set_valign(np->box, GTK_ALIGN_FILL);
	gtk_widget_add_css_class(np->box, "notes-panel");
	np->width = remembered_width(w);
	gtk_widget_set_size_request(np->box, np->width, -1);

	tg_box_pack(GTK_BOX(np->box), create_grip(np), FALSE, FALSE, 0);

	GtkWidget *scroll = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(
		GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_NEVER);
	tg_box_pack(GTK_BOX(np->box), scroll, TRUE, TRUE, 0);
	GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
	tg_set_margin(content, 6);
	tg_container_add(scroll, content);

	add_pages(np, content);
	add_project_page(np);
	add_measurement_page(np);

	tg_show_all(np->box);
	notes_panel_show_measurement(np, NULL, NULL, NULL);
	gtk_stack_set_visible_child_name(GTK_STACK(np->stack), "project");
	notes_panel_show_project(np);
	return np;
}

GtkWidget *notes_panel_widget(struct notes_panel *np)
{
	return np->box;
}

void notes_panel_free(struct notes_panel *np)
{
	g_free(np);
}

void notes_panel_show_watch(struct notes_panel *np)
{
	if(!np) return;
	const char *label = np->w->project.watch_label;
	gtk_label_set_text(GTK_LABEL(np->watch_label), label ? label : _("(none)"));
}

void notes_panel_show_project(struct notes_panel *np)
{
	if(!np) return;
	np->updating++;
	for(int i = 0; i < ENTRY_COUNT; i++) {
		const char *text = *entry_field(np, i);
		gtk_editable_set_text(GTK_EDITABLE(np->entries[i]), text ? text : "");
		gtk_widget_remove_css_class(np->entries[i], "error");
	}
	np->updating--;
	show_date_validity(np->entries[ENTRY_DATE], 1);
	set_buffer(np, np->project_buffer, np->w->project.notes);
	notes_panel_show_watch(np);
}

void notes_panel_show_measurement(
	struct notes_panel *np, char **target, const char *title, const char *none)
{
	if(!np) return;
	if(!target) {
		np->target = NULL;
		set_buffer(np, np->measurement_buffer, NULL);
		gtk_label_set_text(GTK_LABEL(np->none_label),
			none ? none : _("Select a run or snapshot tab to write its notes."));
		gtk_stack_set_visible_child_name(GTK_STACK(np->measurement_stack), "none");
		return;
	}
	/* TRANSLATORS: title of the notes of a run or snapshot; %s is its title,
	 * such as "Run 2", "2.3 (DU)" or "Run 3 (in progress)" */
	gchar *text = g_strdup_printf(_("Notes of: %s"), title ? title : _("Snapshot"));
	gtk_label_set_text(GTK_LABEL(np->measurement_title), text);
	g_free(text);
	// Another measurement, or its notes changed elsewhere (a run that ended
	// took them): show its own. A rename keeps the text and the cursor.
	char *now = buffer_text(np->measurement_buffer);
	if(np->target != target || g_strcmp0(now, *target ? *target : ""))
		set_buffer(np, np->measurement_buffer, *target);
	g_free(now);
	np->target = target;
	gtk_stack_set_visible_child_name(GTK_STACK(np->measurement_stack), "notes");
}

void notes_panel_forget(struct notes_panel *np, char **target)
{
	if(np && np->target == target) notes_panel_show_measurement(np, NULL, NULL, NULL);
}

void notes_panel_attach_toggle(struct notes_panel *np, GSimpleAction *action)
{
	np->toggle = action;
	g_signal_connect(action, "change-state", G_CALLBACK(handle_toggle), np);
}

int notes_panel_remembered_visible(struct main_window *w)
{
	GError *err = NULL;
	gboolean v = g_key_file_get_boolean(w->config_file, "tg", CONFIG_KEY_VISIBLE, &err);
	if(err) {
		g_error_free(err);
		return 0; // hidden until the user shows it
	}
	return v;
}

/* Show or hide the panel; remembered in the configuration file */
void notes_panel_set_visible(struct notes_panel *np, int visible)
{
	if(visible) set_width(np, np->width); // the window may be smaller than last time
	gtk_widget_set_visible(np->box, visible);
	g_key_file_set_boolean(np->w->config_file, "tg", CONFIG_KEY_VISIBLE, visible);
	if(np->toggle) {
		np->updating++;
		g_simple_action_set_state(np->toggle, g_variant_new_boolean(visible));
		np->updating--;
	}
}
