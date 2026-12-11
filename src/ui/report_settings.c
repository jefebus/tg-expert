/*
    tg-expert
    Copyright (C) 2026 jefebus

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 2 as
    published by the Free Software Foundation.
*/

/* Settings > Report letterhead: the watchmaker's workshop in the PDF report.
 * Every page shows its logo and company in the header, in place of the
 * program's; the first page has a card with all of it (company, watchmaker,
 * address, phone, email, tax ID). The details belong to the user, not to a
 * session: they are kept in the [report] group of the configuration file, and
 * the logo as a PNG copy next to it, so that the original picture may be moved
 * or deleted. Nothing changes until Apply. */

#include "tg.h"
#include <glib/gstdio.h>

#define REPORT_GROUP "report"
#define ADDRESS_KEY "address"
/* The letterhead is used; its details are kept either way */
#define ENABLED_KEY "enabled"
/* Characters of a one-line field, and of the address */
#define FIELD_MAX 200
#define ADDRESS_MAX 600
/* Pixels: a larger picture is scaled down when chosen */
#define LOGO_MAX_SIDE 1024

enum {
	F_COMPANY,
	F_WATCHMAKER,
	F_PHONE,
	F_EMAIL,
	F_TAX_ID,
	F_COUNT
};
static const char *const field_keys[F_COUNT] = {
	"company", "watchmaker", "phone", "email", "tax_id"};

/* The logo file, next to the configuration file. g_free(). */
static gchar *logo_path(struct main_window *w)
{
	gchar *dir = w->config_file_name ? g_path_get_dirname(w->config_file_name)
					 : g_strdup(g_get_user_config_dir());
	gchar *path = g_build_filename(dir, REPORT_LOGO_FILE_NAME, NULL);
	g_free(dir);
	return path;
}

/* A saved text without surrounding blanks, or NULL if empty */
static char *saved_text(struct main_window *w, const char *key)
{
	gchar *s = g_key_file_get_string(w->config_file, REPORT_GROUP, key, NULL);
	if(s) g_strstrip(s);
	if(s && !*s) {
		g_free(s);
		s = NULL;
	}
	return s;
}

static char **field_place(struct report_letterhead *l, int f)
{
	switch(f) {
	case F_COMPANY:
		return &l->company;
	case F_WATCHMAKER:
		return &l->watchmaker;
	case F_PHONE:
		return &l->phone;
	case F_EMAIL:
		return &l->email;
	default:
		return &l->tax_id;
	}
}

void report_letterhead_load(struct main_window *w, struct report_letterhead *l)
{
	memset(l, 0, sizeof(*l));
	if(!w->config_file) return;
	for(int f = 0; f < F_COUNT; f++)
		*field_place(l, f) = saved_text(w, field_keys[f]);
	l->address = saved_text(w, ADDRESS_KEY);
	gchar *path = logo_path(w);
	if(g_file_test(path, G_FILE_TEST_IS_REGULAR)) l->logo = gdk_pixbuf_new_from_file(path, NULL);
	g_free(path);
}

int report_letterhead_enabled(struct main_window *w)
{
	return w->config_file &&
		g_key_file_get_boolean(w->config_file, REPORT_GROUP, ENABLED_KEY, NULL);
}

/* ---- The dialog ---- */

struct letterhead_dialog {
	struct main_window *w;
	GtkWidget *dialog;
	GtkWidget *use, *details; // "Use…" and the details it makes editable
	GtkWidget *entries[F_COUNT];
	GtkTextBuffer *address;
	GtkWidget *picture, *remove;
	GdkPixbuf *logo;  // the one shown (owned), NULL = none
	int logo_changed; // chosen or removed since the dialog opened
};

static void letterhead_dialog_free(void *data)
{
	struct letterhead_dialog *ld = data;
	if(ld->logo) g_object_unref(ld->logo);
	g_free(ld);
}

static void show_logo(struct letterhead_dialog *ld)
{
	GdkTexture *t = ld->logo ? gdk_texture_new_for_pixbuf(ld->logo) : NULL;
	gtk_picture_set_paintable(GTK_PICTURE(ld->picture), t ? GDK_PAINTABLE(t) : NULL);
	if(t) g_object_unref(t);
	gtk_widget_set_sensitive(ld->remove, ld->logo != NULL);
}

/* The picture chosen, in its right orientation and at most LOGO_MAX_SIDE */
static void logo_chosen(GtkWidget *dialog, int response, void *data)
{
	// Without a dialog, the letterhead dialog went with it: data is gone
	if(!dialog || response != GTK_RESPONSE_ACCEPT) return;
	struct letterhead_dialog *ld = data;
	GFile *gf = gtk_file_chooser_get_file(GTK_FILE_CHOOSER(dialog));
	gchar *path = gf ? g_file_get_path(gf) : NULL;
	if(gf) g_object_unref(gf);
	if(!path) return;
	GError *err = NULL;
	GdkPixbuf *pb = gdk_pixbuf_new_from_file(path, &err);
	g_free(path);
	if(!pb) {
		/* TRANSLATORS: Settings > Report letterhead: the logo chosen is not a
		 * picture the program can read */
		tg_message(GTK_WINDOW(ld->dialog), GTK_MESSAGE_ERROR,
			_("The picture could not be opened."), err ? err->message : NULL);
		g_clear_error(&err);
		return;
	}
	GdkPixbuf *upright = gdk_pixbuf_apply_embedded_orientation(pb);
	g_object_unref(pb);
	pb = upright;
	int iw = gdk_pixbuf_get_width(pb), ih = gdk_pixbuf_get_height(pb);
	if(iw > LOGO_MAX_SIDE || ih > LOGO_MAX_SIDE) {
		// The longer side exactly LOGO_MAX_SIDE, the other one rounded, at least 1
		double k = (double)LOGO_MAX_SIDE / (iw > ih ? iw : ih);
		int sw = iw >= ih ? LOGO_MAX_SIDE : MAX(1, (int)lround(iw * k));
		int sh = ih >= iw ? LOGO_MAX_SIDE : MAX(1, (int)lround(ih * k));
		GdkPixbuf *small = gdk_pixbuf_scale_simple(pb, sw, sh, GDK_INTERP_HYPER);
		if(small) {
			g_object_unref(pb);
			pb = small;
		}
	}
	if(ld->logo) g_object_unref(ld->logo);
	ld->logo = pb;
	ld->logo_changed = 1;
	show_logo(ld);
}

static void choose_logo(GtkWidget *button, struct letterhead_dialog *ld)
{
	UNUSED(button);
	/* TRANSLATORS: Settings > Report letterhead: title of the file chooser of the logo */
	GtkWidget *chooser = gtk_file_chooser_dialog_new(_("Choose the logo"),
		GTK_WINDOW(ld->dialog), GTK_FILE_CHOOSER_ACTION_OPEN, _("Cancel"),
		GTK_RESPONSE_CANCEL, _("Open"), GTK_RESPONSE_ACCEPT, NULL);
	gtk_window_set_modal(GTK_WINDOW(chooser), TRUE);
	gtk_window_set_destroy_with_parent(GTK_WINDOW(chooser), TRUE);
	GtkFileFilter *filter = gtk_file_filter_new();
	/* TRANSLATORS: Settings > Report letterhead: the files the logo can be (PNG, JPEG, SVG…) */
	gtk_file_filter_set_name(filter, _("Pictures"));
	gtk_file_filter_add_pixbuf_formats(filter);
	gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(chooser), filter);
	tg_dialog_open(chooser, logo_chosen, ld, NULL);
}

static void remove_logo(GtkWidget *button, struct letterhead_dialog *ld)
{
	UNUSED(button);
	if(ld->logo) g_object_unref(ld->logo);
	ld->logo = NULL;
	ld->logo_changed = 1;
	show_logo(ld);
}

/* The text as kept: without surrounding blanks, at most max characters; an
 * empty one removes the key */
static void keep_text(struct main_window *w, const char *key, const char *text, glong max)
{
	if(!text) text = "";
	// g_utf8_substring() does not stop at the end of the text: only a longer one is cut
	gchar *t = g_utf8_strlen(text, -1) > max ? g_utf8_substring(text, 0, max) : g_strdup(text);
	g_strstrip(t);
	if(*t)
		g_key_file_set_string(w->config_file, REPORT_GROUP, key, t);
	else
		g_key_file_remove_key(w->config_file, REPORT_GROUP, key, NULL);
	g_free(t);
}

static void letterhead_answered(GtkWidget *dialog, int response, void *data)
{
	if(!dialog || response != GTK_RESPONSE_ACCEPT) return;
	struct letterhead_dialog *ld = data;
	struct main_window *w = ld->w;
	// Unchecked, the details are kept for the next time it is checked
	g_key_file_set_boolean(
		w->config_file, REPORT_GROUP, ENABLED_KEY, tg_toggle_get(ld->use) != 0);
	for(int f = 0; f < F_COUNT; f++)
		keep_text(w, field_keys[f], gtk_editable_get_text(GTK_EDITABLE(ld->entries[f])),
			FIELD_MAX);
	GtkTextIter start, end;
	gtk_text_buffer_get_bounds(ld->address, &start, &end);
	gchar *address = gtk_text_buffer_get_text(ld->address, &start, &end, FALSE);
	keep_text(w, ADDRESS_KEY, address, ADDRESS_MAX);
	g_free(address);

	GError *err = NULL;
	if(ld->logo_changed) {
		gchar *path = logo_path(w);
		gchar *dir = g_path_get_dirname(path);
		g_mkdir_with_parents(dir, 0700);
		g_free(dir);
		int ok = ld->logo ? gdk_pixbuf_save(ld->logo, path, "png", &err, NULL)
				  : !g_file_test(path, G_FILE_TEST_EXISTS) || !g_remove(path);
		if(!ok)
			/* TRANSLATORS: Settings > Report letterhead: the copy of the logo
			 * could not be written or deleted */
			tg_message(GTK_WINDOW(w->window), GTK_MESSAGE_ERROR,
				_("The logo could not be saved."), err ? err->message : path);
		g_clear_error(&err);
		g_free(path);
	}
	if(!save_config_checked(w, &err)) {
		/* TRANSLATORS: Settings > Report letterhead: the configuration file
		 * could not be written */
		tg_message(GTK_WINDOW(w->window), GTK_MESSAGE_ERROR,
			_("The letterhead could not be saved."), err ? err->message : NULL);
		g_clear_error(&err);
	}
}

static void use_toggled(GtkWidget *check, struct letterhead_dialog *ld)
{
	gtk_widget_set_sensitive(ld->details, tg_toggle_get(check));
}

static GtkWidget *row_label(GtkWidget *grid, int row, const char *text)
{
	GtkWidget *l = gtk_label_new(text);
	gtk_label_set_xalign(GTK_LABEL(l), 0);
	gtk_widget_set_valign(l, GTK_ALIGN_START);
	gtk_widget_set_margin_top(l, 6);
	gtk_grid_attach(GTK_GRID(grid), l, 0, row, 1, 1);
	return l;
}

static GtkWidget *row_entry(GtkWidget *grid, int row, const char *label, const char *value,
	GtkInputPurpose purpose)
{
	row_label(grid, row, label);
	GtkWidget *e = gtk_entry_new();
	gtk_entry_set_max_length(GTK_ENTRY(e), FIELD_MAX);
	gtk_entry_set_input_purpose(GTK_ENTRY(e), purpose);
	gtk_entry_set_activates_default(GTK_ENTRY(e), TRUE);
	gtk_editable_set_text(GTK_EDITABLE(e), value ? value : "");
	gtk_widget_set_hexpand(e, TRUE);
	gtk_grid_attach(GTK_GRID(grid), e, 1, row, 1, 1);
	return e;
}

/* The row of the logo: a preview, Choose… and Remove */
static void logo_row(struct letterhead_dialog *ld, GtkWidget *grid, int row)
{
	/* TRANSLATORS: Settings > Report letterhead: the workshop's logo */
	row_label(grid, row, _("Logo"));
	GtkWidget *logo_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, TG_SPACE_MD);
	GtkWidget *frame = gtk_frame_new(NULL);
	ld->picture = gtk_picture_new();
	gtk_picture_set_content_fit(GTK_PICTURE(ld->picture), GTK_CONTENT_FIT_CONTAIN);
	gtk_picture_set_can_shrink(GTK_PICTURE(ld->picture), TRUE);
	gtk_widget_set_size_request(ld->picture, 200, 64);
	tg_set_margin(ld->picture, 4);
	gtk_frame_set_child(GTK_FRAME(frame), ld->picture);
	tg_box_pack(GTK_BOX(logo_box), frame, FALSE, FALSE, 0);
	GtkWidget *buttons = gtk_box_new(GTK_ORIENTATION_VERTICAL, TG_SPACE_SM);
	gtk_widget_set_valign(buttons, GTK_ALIGN_CENTER);
	/* TRANSLATORS: Settings > Report letterhead: choose the picture of the logo */
	GtkWidget *choose = gtk_button_new_with_label(_("Choose…"));
	gtk_widget_set_tooltip_text(choose,
		_("A PNG, JPEG or SVG picture. A copy is kept with the settings, so the original "
		  "may be moved or deleted."));
	g_signal_connect(choose, "clicked", G_CALLBACK(choose_logo), ld);
	tg_box_pack(GTK_BOX(buttons), choose, FALSE, FALSE, 0);
	/* TRANSLATORS: Settings > Report letterhead: no logo */
	ld->remove = gtk_button_new_with_label(_("Remove"));
	g_signal_connect(ld->remove, "clicked", G_CALLBACK(remove_logo), ld);
	tg_box_pack(GTK_BOX(buttons), ld->remove, FALSE, FALSE, 0);
	tg_box_pack(GTK_BOX(logo_box), buttons, FALSE, FALSE, 0);
	gtk_grid_attach(GTK_GRID(grid), logo_box, 1, row, 1, 1);
}

/* The row of the address: several lines, in a frame */
static void address_row(struct letterhead_dialog *ld, GtkWidget *grid, int row, const char *text)
{
	/* TRANSLATORS: Settings > Report letterhead: postal address, several lines */
	row_label(grid, row, _("Address"));
	GtkWidget *view = gtk_text_view_new();
	gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(view), GTK_WRAP_WORD_CHAR);
	gtk_text_view_set_left_margin(GTK_TEXT_VIEW(view), 4);
	gtk_text_view_set_right_margin(GTK_TEXT_VIEW(view), 4);
	gtk_text_view_set_top_margin(GTK_TEXT_VIEW(view), 4);
	gtk_text_view_set_bottom_margin(GTK_TEXT_VIEW(view), 4);
	ld->address = gtk_text_view_get_buffer(GTK_TEXT_VIEW(view));
	gtk_text_buffer_set_text(ld->address, text ? text : "", -1);
	GtkWidget *scroll = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(
		GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(scroll), 64);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), view);
	GtkWidget *frame = gtk_frame_new(NULL);
	gtk_frame_set_child(GTK_FRAME(frame), scroll);
	gtk_widget_set_hexpand(frame, TRUE);
	gtk_grid_attach(GTK_GRID(grid), frame, 1, row, 1, 1);
}

void report_settings_open(struct main_window *w)
{
	struct letterhead_dialog *ld = g_new0(struct letterhead_dialog, 1);
	ld->w = w;
	struct report_letterhead saved;
	report_letterhead_load(w, &saved);

	/* TRANSLATORS: title of Settings > Report letterhead: the watchmaker's
	 * workshop (logo, company, address...) in the PDF report */
	ld->dialog = gtk_dialog_new_with_buttons(_("Report letterhead"), GTK_WINDOW(w->window),
		GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, _("_Cancel"),
		GTK_RESPONSE_CANCEL, _("_Apply"), GTK_RESPONSE_ACCEPT, NULL);
	gtk_dialog_set_default_response(GTK_DIALOG(ld->dialog), GTK_RESPONSE_ACCEPT);
	tg_mark_response(ld->dialog, GTK_RESPONSE_ACCEPT, TG_CLASS_SUGGESTED);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, TG_SPACE_MD);
	tg_set_margin(box, TG_SPACE_LG);
	tg_box_pack(
		GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(ld->dialog))), box, TRUE, TRUE, 0);

	/* TRANSLATORS: Settings > Report letterhead, at the top */
	GtkWidget *intro = tg_add_class(
		gtk_label_new(_("Your workshop in the PDF report. Every page shows the logo and the "
				"company; the first page shows all the details, like a business card. "
				"Empty fields are left out. Unchecked, the report has the program's "
				"header and your details are kept.")),
		TG_CLASS_DIM);
	gtk_label_set_wrap(GTK_LABEL(intro), TRUE);
	gtk_label_set_max_width_chars(GTK_LABEL(intro), 56);
	gtk_label_set_xalign(GTK_LABEL(intro), 0);
	tg_box_pack(GTK_BOX(box), intro, FALSE, FALSE, 0);

	// On or off; off, the report has the program's header and the details
	// below stay as they are, greyed, for the next time
	/* TRANSLATORS: Settings > Report letterhead: unchecked, the report has the
	 * program's own header; the details are kept */
	ld->use = gtk_check_button_new_with_label(_("Use my workshop's letterhead"));
	tg_toggle_set(ld->use, report_letterhead_enabled(w));
	tg_box_pack(GTK_BOX(box), ld->use, FALSE, FALSE, 0);

	GtkWidget *grid = ld->details = gtk_grid_new();
	gtk_grid_set_column_spacing(GTK_GRID(grid), TG_SPACE_MD);
	gtk_grid_set_row_spacing(GTK_GRID(grid), TG_SPACE_SM);
	gtk_widget_set_margin_start(grid, 28); // under the check box, as its part
	tg_box_pack(GTK_BOX(box), grid, TRUE, TRUE, 0);
	gtk_widget_set_sensitive(grid, tg_toggle_get(ld->use));
	g_signal_connect(ld->use, "toggled", G_CALLBACK(use_toggled), ld);
	int row = 0;

	logo_row(ld, grid, row++);

	/* TRANSLATORS: Settings > Report letterhead: the name of the workshop or company */
	ld->entries[F_COMPANY] =
		row_entry(grid, row++, _("Company"), saved.company, GTK_INPUT_PURPOSE_FREE_FORM);
	/* TRANSLATORS: Settings > Report letterhead: the watchmaker's own name */
	ld->entries[F_WATCHMAKER] = row_entry(
		grid, row++, _("Watchmaker"), saved.watchmaker, GTK_INPUT_PURPOSE_NAME);

	address_row(ld, grid, row++, saved.address);

	/* TRANSLATORS: Settings > Report letterhead */
	ld->entries[F_PHONE] =
		row_entry(grid, row++, _("Phone"), saved.phone, GTK_INPUT_PURPOSE_PHONE);
	/* TRANSLATORS: Settings > Report letterhead */
	ld->entries[F_EMAIL] =
		row_entry(grid, row++, _("Email"), saved.email, GTK_INPUT_PURPOSE_EMAIL);
	/* TRANSLATORS: Settings > Report letterhead: the company's tax
	 * identification number (VAT number, NIF, USt-IdNr.) */
	ld->entries[F_TAX_ID] =
		row_entry(grid, row++, _("Tax ID"), saved.tax_id, GTK_INPUT_PURPOSE_FREE_FORM);

	ld->logo = saved.logo; // the dialog's now
	saved.logo = NULL;
	report_letterhead_clear(&saved);
	show_logo(ld);
	tg_dialog_open(ld->dialog, letterhead_answered, ld, letterhead_dialog_free);
}
