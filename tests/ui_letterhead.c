/* Settings > Report letterhead, used as a person would (see ui_harness.h): turned on and
 * filled in, the logo chosen (a picture too large is made smaller, one that is not a picture
 * is refused), kept in the settings across a restart, turned off with its details kept, and
 * the logo removed; and in File > Export report, the "Workshop letterhead" box and the PDF
 * written with and without it. */
#include <glib/gstdio.h>

#include "ui_harness.h"

#define TITLE "Report letterhead"
#define MENU "Report letterhead…"
#define USE "Use my workshop's letterhead"
#define CHOOSER "Choose the logo"

enum {
	E_COMPANY,
	E_WATCHMAKER,
	E_PHONE,
	E_EMAIL,
	E_TAX_ID
};

static GtkWidget *entry(GtkWidget *dialog, int n)
{
	GtkWidget *e = ui_nth(dialog, GTK_TYPE_ENTRY, n);
	CHECK(e);
	return e;
}

static const char *entry_text(GtkWidget *dialog, int n)
{
	return gtk_editable_get_text(GTK_EDITABLE(entry(dialog, n)));
}

static void set_entry(GtkWidget *dialog, int n, const char *text)
{
	gtk_editable_set_text(GTK_EDITABLE(entry(dialog, n)), text);
}

static GtkTextBuffer *address(GtkWidget *dialog)
{
	GtkWidget *view = ui_nth(dialog, GTK_TYPE_TEXT_VIEW, 0);
	CHECK(view);
	return gtk_text_view_get_buffer(GTK_TEXT_VIEW(view));
}

static char *address_text(GtkWidget *dialog)
{
	GtkTextIter a, b;
	gtk_text_buffer_get_bounds(address(dialog), &a, &b);
	return gtk_text_buffer_get_text(address(dialog), &a, &b, FALSE);
}

static int has_logo(GtkWidget *dialog)
{
	GtkWidget *picture = ui_nth(dialog, GTK_TYPE_PICTURE, 0);
	CHECK(picture);
	return gtk_picture_get_paintable(GTK_PICTURE(picture)) != NULL;
}

/* The settings file as written */
static GKeyFile *settings(void)
{
	char *path = ui_path(CONFIG_FILE_NAME);
	GKeyFile *k = g_key_file_new();
	CHECK(g_key_file_load_from_file(k, path, G_KEY_FILE_NONE, NULL));
	g_free(path);
	return k;
}

static char *saved(GKeyFile *k, const char *key)
{
	return g_key_file_get_string(k, "report", key, NULL);
}

static char *logo_file(void)
{
	return ui_path(REPORT_LOGO_FILE_NAME);
}

/* A picture of that size, in the temporary folder; g_free() the path. Its pixels are noise:
 * it does not compress, so a PDF with it is clearly larger than one with the program's icon
 * in its place. */
static char *picture(const char *name, int width, int height)
{
	GdkPixbuf *pb = gdk_pixbuf_new(GDK_COLORSPACE_RGB, TRUE, 8, width, height);
	guchar *p = gdk_pixbuf_get_pixels(pb);
	const int stride = gdk_pixbuf_get_rowstride(pb);
	unsigned seed = 12345;
	for(int y = 0; y < height; y++)
		for(int x = 0; x < width * 4; x++) {
			seed = seed * 1103515245u + 12345u;
			p[y * stride + x] = x % 4 == 3 ? 255 : (guchar)(seed >> 16);
		}
	char *path = ui_path(name);
	CHECK(gdk_pixbuf_save(pb, path, "png", NULL, NULL));
	g_object_unref(pb);
	return path;
}

/* ---- The dialog ---- */

static void inspect_first(GtkWidget *dialog, void *data)
{
	UNUSED(data);
	/* Off and empty to begin with; the details can only be edited once it is on */
	GtkWidget *use = ui_button(dialog, USE);
	CHECK(!tg_toggle_get(use));
	CHECK(!gtk_widget_is_sensitive(entry(dialog, E_COMPANY)));
	CHECK(!gtk_widget_is_sensitive(ui_button(dialog, "Choose…")));
	CHECK(!has_logo(dialog));
	for(int i = E_COMPANY; i <= E_TAX_ID; i++)
		CHECK(!*entry_text(dialog, i));
	ui_click(use);
	CHECK(tg_toggle_get(use) && gtk_widget_is_sensitive(entry(dialog, E_COMPANY)));
	CHECK(!gtk_widget_is_sensitive(ui_button(dialog, "Remove"))); // no logo to remove
	ui_click(use);
	CHECK(!gtk_widget_is_sensitive(entry(dialog, E_COMPANY)));
	ui_click(use);
}

/* Turned on and a name typed; then Cancel */
static void fill_and_cancel(GtkWidget *dialog, void *data)
{
	inspect_first(dialog, data);
	set_entry(dialog, E_COMPANY, "Not kept");
}

static void fill(GtkWidget *dialog, void *data)
{
	tg_toggle_set(ui_button(dialog, USE), TRUE);
	set_entry(dialog, E_COMPANY, "  Example Watches Ltd  ");
	set_entry(dialog, E_WATCHMAKER, "A. Watchmaker");
	set_entry(dialog, E_PHONE, "+44 20 0000 0000");
	set_entry(dialog, E_EMAIL, "workshop@example.com");
	set_entry(dialog, E_TAX_ID, "   "); // only blanks: empty
	gtk_text_buffer_set_text(address(dialog), "1 High Street\nLondon\n\n", -1);
	ui_expect_file(CHOOSER, data);
	ui_click(ui_button(dialog, "Choose…"));
	CHECK(has_logo(dialog) && gtk_widget_is_sensitive(ui_button(dialog, "Remove")));
}

static void test_fill(struct main_window *w)
{
	/* Cancel keeps nothing */
	ui_expect_do(TITLE, GTK_RESPONSE_CANCEL, fill_and_cancel, NULL);
	ui_menu(w, MENU);
	CHECK_DIALOGS_DONE();
	char *logo = logo_file();
	CHECK(!g_file_test(logo, G_FILE_TEST_EXISTS));

	/* Filled in, with blanks around the texts, and a logo too large */
	char *big = picture("big.png", 3000, 600);
	ui_expect_do(TITLE, GTK_RESPONSE_ACCEPT, fill, big);
	ui_menu(w, MENU);
	CHECK_DIALOGS_DONE();

	GKeyFile *k = settings();
	CHECK(g_key_file_get_boolean(k, "report", "enabled", NULL));
	char *s = saved(k, "company");
	CHECK(s && !strcmp(s, "Example Watches Ltd")); // without the blanks
	g_free(s);
	s = saved(k, "address");
	CHECK(s && !strcmp(s, "1 High Street\nLondon"));
	g_free(s);
	s = saved(k, "email");
	CHECK(s && !strcmp(s, "workshop@example.com"));
	g_free(s);
	CHECK(!g_key_file_has_key(k, "report", "tax_id", NULL)); // blanks only: not kept
	g_key_file_free(k);

	/* The copy, made smaller: 1024 pixels at most, in the same proportions */
	GdkPixbuf *copy = gdk_pixbuf_new_from_file(logo, NULL);
	CHECK(copy);
	CHECK(gdk_pixbuf_get_width(copy) == 1024 && gdk_pixbuf_get_height(copy) == 205);
	g_object_unref(copy);
	/* The original may go: the copy is used */
	CHECK(!g_remove(big));
	g_free(big);
	g_free(logo);
}

/* After a restart: what was saved, and the logo shown */
static void inspect_saved(GtkWidget *dialog, void *data)
{
	UNUSED(data);
	CHECK(tg_toggle_get(ui_button(dialog, USE)));
	CHECK(!strcmp(entry_text(dialog, E_COMPANY), "Example Watches Ltd"));
	CHECK(!strcmp(entry_text(dialog, E_WATCHMAKER), "A. Watchmaker"));
	CHECK(!*entry_text(dialog, E_TAX_ID));
	char *a = address_text(dialog);
	CHECK(!strcmp(a, "1 High Street\nLondon"));
	g_free(a);
	CHECK(has_logo(dialog) && gtk_widget_is_sensitive(ui_button(dialog, "Remove")));
}

/* Not a picture: refused, and the logo stays */
static void choose_wrong(GtkWidget *dialog, void *data)
{
	inspect_saved(dialog, NULL);
	ui_expect_file(CHOOSER, data);
	ui_expect("The picture could not be opened.", GTK_RESPONSE_CLOSE);
	ui_click(ui_button(dialog, "Choose…"));
	ui_expect(CHOOSER, GTK_RESPONSE_CANCEL);
	ui_click(ui_button(dialog, "Choose…"));
	CHECK(has_logo(dialog));
}

/* Off: the report has the program's header; the details stay, greyed. The logo removed. */
static void turn_off(GtkWidget *dialog, void *data)
{
	UNUSED(data);
	ui_click(ui_button(dialog, "Remove"));
	CHECK(!has_logo(dialog) && !gtk_widget_is_sensitive(ui_button(dialog, "Remove")));
	ui_click(ui_button(dialog, USE));
	CHECK(!gtk_widget_is_sensitive(entry(dialog, E_COMPANY)));
}

static void inspect_off(GtkWidget *dialog, void *data)
{
	UNUSED(data);
	CHECK(!tg_toggle_get(ui_button(dialog, USE)));
	CHECK(!gtk_widget_is_sensitive(entry(dialog, E_COMPANY)));
	CHECK(!strcmp(entry_text(dialog, E_COMPANY), "Example Watches Ltd"));
	CHECK(!has_logo(dialog));
}

static void test_saved(struct main_window *w)
{
	char *text = ui_path("not-a-picture.png");
	CHECK(g_file_set_contents(text, "not a picture", -1, NULL));
	ui_expect_do(TITLE, GTK_RESPONSE_CANCEL, choose_wrong, text);
	ui_menu(w, MENU);
	CHECK_DIALOGS_DONE();
	g_free(text);

	char *logo = logo_file();
	ui_expect_do(TITLE, GTK_RESPONSE_ACCEPT, turn_off, NULL);
	ui_menu(w, MENU);
	CHECK_DIALOGS_DONE();
	CHECK(!g_file_test(logo, G_FILE_TEST_EXISTS)); // removed
	GKeyFile *k = settings();
	CHECK(!g_key_file_get_boolean(k, "report", "enabled", NULL));
	char *s = saved(k, "company");
	CHECK(s && !strcmp(s, "Example Watches Ltd")); // kept for the next time
	g_free(s);
	g_key_file_free(k);
	g_free(logo);

	ui_expect_do(TITLE, GTK_RESPONSE_ACCEPT, inspect_off, NULL);
	ui_menu(w, MENU);
	CHECK_DIALOGS_DONE();
}

/* Where the logo goes cannot be written (a folder of that name): said, and the texts are
 * saved anyway */
static void choose_logo(GtkWidget *dialog, void *data)
{
	tg_toggle_set(ui_button(dialog, USE), TRUE);
	ui_expect_file(CHOOSER, data);
	ui_click(ui_button(dialog, "Choose…"));
	CHECK(has_logo(dialog));
}

/* The message comes once the letterhead is accepted, after the chooser: expected here, as the
 * dialogs come in the order they are expected */
static void choose_logo_not_saved(GtkWidget *dialog, void *data)
{
	choose_logo(dialog, data);
	ui_expect("The logo could not be saved.", GTK_RESPONSE_CLOSE);
}

static void test_logo_not_saved(struct main_window *w)
{
	char *logo = logo_file();
	CHECK(!g_mkdir(logo, 0700));
	char *small = picture("small.png", 200, 80);
	ui_expect_do(TITLE, GTK_RESPONSE_ACCEPT, choose_logo_not_saved, small);
	ui_menu(w, MENU);
	CHECK_DIALOGS_DONE();
	GKeyFile *k = settings();
	CHECK(g_key_file_get_boolean(k, "report", "enabled", NULL));
	g_key_file_free(k);
	CHECK(!g_rmdir(logo));
	g_free(small);
	g_free(logo);
}

/* ---- In the report ---- */

static long pdf_size(const char *path)
{
	char *data = NULL;
	gsize size = 0;
	CHECK(g_file_get_contents(path, &data, &size, NULL));
	CHECK(size > 1000 && !memcmp(data, "%PDF-", 5));
	g_free(data);
	return (long)size;
}

static void letterhead_unavailable(GtkWidget *dialog, void *data)
{
	UNUSED(data);
	GtkWidget *b = ui_button(dialog, "Workshop letterhead");
	CHECK(!gtk_widget_is_sensitive(b) && !tg_toggle_get(b));
}

static void letterhead_on(GtkWidget *dialog, void *data)
{
	UNUSED(data);
	GtkWidget *b = ui_button(dialog, "Workshop letterhead");
	CHECK(gtk_widget_is_sensitive(b) && tg_toggle_get(b));
}

static void letterhead_left_out(GtkWidget *dialog, void *data)
{
	letterhead_on(dialog, data);
	tg_toggle_set(ui_button(dialog, "Workshop letterhead"), FALSE);
}

static void letterhead_mono(GtkWidget *dialog, void *data)
{
	letterhead_on(dialog, data);
	tg_toggle_set(ui_button(dialog, "Monochrome"), TRUE);
}

static void fill_on_logo(GtkWidget *dialog, void *data)
{
	choose_logo(dialog, data);
	set_entry(dialog, E_COMPANY, "Example Watches Ltd");
	gtk_text_buffer_set_text(address(dialog), "1 High Street\nLondon", -1);
	set_entry(dialog, E_PHONE, "+44 20 0000 0000");
	set_entry(dialog, E_EMAIL, "workshop@example.com");
	set_entry(dialog, E_TAX_ID, "GB000000000");
}

static void export(struct main_window *w, void (*act)(GtkWidget *, void *), const char *path)
{
	ui_expect_do("Export report", GTK_RESPONSE_ACCEPT, act, NULL);
	ui_expect_file("Export report", path);
	ui_menu(w, "Export report…");
	CHECK_DIALOGS_DONE();
}

static void test_report(struct main_window *w)
{
	ui_signal(w);
	ui_readings(w, 20, 2, 280);

	/* Never set: the box cannot be checked */
	ui_expect_do("Export report", GTK_RESPONSE_CANCEL, letterhead_unavailable, NULL);
	ui_menu(w, "Export report…");
	CHECK_DIALOGS_DONE();

	/* On, but nothing in it: as if it were off */
	ui_expect_do(TITLE, GTK_RESPONSE_ACCEPT, inspect_first, NULL);
	ui_menu(w, MENU);
	ui_expect_do("Export report", GTK_RESPONSE_CANCEL, letterhead_unavailable, NULL);
	ui_menu(w, "Export report…");
	CHECK_DIALOGS_DONE();

	/* Filled in: checked; the PDF with it is larger (the logo, the card) */
	char *small = picture("logo.png", 600, 240);
	ui_expect_do(TITLE, GTK_RESPONSE_ACCEPT, fill_on_logo, small);
	ui_menu(w, MENU);
	CHECK_DIALOGS_DONE();
	char *with = ui_path("with.pdf"), *without = ui_path("without.pdf");
	export(w, letterhead_on, with);
	export(w, letterhead_left_out, without);
	CHECK(pdf_size(with) > pdf_size(without));

	/* Monochrome: the logo in greys, still there */
	char *mono = ui_path("mono.pdf");
	export(w, letterhead_mono, mono);
	CHECK(pdf_size(mono) > pdf_size(without));
	g_free(mono);
	g_free(with);
	g_free(without);
	g_free(small);
}

int main(void)
{
	ui_init();
	ui_run("Letterhead filled in", test_fill);
	ui_run_again("Letterhead after a restart", test_saved);
	ui_run("Logo that cannot be saved", test_logo_not_saved);
	ui_run("Letterhead in the report", test_report);
	ui_finish();
	return 0;
}
