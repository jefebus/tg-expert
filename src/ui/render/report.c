/*
    tg-expert
    Copyright (C) 2026 jefebus

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 2 as
    published by the Free Software Foundation.
*/

/* TG-16: the PDF report, written directly with Cairo's PDF backend.
 *
 * The report is drawn from a copy of the session data (struct report_data),
 * taken when the export starts, with the graph renderers shared with the
 * screen (TG-31). Text is set with PangoCairo, so that it wraps, keeps
 * Unicode and stays selectable. Everything is measured in PDF points on A4.
 *
 * Every page has a running header (logo and program, or the workshop's logo
 * and company with a letterhead; report title, job reference and date, a blue
 * rule) and a footer. Contents, each part only if it has something:
 *  - first page: the workshop's card (with a letterhead: logo, company,
 *    watchmaker, address, phone, email, tax ID), a panel with the project
 *    name, job reference, watch, last
 *    service, owner (only when asked for) and report date, a note that it is
 *    not a certificate, the general notes and a table of the runs;
 *  - each run, in the order recorded, from a new page: its period, notes,
 *    Trends (statistics, graphs, correlations), its final state and its
 *    snapshots, each on a new page with its own notes first, then its
 *    readings, paperstrip and waveforms;
 *  - current state: the real-time tab frozen at export time;
 *  - other snapshots: those of older files, without a run.
 * Notes are Markdown (a subset): paragraphs, line breaks, headings (#, ##,
 * ###), **bold**, *italic* and _italic_, lists (-, *, +, 1.). Anything else
 * is shown as written: no text is ever dropped. */

#include "tg.h"
#include <pango/pangocairo.h>
#include <fontconfig/fontconfig.h>
#include <cairo-ft.h>
#ifdef CAIRO_HAS_PDF_SURFACE
#include <cairo-pdf.h>
#endif

/* Page and type as in the user manual (docs/manual/lib.typ): A4, margins of
 * 18 mm across and 17 mm down, Inter 9.3 pt, ink text, navy titles, blue
 * subheadings, navy table heads, grey footer under a thin line */
#define MM 2.834646    // points per mm
#define PAGE_W 595.276 // A4 in points
#define PAGE_H 841.89
#define MARGIN_X (18 * MM)
/* The running header, on every page: logo, product name, report title */
#define HEADER_TOP (10 * MM)
#define HEADER_H 30.0
#define HEADER_RULE_Y (HEADER_TOP + HEADER_H + 6)
#define MARGIN_TOP (HEADER_RULE_Y + 16)	 // where the body starts
#define FOOTER_LINE_Y (PAGE_H - 17 * MM) // the footer sits in the bottom margin
#define BODY_BOTTOM (FOOTER_LINE_Y - 10)
#define CONTENT_W (PAGE_W - 2 * MARGIN_X)

#define FONT_FAMILY "Inter, Sans" // as the manual; any sans if it is missing
#define SIZE_H1 16
#define SIZE_H2 11
#define SIZE_H3 10
#define SIZE_BODY 9.3
#define SIZE_SMALL 8
#define SIZE_GRAPH 7.5 // text inside the graphs

#define MEASUREMENT_HEIGHT 420 // paperstrip and waveforms of a snapshot
#define TREND_GRAPHS_HEIGHT 300

/* Colours of the text and tables. The report's own headings are navy and
 * blue; headings written in the notes (Markdown) are black, so that the two
 * are not confused. In monochrome everything is black and grey. */
struct report_style {
	struct render_rgb ink;	     // body text
	struct render_rgb black;     // headings of the notes
	struct render_rgb title;     // report title, section headings, labels (navy)
	struct render_rgb sub;	     // subheadings (blue)
	struct render_rgb muted;     // footer and secondary lines
	struct render_rgb line;	     // rules and table borders
	struct render_rgb head_fill; // table heads
	struct render_rgb head_text;
	struct render_rgb accent; // the beat trace of the logo, on the navy tile
	struct render_rgb panel;  // background of the information panel (the manual's notes)
};

static const struct report_style style_colour = {
	.ink = {0x24 / 255., 0x37 / 255., 0x46 / 255.}, // #243746
	.black = {0, 0, 0},
	.title = {0x0B / 255., 0x16 / 255., 0x22 / 255.}, // #0B1622, navy of the manual
	.sub = {0x1F / 255., 0x78 / 255., 0xD6 / 255.},	  // #1F78D6, blue accent
	.muted = {0x5A / 255., 0x6B / 255., 0x7E / 255.}, // #5A6B7E
	.line = {0xD6 / 255., 0xDE / 255., 0xE7 / 255.},  // #D6DEE7
	.head_fill = {0x0B / 255., 0x16 / 255., 0x22 / 255.},
	.head_text = {1, 1, 1},
	.accent = {0xD4 / 255., 0x35 / 255., 0x9F / 255.}, // #D4359F, the pink of the cover trace
	.panel = {0xEE / 255., 0xF5 / 255., 0xFC / 255.}   // #EEF5FC
};

static const struct report_style style_mono = {.ink = {0, 0, 0},
	.black = {0, 0, 0},
	.title = {0, 0, 0},
	.sub = {0, 0, 0},
	.muted = {90 / 255., 90 / 255., 90 / 255.},
	.line = {.75, .75, .75},
	.head_fill = {.25, .25, .25},
	.head_text = {1, 1, 1},
	.accent = {1, 1, 1},
	.panel = {.94, .94, .94}};

struct report {
	cairo_t *cr;
	const struct report_data *d;
	const struct render_theme *th;
	const struct report_style *st;
	double y;	  // where the next block starts
	int page;	  // 1, 2...
	int pages;	  // from the first pass, 0 = not known yet
	int blank;	  // nothing drawn on this page yet
	int count_only;	  // the pages counted: the graphs, of a known size, are not drawn
	double head_size; // of the heads of the tables; 0 = SIZE_SMALL
};

static int text_set(const char *s)
{
	return s && *s;
}

/* ---- Fonts ----
 * Inter is installed with the program (share/tg-expert/fonts, the same files
 * as the manual's docs/manual/fonts) and registered with fontconfig for this
 * program only: nothing is installed in the system. The report then uses its
 * own FreeType font map, which sees them on every platform (on Windows, the
 * default one would not, as it asks Windows for its fonts). If the files are
 * not found, the default map and the system's fonts are used, as before. */

static const char *const font_files[] = {"Inter-Regular.otf", "Inter-Bold.otf", "Inter-Italic.otf"};
#define FONT_FILE_COUNT ((int)(sizeof font_files / sizeof *font_files))

static PangoFontMap *report_fontmap; // NULL: the default one

/* The folder of the running program, or NULL if it is not known */
static gchar *program_dir(void)
{
#ifdef G_OS_WIN32
	// The folder of the .exe, or its parent when the .exe is in bin/
	return g_win32_get_package_installation_directory_of_module(NULL);
#else
	gchar *exe = g_file_read_link("/proc/self/exe", NULL); // Linux; NULL elsewhere
	gchar *dir = exe ? g_path_get_dirname(exe) : NULL;
	g_free(exe);
	return dir;
#endif
}

/* The folder that has the font files: the installed one, else the source
 * tree's docs/manual/fonts, for a program run where it was built. NULL if
 * there is none. */
static gchar *fonts_dir_find(void)
{
	GPtrArray *dirs = g_ptr_array_new_with_free_func(g_free);
	gchar *prog = program_dir();
#ifdef G_OS_WIN32
	if(prog) g_ptr_array_add(dirs, g_build_filename(prog, "share", PACKAGE, "fonts", NULL));
#endif
	if(FONTDIR[0]) g_ptr_array_add(dirs, g_strdup(FONTDIR));
	for(const gchar *const *d = g_get_system_data_dirs(); *d; d++)
		g_ptr_array_add(dirs, g_build_filename(*d, PACKAGE, "fonts", NULL));
	// Not installed: the program in the source tree (an installed one has no docs/manual)
	if(prog) g_ptr_array_add(dirs, g_build_filename(prog, "docs", "manual", "fonts", NULL));
	g_ptr_array_add(dirs, g_strdup("docs/manual/fonts")); // run from the source root
	g_free(prog);
	gchar *found = NULL;
	for(guint i = 0; i < dirs->len && !found; i++) {
		gchar *path = g_build_filename(g_ptr_array_index(dirs, i), font_files[0], NULL);
		if(g_file_test(path, G_FILE_TEST_IS_REGULAR)) found = g_strdup(g_ptr_array_index(dirs, i));
		g_free(path);
	}
	g_ptr_array_free(dirs, TRUE);
	return found;
}

/* Once: register the fonts and make the report's font map. All three files
 * must load, otherwise the system's fonts are used. */
static void fonts_setup(void)
{
	static int done;
	if(done) return;
	done = 1;
	gchar *dir = fonts_dir_find();
	if(!dir) {
		debug("Report fonts: Inter not found, the system's fonts are used\n");
		return;
	}
	FcConfig *config = FcConfigGetCurrent();
	int loaded = 0;
	for(int i = 0; i < FONT_FILE_COUNT; i++) {
		gchar *path = g_build_filename(dir, font_files[i], NULL);
		if(FcConfigAppFontAddFile(config, (const FcChar8 *)path)) loaded++;
		g_free(path);
	}
	if(loaded == FONT_FILE_COUNT)
		report_fontmap = pango_cairo_font_map_new_for_font_type(CAIRO_FONT_TYPE_FT);
	debug("Report fonts: %d of %d loaded from %s, %s\n", loaded, FONT_FILE_COUNT, dir,
		report_fontmap ? "Inter is used" : "the system's fonts are used");
	g_free(dir);
}

/* The font of the text the graphs draw with Cairo's simple text: Inter if the
 * report has it, else the system's sans-serif */
static void graph_font_set(cairo_t *cr)
{
	if(report_fontmap) {
		FcPattern *want = FcPatternCreate();
		FcPatternAddString(want, FC_FAMILY, (const FcChar8 *)"Inter");
		FcConfigSubstitute(NULL, want, FcMatchPattern);
		FcDefaultSubstitute(want);
		FcResult res;
		FcPattern *match = FcFontMatch(NULL, want, &res);
		FcPatternDestroy(want);
		if(match) {
			cairo_font_face_t *face = cairo_ft_font_face_create_for_pattern(match);
			cairo_set_font_face(cr, face);
			cairo_font_face_destroy(face);
			FcPatternDestroy(match);
			return;
		}
	}
	// Inter if the system has it, else the system picks its sans-serif
	cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
}

/* ---- Pages ---- */

static PangoLayout *layout_new(struct report *r, double size, int bold, int italic, double width)
{
	PangoLayout *l = pango_cairo_create_layout(r->cr);
	if(report_fontmap) pango_context_set_font_map(pango_layout_get_context(l), report_fontmap);
	// One unit is one point: the sizes below are point sizes
	pango_cairo_context_set_resolution(pango_layout_get_context(l), 72);
	pango_layout_context_changed(l);
	PangoFontDescription *f = pango_font_description_from_string(FONT_FAMILY);
	pango_font_description_set_size(f, (int)(size * PANGO_SCALE));
	if(bold) pango_font_description_set_weight(f, PANGO_WEIGHT_BOLD);
	if(italic) pango_font_description_set_style(f, PANGO_STYLE_ITALIC);
	pango_layout_set_font_description(l, f);
	pango_font_description_free(f);
	if(width > 0) {
		pango_layout_set_width(l, (int)(width * PANGO_SCALE));
		pango_layout_set_wrap(l, PANGO_WRAP_WORD_CHAR);
	}
	return l;
}

/* Markup if it is valid, else the text as written (nothing is dropped) */
static void layout_set(PangoLayout *l, const char *markup, const char *raw)
{
	if(markup && pango_parse_markup(markup, -1, 0, NULL, NULL, NULL, NULL))
		pango_layout_set_markup(l, markup, -1);
	else
		pango_layout_set_text(l, raw ? raw : "", -1);
}

/* As in the manual: a thin line, then the program and date at the left and
 * the page at the right */
static void footer(struct report *r)
{
	cairo_set_line_width(r->cr, .5);
	render_set_rgb(r->cr, (struct render_rgb){210 / 255., 210 / 255., 210 / 255.}, 1);
	cairo_move_to(r->cr, MARGIN_X, FOOTER_LINE_Y);
	cairo_line_to(r->cr, MARGIN_X + CONTENT_W, FOOTER_LINE_Y);
	cairo_stroke(r->cr);

	if(r->page == 1) {
		/* TRANSLATORS: disclaimer in the footer of the first PDF page */
		PangoLayout *notice = layout_new(r, SIZE_SMALL, 0, 1, CONTENT_W);
		pango_layout_set_text(notice,
			_("Measurement report made with a timegrapher. It is not a certificate of conformity with any standard."),
			-1);
		render_set_rgb(r->cr, r->st->muted, 1);
		cairo_move_to(r->cr, MARGIN_X, FOOTER_LINE_Y + 17);
		pango_cairo_show_layout(r->cr, notice);
		g_object_unref(notice);
	}

	/* TRANSLATORS: footer of every page of the PDF report, at the left:
	 * program name, version, and date and time of the export */
	char *left = g_strdup_printf(_("Generated with %s %s \xC2\xB7 %s"), PROGRAM_NAME, VERSION,
		r->d->date ? r->d->date : "");
	/* TRANSLATORS: footer of every page of the PDF report, at the right */
	char *right =
		g_strdup_printf(_("page %d of %d"), r->page, r->pages > 0 ? r->pages : r->page);
	render_set_rgb(r->cr, r->st->muted, 1);
	PangoLayout *l = layout_new(r, SIZE_SMALL, 0, 0, CONTENT_W);
	pango_layout_set_text(l, left, -1);
	cairo_move_to(r->cr, MARGIN_X, FOOTER_LINE_Y + 3);
	pango_cairo_show_layout(r->cr, l);
	pango_layout_set_alignment(l, PANGO_ALIGN_RIGHT);
	pango_layout_set_text(l, right, -1);
	cairo_move_to(r->cr, MARGIN_X, FOOTER_LINE_Y + 3);
	pango_cairo_show_layout(r->cr, l);
	g_object_unref(l);
	g_free(left);
	g_free(right);
}

/* The report title: the project name, else the watch, else a generic title */
static const char *report_title(const struct report_data *d)
{
	if(text_set(d->project.title)) return d->project.title;
	if(text_set(d->project.watch_label)) return d->project.watch_label;
	/* TRANSLATORS: title of the PDF report when the project has no name */
	return _("Timegrapher report");
}

static void rounded_rect(cairo_t *cr, double x, double y, double w, double h, double r)
{
	cairo_new_sub_path(cr);
	cairo_arc(cr, x + w - r, y + r, r, -M_PI / 2, 0);
	cairo_arc(cr, x + w - r, y + h - r, r, 0, M_PI / 2);
	cairo_arc(cr, x + r, y + h - r, r, M_PI / 2, M_PI);
	cairo_arc(cr, x + r, y + r, r, M_PI, 3 * M_PI / 2);
	cairo_close_path(cr);
}

/* Used only when the program icon cannot be loaded (struct report_data
 * logo NULL): a watch at ten past ten on a navy tile, with the beat trace
 * of a timegrapher under it */
static void draw_logo(cairo_t *cr, const struct report_style *st, double x, double y, double s)
{
	cairo_save(cr);
	cairo_new_path(cr);
	rounded_rect(cr, x, y, s, s, s * 0.18);
	render_set_rgb(cr, st->title, 1);
	cairo_fill(cr);

	const double cx = x + s / 2, cy = y + s * 0.44, R = s * 0.25;
	cairo_set_source_rgb(cr, 1, 1, 1);
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
	// Crown and case
	cairo_rectangle(cr, cx - s * 0.05, cy - R - s * 0.10, s * 0.10, s * 0.07);
	cairo_fill(cr);
	cairo_set_line_width(cr, s * 0.055);
	cairo_arc(cr, cx, cy, R, 0, 2 * M_PI);
	cairo_stroke(cr);
	// Hands at ten past ten, and the centre
	cairo_set_line_width(cr, s * 0.045);
	cairo_move_to(cr, cx, cy);
	// Hour hand towards 10, minute hand towards 2 (y grows downwards)
	cairo_line_to(cr, cx + R * 0.55 * cos(-5 * M_PI / 6), cy + R * 0.55 * sin(-5 * M_PI / 6));
	cairo_move_to(cr, cx, cy);
	cairo_line_to(cr, cx + R * 0.75 * cos(-M_PI / 6), cy + R * 0.75 * sin(-M_PI / 6));
	cairo_stroke(cr);
	cairo_arc(cr, cx, cy, s * 0.035, 0, 2 * M_PI);
	cairo_fill(cr);
	// The beat trace: a flat line with a tic and a toc
	const double by = y + s * 0.85, x0 = x + s * 0.14, x1 = x + s * 0.86, w = x1 - x0;
	cairo_set_line_width(cr, s * 0.04);
	cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
	cairo_move_to(cr, x0, by);
	cairo_line_to(cr, x0 + w * 0.22, by);
	cairo_line_to(cr, x0 + w * 0.28, by - s * 0.09);
	cairo_line_to(cr, x0 + w * 0.34, by + s * 0.04);
	cairo_line_to(cr, x0 + w * 0.40, by);
	cairo_line_to(cr, x0 + w * 0.62, by);
	cairo_line_to(cr, x0 + w * 0.68, by - s * 0.07);
	cairo_line_to(cr, x0 + w * 0.74, by + s * 0.03);
	cairo_line_to(cr, x0 + w * 0.80, by);
	cairo_line_to(cr, x1, by);
	render_set_rgb(cr, st->accent, 1);
	cairo_stroke(cr);
	cairo_restore(cr);
}

/* A picture scaled to fit max_w x max_h (it keeps its proportions), its left
 * edge at x and centred on the height; returns the width drawn */
static double draw_pixbuf_fit(
	cairo_t *cr, GdkPixbuf *pb, double x, double y, double max_w, double max_h)
{
	int iw = gdk_pixbuf_get_width(pb), ih = gdk_pixbuf_get_height(pb);
	if(iw <= 0 || ih <= 0) return 0;
	double k = fmin(max_w / iw, max_h / ih);
	cairo_save(cr);
	cairo_translate(cr, x, y + (max_h - ih * k) / 2);
	cairo_scale(cr, k, k);
	gdk_cairo_set_source_pixbuf(cr, pb, 0, 0);
	cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_BEST);
	cairo_paint(cr);
	cairo_restore(cr);
	return iw * k;
}

int report_letterhead_set(const struct report_letterhead *l)
{
	return l->logo || text_set(l->company) || text_set(l->watchmaker) ||
		text_set(l->address) || text_set(l->phone) || text_set(l->email) ||
		text_set(l->tax_id);
}

void report_letterhead_clear(struct report_letterhead *l)
{
	g_free(l->company);
	g_free(l->watchmaker);
	g_free(l->address);
	g_free(l->phone);
	g_free(l->email);
	g_free(l->tax_id);
	if(l->logo) g_object_unref(l->logo);
	memset(l, 0, sizeof(*l));
}

/* The widest logo of the header: three times its height */
#define HEADER_LOGO_MAX_W (3 * HEADER_H)
/* The right part of the header: the report title, the reference and date */
#define HEADER_RIGHT_W (CONTENT_W * 0.55)

/* The running header of every page: a logo and a name at the left (the
 * workshop's with a letterhead, else the program's), the report title with
 * the job reference and date at the right, a rule under them */
static void header(struct report *r)
{
	const struct report_data *d = r->d;
	const int letterhead = report_letterhead_set(&d->letterhead);
	double tx = MARGIN_X;
	const char *name = PROGRAM_NAME;
	if(letterhead) {
		// The workshop's logo, wide ones too, and its company; either may be missing
		if(d->letterhead.logo)
			tx += draw_pixbuf_fit(r->cr, d->letterhead.logo, MARGIN_X, HEADER_TOP,
				      HEADER_LOGO_MAX_W, HEADER_H) +
				9;
		name = text_set(d->letterhead.company) ? d->letterhead.company : NULL;
	} else if(d->logo) {
		// The program icon, centred in the square
		int iw = gdk_pixbuf_get_width(d->logo), ih = gdk_pixbuf_get_height(d->logo);
		double k = HEADER_H / fmax(iw, ih);
		draw_pixbuf_fit(
			r->cr, d->logo, MARGIN_X + (HEADER_H - iw * k) / 2, HEADER_TOP, HEADER_H, HEADER_H);
		tx += HEADER_H + 9;
	} else {
		draw_logo(r->cr, r->st, MARGIN_X, HEADER_TOP, HEADER_H);
		tx += HEADER_H + 9;
	}

	// At the left, up to the right part; shortened with "…" if too long
	const double lw = MARGIN_X + CONTENT_W - HEADER_RIGHT_W - 8 - tx;
	PangoLayout *l;
	if(name) {
		l = layout_new(r, 11, 1, 0, lw);
		pango_layout_set_ellipsize(l, PANGO_ELLIPSIZE_END);
		pango_layout_set_text(l, name, -1);
		render_set_rgb(r->cr, r->st->title, 1);
		cairo_move_to(r->cr, tx, HEADER_TOP + 1);
		pango_cairo_show_layout(r->cr, l);
		g_object_unref(l);
	}
	l = layout_new(r, SIZE_SMALL, 0, 0, lw);
	pango_layout_set_ellipsize(l, PANGO_ELLIPSIZE_END);
	/* TRANSLATORS: under the program name in the header of every page of the PDF report */
	pango_layout_set_text(l, _("Timegrapher measurement report"), -1);
	render_set_rgb(r->cr, r->st->sub, 1);
	cairo_move_to(r->cr, tx, HEADER_TOP + 17);
	pango_cairo_show_layout(r->cr, l);
	g_object_unref(l);

	// At the right, shortened with "…" if it is too long
	const double rw = HEADER_RIGHT_W, rx = MARGIN_X + CONTENT_W - rw;
	l = layout_new(r, 11, 1, 0, rw);
	pango_layout_set_alignment(l, PANGO_ALIGN_RIGHT);
	pango_layout_set_ellipsize(l, PANGO_ELLIPSIZE_END);
	pango_layout_set_text(l, report_title(d), -1);
	render_set_rgb(r->cr, r->st->ink, 1);
	cairo_move_to(r->cr, rx, HEADER_TOP + 1);
	pango_cairo_show_layout(r->cr, l);
	g_object_unref(l);
	char *meta = text_set(d->project.project_reference)
		? g_strdup_printf(
			  "%s \xC2\xB7 %s", d->project.project_reference, d->date ? d->date : "")
		: g_strdup(d->date ? d->date : "");
	l = layout_new(r, SIZE_SMALL, 0, 0, rw);
	pango_layout_set_alignment(l, PANGO_ALIGN_RIGHT);
	pango_layout_set_ellipsize(l, PANGO_ELLIPSIZE_END);
	pango_layout_set_text(l, meta, -1);
	render_set_rgb(r->cr, r->st->muted, 1);
	cairo_move_to(r->cr, rx, HEADER_TOP + 17);
	pango_cairo_show_layout(r->cr, l);
	g_object_unref(l);
	g_free(meta);

	cairo_set_line_width(r->cr, 1.2);
	render_set_rgb(r->cr, r->st->sub, 1);
	cairo_move_to(r->cr, MARGIN_X, HEADER_RULE_Y);
	cairo_line_to(r->cr, MARGIN_X + CONTENT_W, HEADER_RULE_Y);
	cairo_stroke(r->cr);
}

static void new_page(struct report *r)
{
	footer(r);
	cairo_show_page(r->cr);
	r->page++;
	header(r);
	r->y = MARGIN_TOP;
	r->blank = 1;
}

/* Room for h points from r->y, or a new page. A block taller than a page
 * is drawn on a fresh page anyway. */
static void ensure(struct report *r, double h)
{
	if(!r->blank && r->y + h > BODY_BOTTOM) new_page(r);
	r->blank = 0;
}

/* The lines of a layout from r->y, going to a new page between lines when
 * needed, so that long text continues on the next page */
static void show_lines(struct report *r, PangoLayout *l, double x, struct render_rgb col)
{
	int n = pango_layout_get_line_count(l);
	// Lines are placed one by one, so the layout's spacing is added here
	double spacing = pango_layout_get_spacing(l) / (double)PANGO_SCALE;
	for(int i = 0; i < n; i++) {
		PangoLayoutLine *line = pango_layout_get_line_readonly(l, i);
		PangoRectangle logical;
		pango_layout_line_get_extents(line, NULL, &logical);
		double h = logical.height / (double)PANGO_SCALE;
		double base = -logical.y / (double)PANGO_SCALE;
		ensure(r, h);
		render_set_rgb(r->cr, col, 1); // the footer of a new page changed it
		cairo_move_to(r->cr, x + logical.x / (double)PANGO_SCALE, r->y + base);
		pango_cairo_show_layout_line(r->cr, line);
		r->y += h + (i + 1 < n ? spacing : 0);
	}
}

/* How a paragraph is set, and the space after it */
struct text_format {
	double size;
	int italic;
	struct render_rgb col;
	double after;
};

/* markup (NULL: none) is Pango markup, and raw the same text without it */
static void text_block(
	struct report *r, const char *markup, const char *raw, const struct text_format *f)
{
	PangoLayout *l = layout_new(r, f->size, 0, f->italic, CONTENT_W);
	// The manual's line spacing (leading 1.1 em)
	pango_layout_set_spacing(l, (int)(f->size * 0.25 * PANGO_SCALE));
	layout_set(l, markup, raw);
	show_lines(r, l, MARGIN_X, f->col);
	g_object_unref(l);
	r->y += f->after;
}

/* Secondary lines (source, position, notices): grey as in the manual's captions */
static void muted(struct report *r, const char *text, int italic, double after)
{
	const struct text_format f = {
		.size = SIZE_SMALL, .italic = italic, .col = r->st->muted, .after = after};
	text_block(r, NULL, text, &f);
}

/* How a heading is set; it is kept on the same page as the first keep points after it */
struct heading_format {
	double size;
	struct render_rgb col;
	double before;
	double keep;
};

static void heading_markup(
	struct report *r, const char *markup, const char *raw, const struct heading_format *f)
{
	if(!r->blank) r->y += f->before;
	PangoLayout *l = layout_new(r, f->size, 1, 0, CONTENT_W);
	layout_set(l, markup, raw);
	int w, h;
	pango_layout_get_size(l, &w, &h);
	ensure(r, h / (double)PANGO_SCALE + f->keep);
	show_lines(r, l, MARGIN_X, f->col);
	g_object_unref(l);
	r->y += f->size * 0.4;
}

/* The report's own headings: level 1 navy, the others teal */
static void heading(struct report *r, const char *text, double size, double before, double keep)
{
	const struct heading_format f = {.size = size,
		.col = size >= SIZE_H1 ? r->st->title : r->st->sub,
		.before = before,
		.keep = keep};
	heading_markup(r, NULL, text, &f);
}

static void rule(struct report *r, double after)
{
	ensure(r, 1);
	cairo_set_line_width(r->cr, .5);
	render_set_rgb(r->cr, r->st->line, 1);
	cairo_move_to(r->cr, MARGIN_X, r->y + .5);
	cairo_line_to(r->cr, MARGIN_X + CONTENT_W, r->y + .5);
	cairo_stroke(r->cr);
	r->y += after;
}

/* ---- Markdown ---- */

static void append_escaped(GString *out, const char *s, size_t n)
{
	if(!n) return;
	char *e = g_markup_escape_text(s, (gssize)n);
	g_string_append(out, e);
	g_free(e);
}

/* Letters and digits, and any byte of a non-ASCII character */
static int word_byte(unsigned char c)
{
	return c >= 0x80 || g_ascii_isalnum(c);
}

static int md_space(char c)
{
	return c == ' ' || c == '\n' || c == '\t';
}

/* Whether the marker at s[open] (mlen characters c) can open a part: the
 * content does not start with a space, and _ only opens at a word boundary,
 * so that names like snake_case stay as written. */
static int md_opens(const char *s, size_t n, size_t open, size_t mlen, char c)
{
	size_t first = open + mlen;
	if(first >= n || md_space(s[first])) return 0;
	return c != '_' || open == 0 || !word_byte((unsigned char)s[open - 1]);
}

/* Whether a part opened with mlen characters c can close at s[j], which is one
 * of them: the content does not end with a space, and _ only closes at a word
 * boundary */
static int md_closes(const char *s, size_t n, size_t j, size_t mlen, char c)
{
	if(mlen == 2 && s[j + 1] != c) return 0;
	if(md_space(s[j - 1])) return 0;
	return c != '_' || j + 1 >= n || !word_byte((unsigned char)s[j + 1]);
}

/* Where the marker opened at s[open] (mlen characters c) closes, or 0. The
 * content must not be empty. */
static size_t md_close(const char *s, size_t n, size_t open, size_t mlen, char c)
{
	if(!md_opens(s, n, open, mlen, c)) return 0;
	for(size_t j = open + mlen + 1; j + mlen <= n; j++) {
		if(s[j] != c) continue;
		if(mlen == 1 && c == '*' && j + 1 < n && s[j + 1] == '*')
			j++; // a ** inside *...* belongs to a bold part
		else if(md_closes(s, n, j, mlen, c))
			return j;
	}
	return 0;
}

/* **bold**, *italic* and _italic_ to Pango markup; the rest escaped */
static void md_inline(GString *out, const char *s, size_t n)
{
	size_t run = 0, i = 0;
	while(i < n) {
		char c = s[i];
		if(c != '*' && c != '_') {
			i++;
			continue;
		}
		size_t mlen = c == '*' && i + 1 < n && s[i + 1] == '*' ? 2 : 1;
		size_t close = md_close(s, n, i, mlen, c);
		if(!close) {
			i += mlen; // shown as written
			continue;
		}
		append_escaped(out, s + run, i - run);
		g_string_append(out, mlen == 2 ? "<b>" : "<i>");
		md_inline(out, s + i + mlen, close - i - mlen);
		g_string_append(out, mlen == 2 ? "</b>" : "</i>");
		i = close + mlen;
		run = i;
	}
	append_escaped(out, s + run, n - run);
}

static char *md_markup(const char *s)
{
	GString *out = g_string_new(NULL);
	md_inline(out, s, strlen(s));
	return g_string_free(out, FALSE);
}

enum md_block {
	MD_NONE,
	MD_PARAGRAPH,
	MD_ITEM
};

#define MD_MARKER_SIZE 16

/* Notes being written: the block read so far, until the line that ends it */
struct md_writer {
	struct report *r;
	GString *text;
	enum md_block kind;
	char marker[MD_MARKER_SIZE]; // of a list item
};

/* A list item: the marker in the hanging indent, on the first line */
static void md_write_item(struct md_writer *w, const char *markup)
{
	struct report *r = w->r;
	const double indent = 18;
	PangoLayout *l = layout_new(r, SIZE_BODY, 0, 0, CONTENT_W - indent);
	layout_set(l, markup, w->text->str);
	PangoLayoutLine *first = pango_layout_get_line_readonly(l, 0);
	if(first) {
		PangoRectangle logical;
		pango_layout_line_get_extents(first, NULL, &logical);
		ensure(r, logical.height / (double)PANGO_SCALE);
		PangoLayout *m = layout_new(r, SIZE_BODY, 0, 0, 0);
		pango_layout_set_text(m, w->marker, -1);
		render_set_rgb(r->cr, r->st->ink, 1);
		cairo_move_to(r->cr, MARGIN_X + 5, r->y);
		pango_cairo_show_layout(r->cr, m);
		g_object_unref(m);
	}
	show_lines(r, l, MARGIN_X + indent, r->st->ink);
	g_object_unref(l);
	r->y += 2;
}

/* Write the block read so far, if any, and start with none */
static void md_flush(struct md_writer *w)
{
	if(w->kind != MD_NONE && w->text->len) {
		char *markup = md_markup(w->text->str);
		if(w->kind == MD_PARAGRAPH) {
			const struct text_format f = {
				.size = SIZE_BODY, .col = w->r->st->ink, .after = 4};
			text_block(w->r, markup, w->text->str, &f);
		} else
			md_write_item(w, markup);
		g_free(markup);
	}
	w->kind = MD_NONE;
	g_string_truncate(w->text, 0);
}

/* A list item marker at p: "-", "*" or "+" then a space, or a number then
 * "." or ")" and a space. Writes what to show and returns the text after it. */
static const char *md_item(const char *p, char *marker, size_t size)
{
	if((*p == '-' || *p == '*' || *p == '+') && p[1] == ' ') {
		snprintf(marker, size, "\xE2\x80\xA2"); // bullet
		p += 2;
	} else {
		const char *q = p;
		while(*q >= '0' && *q <= '9' && q - p < 9)
			q++;
		if(q == p || (*q != '.' && *q != ')') || q[1] != ' ') return NULL;
		snprintf(marker, size, "%.*s.", (int)(q - p), p);
		p = q + 2;
	}
	while(*p == ' ')
		p++;
	return *p ? p : NULL;
}

/* A heading: #, ## or ### and a space. 0 if the line p is not one. */
static int md_heading(struct md_writer *w, const char *p)
{
	// In black: the report's own headings are navy and teal
	static const double sizes[] = {SIZE_H2, SIZE_H3, SIZE_BODY + .5};
	int hashes = 0;
	while(p[hashes] == '#')
		hashes++;
	if(hashes < 1 || hashes > 3 || p[hashes] != ' ') return 0;
	const char *h = p + hashes;
	while(*h == ' ')
		h++;
	if(!*h) return 0;
	md_flush(w);
	char *markup = md_markup(h);
	const struct heading_format f = {.size = sizes[hashes - 1],
		.col = w->r->st->black,
		.before = 6,
		.keep = 2 * SIZE_BODY};
	heading_markup(w->r, markup, h, &f);
	g_free(markup);
	return 1;
}

/* The first line of a list item. 0 if the line p is not one. */
static int md_start_item(struct md_writer *w, const char *p)
{
	char marker[MD_MARKER_SIZE];
	const char *item = md_item(p, marker, sizeof(marker));
	if(!item) return 0;
	md_flush(w); // the block before, with its own marker
	w->kind = MD_ITEM;
	memcpy(w->marker, marker, sizeof(marker));
	g_string_assign(w->text, item);
	return 1;
}

static void md_line(struct md_writer *w, char *line)
{
	size_t len = strlen(line);
	if(len && line[len - 1] == '\r') line[len - 1] = 0;
	const char *p = line;
	while(*p == ' ' || *p == '\t')
		p++;
	if(!*p) { // a blank line ends the block
		md_flush(w);
		return;
	}
	// A heading is indented by 3 spaces at most
	if(p - line <= 3 && md_heading(w, p)) return;
	if(md_start_item(w, p)) return;
	// Another line of the same paragraph or item: the line break is kept
	if(w->kind == MD_NONE)
		w->kind = MD_PARAGRAPH;
	else
		g_string_append_c(w->text, '\n');
	g_string_append(w->text, p);
}

static void markdown(struct report *r, const char *text)
{
	struct md_writer w = {.r = r, .text = g_string_new(NULL), .kind = MD_NONE};
	gchar **lines = g_strsplit(text, "\n", -1);
	for(int i = 0; lines[i]; i++)
		md_line(&w, lines[i]);
	md_flush(&w);
	g_string_free(w.text, TRUE);
	g_strfreev(lines);
	r->y += 4;
}

/* ---- Blocks ---- */

/* The project details in a panel like the manual's notes: pale background,
 * a teal bar at the left, labels in navy and values beside them */
static void info_panel(struct report *r)
{
	const struct project_metadata *m = &r->d->project;
	const char *labels[6], *values[6];
	int n = 0;
#define ROW(L, V)                  \
	if(text_set(V)) {          \
		labels[n] = (L);   \
		values[n++] = (V); \
	}
	ROW(_("Project name"), m->title);
	ROW(_("Job reference"), m->project_reference);
	ROW(_("Watch"), m->watch_label);
	ROW(_("Last service"), m->last_service_date);
	if(r->d->include_owner) ROW(_("Owner"), m->owner);
	/* TRANSLATORS: PDF report, in the panel with the project details: when it was made */
	ROW(_("Report date"), r->d->date);
#undef ROW
	if(!n) return;

	const double pad = 9, bar = 2.5, label_w = 118;
	const double value_x = MARGIN_X + bar + pad + label_w;
	const double value_w = MARGIN_X + CONTENT_W - pad - value_x;
	PangoLayout *lab[6], *val[6];
	double rows[6], h = 2 * pad - 4;
	for(int i = 0; i < n; i++) {
		lab[i] = layout_new(r, SIZE_BODY, 1, 0, label_w - 6);
		pango_layout_set_text(lab[i], labels[i], -1);
		val[i] = layout_new(r, SIZE_BODY, i == 0, 0, value_w);
		pango_layout_set_text(val[i], values[i], -1);
		int lh, vh;
		pango_layout_get_size(lab[i], NULL, &lh);
		pango_layout_get_size(val[i], NULL, &vh);
		rows[i] = fmax(lh, vh) / (double)PANGO_SCALE + 4;
		h += rows[i];
	}
	ensure(r, h);
	const double top = r->y;
	render_set_rgb(r->cr, r->st->panel, 1);
	cairo_rectangle(r->cr, MARGIN_X, top, CONTENT_W, h);
	cairo_fill(r->cr);
	render_set_rgb(r->cr, r->st->sub, 1);
	cairo_rectangle(r->cr, MARGIN_X, top, bar, h);
	cairo_fill(r->cr);
	double y = top + pad - 2;
	for(int i = 0; i < n; i++) {
		render_set_rgb(r->cr, r->st->title, 1);
		cairo_move_to(r->cr, MARGIN_X + bar + pad, y);
		pango_cairo_show_layout(r->cr, lab[i]);
		render_set_rgb(r->cr, r->st->ink, 1);
		cairo_move_to(r->cr, value_x, y);
		pango_cairo_show_layout(r->cr, val[i]);
		g_object_unref(lab[i]);
		g_object_unref(val[i]);
		y += rows[i];
	}
	r->y = top + h + 8;
}

/* The card of the workshop on the first page, like a business card: the logo
 * at the left; the company, the watchmaker, the address, phone, email and
 * tax ID beside it. Only what is set is shown. */
#define CARD_LINES 6
#define CARD_LOGO_W (45 * MM) // the largest logo of the card
#define CARD_LOGO_H (22 * MM)

/* The texts of the card, laid out one above the other */
struct card_text {
	PangoLayout *lines[CARD_LINES];
	double heights[CARD_LINES];
	int bold[CARD_LINES]; // the company
	int n;
	double w, h; // of them all
};

/* The size of the logo in the card, 0 x 0 without one */
static void card_logo_size(const struct report_letterhead *lh, double *w, double *h)
{
	*w = *h = 0;
	if(!lh->logo) return;
	int iw = gdk_pixbuf_get_width(lh->logo), ih = gdk_pixbuf_get_height(lh->logo);
	if(iw <= 0 || ih <= 0) return;
	double k = fmin(CARD_LOGO_W / iw, CARD_LOGO_H / ih);
	*w = iw * k;
	*h = ih * k;
}

/* "Phone: %s" and the like, or NULL when not set; g_free() */
static char *card_labelled(const char *format, const char *value)
{
	return text_set(value) ? g_strdup_printf(format, value) : NULL;
}

/* The texts that are set, max_w wide at most; unref their layouts after use */
static void card_text_make(
	struct report *r, const struct report_letterhead *lh, double max_w, struct card_text *t)
{
	/* TRANSLATORS: PDF report, in the workshop's card on the first page;
	 * %s is a phone number */
	char *phone = card_labelled(_("Phone: %s"), lh->phone);
	/* TRANSLATORS: PDF report, in the workshop's card; %s is an email address */
	char *email = card_labelled(_("Email: %s"), lh->email);
	/* TRANSLATORS: PDF report, in the workshop's card; %s is the company's
	 * tax identification number (VAT number, NIF, USt-IdNr.) */
	char *tax = card_labelled(_("Tax ID: %s"), lh->tax_id);
	const char *texts[CARD_LINES] = {lh->company, lh->watchmaker, lh->address, phone, email, tax};
	memset(t, 0, sizeof(*t));
	for(int i = 0; i < CARD_LINES; i++) {
		if(!text_set(texts[i])) continue;
		const int company = i == 0;
		PangoLayout *l = layout_new(r, company ? 12 : SIZE_BODY, company, 0, max_w);
		pango_layout_set_spacing(l, (int)(SIZE_BODY * 0.2 * PANGO_SCALE));
		pango_layout_set_text(l, texts[i], -1);
		PangoRectangle ext;
		pango_layout_get_extents(l, NULL, &ext);
		t->w = fmax(t->w, ext.width / (double)PANGO_SCALE);
		t->heights[t->n] = ext.height / (double)PANGO_SCALE + (company ? 5 : 2);
		t->h += t->heights[t->n];
		t->bold[t->n] = company;
		t->lines[t->n++] = l;
	}
	g_free(phone);
	g_free(email);
	g_free(tax);
}

static void letterhead_card(struct report *r)
{
	const struct report_letterhead *lh = &r->d->letterhead;
	if(!report_letterhead_set(lh)) return;
	const double pad = 10, gap = 14;
	double logo_w, logo_h;
	card_logo_size(lh, &logo_w, &logo_h);
	const double text_x = MARGIN_X + pad + (logo_w > 0 ? logo_w + gap : 0);
	struct card_text t;
	card_text_make(r, lh, MARGIN_X + CONTENT_W - pad - text_x, &t);

	const double inner_h = fmax(logo_h, t.h);
	const double h = inner_h + 2 * pad;
	const double w = fmin(CONTENT_W, text_x - MARGIN_X + t.w + pad);
	ensure(r, h);
	const double top = r->y;
	cairo_new_path(r->cr);
	rounded_rect(r->cr, MARGIN_X + .4, top + .4, w - .8, h - .8, 6);
	cairo_set_line_width(r->cr, .8);
	render_set_rgb(r->cr, r->st->line, 1);
	cairo_stroke(r->cr);
	if(logo_w > 0)
		draw_pixbuf_fit(r->cr, lh->logo, MARGIN_X + pad, top + pad + (inner_h - logo_h) / 2,
			CARD_LOGO_W, logo_h);
	double y = top + pad + (inner_h - t.h) / 2;
	for(int i = 0; i < t.n; i++) {
		render_set_rgb(r->cr, t.bold[i] ? r->st->title : r->st->ink, 1);
		cairo_move_to(r->cr, text_x, y);
		pango_cairo_show_layout(r->cr, t.lines[i]);
		y += t.heights[i];
		g_object_unref(t.lines[i]);
	}
	r->y = top + h + 10;
}
#undef CARD_LINES
#undef CARD_LOGO_W
#undef CARD_LOGO_H

static void report_header(struct report *r)
{
	const struct project_metadata *m = &r->d->project;
	letterhead_card(r);
	info_panel(r);
	rule(r, 10);
	if(r->d->notes && text_set(m->notes)) {
		/* TRANSLATORS: heading of the notes in the PDF report */
		heading(r, _("Notes"), SIZE_H2, 0, 2 * SIZE_BODY);
		markdown(r, m->notes);
	}
}

/* The positions with readings, as a mask for render_position_legend() */
static unsigned trend_positions(const struct trend *t)
{
	unsigned mask = 0;
	for(int i = 0; i < t->count; i++) {
		int p = t->samples[i].position;
		if(p >= POS_NONE && p < POS_COUNT && !t->samples[i].settling) mask |= 1u << p;
	}
	return mask ? mask : 1u << POS_NONE;
}

/* The Trends of a run: statistics, graphs and correlations */
static void report_trends(struct report *r, const struct trend *t)
{
	/* TRANSLATORS: heading of the PDF report: the long-term statistics and
	 * graphs of a run, as on the Trend page */
	heading(r, _("Trends"), SIZE_H2, 10, 60);
	char d[32];
	format_duration(d, sizeof(d), trend_elapsed(t));
	/* TRANSLATORS: PDF report: the time the trends of a run cover; %s is a
	 * duration such as 1:32:10 */
	char *interval = g_strdup_printf(_("Interval: the whole run, 0:00 to %s."), d);
	muted(r, interval, 0, 6);
	g_free(interval);
	if(!t->count) {
		muted(r, _("No readings were recorded"), 1, 6);
		return;
	}

	struct trend_render_options o = {.sections = TREND_RENDER_STATS,
		.span_s = 0,
		.rate_range = 0,
		.be_range = 0,
		.font = SIZE_GRAPH + .5,
		.calibrating = 0};
	double h = render_trend_stats_height(t, o.font);
	ensure(r, h);
	cairo_save(r->cr);
	cairo_translate(r->cr, MARGIN_X, r->y);
	if(!r->count_only) render_trend(r->cr, CONTENT_W, h, t, &o, r->th);
	cairo_restore(r->cr);
	r->y += h + 6;

	o.sections = TREND_RENDER_GRAPHS;
	ensure(r, TREND_GRAPHS_HEIGHT);
	cairo_save(r->cr);
	cairo_translate(r->cr, MARGIN_X, r->y);
	if(!r->count_only) render_trend(r->cr, CONTENT_W, TREND_GRAPHS_HEIGHT, t, &o, r->th);
	cairo_restore(r->cr);
	r->y += TREND_GRAPHS_HEIGHT + 10;

	// The correlations side by side, square
	static const char *titles[CORRELATION_COUNT] = {
		N_("Amplitude → rate"), N_("B.E. → rate"), N_("B.E. → amplitude")};
	const double gap = 12, side = (CONTENT_W - 2 * gap) / 3;
	heading(r, _("Correlations"), SIZE_H3, 8, side + 30);
	ensure(r, side + 30);
	for(int k = 0; k < CORRELATION_COUNT; k++) {
		double x = MARGIN_X + k * (side + gap);
		PangoLayout *l = layout_new(r, SIZE_SMALL, 1, 0, side);
		pango_layout_set_alignment(l, PANGO_ALIGN_CENTER);
		pango_layout_set_text(l, _(titles[k]), -1);
		render_set_rgb(r->cr, r->st->ink, 1);
		cairo_move_to(r->cr, x, r->y);
		pango_cairo_show_layout(r->cr, l);
		g_object_unref(l);

		struct correlation_options co = {
			.kind = k, .position = -1, .rate_range = 0, .be_range = 0, .font = 6.5};
		correlation_time_range(t, 0, &co.t0, &co.t1);
		cairo_save(r->cr);
		cairo_translate(r->cr, x, r->y + 12);
		if(!r->count_only) render_correlation(r->cr, side, side, t, &co, r->th);
		cairo_restore(r->cr);
	}
	r->y += side + 12 + 4;
	render_position_legend(r->cr, r->th, MARGIN_X, r->y + 8, SIZE_GRAPH, trend_positions(t));
	r->y += 18;
}

/* RATE, AMP., B.E., BEAT, L.A. and cal of a reading, as on screen */
static void results_table(struct report *r, const struct snapshot *s)
{
	static const char *heads[6] = {"RATE", "AMP.", "B.E.", "BEAT", "L.A.", "cal"};
	char v[6][48];
	snprintf(v[0], sizeof(v[0]), "%+.1f s/d", s->rate);
	if(!s->rate_only && s->amp > 0) {
		char amp[48];
		snapshot_amp_string(amp, sizeof(amp), s);
		g_strlcpy(v[1], amp, sizeof(v[1]));
	} else
		snprintf(v[1], sizeof(v[1]), "\xE2\x80\x94");
	if(!s->rate_only)
		snprintf(v[2], sizeof(v[2]), "%.2f ms", s->be);
	else
		snprintf(v[2], sizeof(v[2]), "\xE2\x80\x94");
	if(s->bph)
		snprintf(v[3], sizeof(v[3]), "%d", s->bph);
	else
		snprintf(v[3], sizeof(v[3]), "%d (%s)", s->guessed_bph, _("auto"));
	snprintf(v[4], sizeof(v[4]), "%.0f\xC2\xB0", s->la);
	snprintf(v[5], sizeof(v[5]), "%+.1f s/d", s->cal / 10.0);

	// A table as in the manual: navy head row with white bold text, thin
	// grey borders, the values below
	const double head_h = 15, value_h = 22, inset = 5;
	// AMP. has the most room: it can show tic and toc too
	static const double share[6] = {.16, .25, .15, .18, .10, .16};
	ensure(r, head_h + value_h + 8);
	const double top = r->y;
	render_set_rgb(r->cr, r->st->head_fill, 1);
	cairo_rectangle(r->cr, MARGIN_X, top, CONTENT_W, head_h);
	cairo_fill(r->cr);
	cairo_set_line_width(r->cr, .35);
	render_set_rgb(r->cr, r->st->line, 1);
	cairo_rectangle(r->cr, MARGIN_X, top, CONTENT_W, head_h + value_h);
	double x = MARGIN_X;
	for(int i = 0; i < 5; i++) {
		x += share[i] * CONTENT_W;
		cairo_move_to(r->cr, x, top);
		cairo_line_to(r->cr, x, top + head_h + value_h);
	}
	cairo_stroke(r->cr);
	x = MARGIN_X;
	for(int i = 0; i < 6; i++) {
		const double col = share[i] * CONTENT_W;
		PangoLayout *l = layout_new(r, SIZE_SMALL, 1, 0, col);
		pango_layout_set_alignment(l, PANGO_ALIGN_CENTER);
		pango_layout_set_text(l, heads[i], -1);
		render_set_rgb(r->cr, r->st->head_text, 1);
		cairo_move_to(r->cr, x, top + 3);
		pango_cairo_show_layout(r->cr, l);
		g_object_unref(l);
		l = layout_new(r, SIZE_H2, 1, 0, col);
		pango_layout_set_alignment(l, PANGO_ALIGN_CENTER);
		pango_layout_set_text(l, v[i], -1);
		render_set_rgb(r->cr, r->st->ink, 1);
		cairo_move_to(r->cr, x, top + head_h + inset - 1);
		pango_cairo_show_layout(r->cr, l);
		g_object_unref(l);
		x += col;
	}
	r->y = top + head_h + value_h + 8;
}

/* A date or time in local time (fmt as g_date_time_format()), NULL if
 * unknown. g_free(). */
static char *local_time(int64_t t, const char *fmt)
{
	if(t <= 0) return NULL;
	GDateTime *dt = g_date_time_new_from_unix_local(t);
	if(!dt) return NULL;
	char *s = g_date_time_format(dt, fmt);
	g_date_time_unref(dt);
	return s;
}

/* When it was taken (local time), if the file knows it, and the position */
static void measurement_line(struct report *r, const struct snapshot *s)
{
	char *when = local_time(s->wall_time, "%Y-%m-%d %H:%M:%S");
	char *from = s->saved_state ? local_time(s->run_start, "%Y-%m-%d %H:%M:%S") : NULL;
	GString *line = g_string_new(NULL);
	if(from && when)
		/* TRANSLATORS: PDF report: when a run started and ended (date and local time) */
		g_string_append_printf(line, _("From %s to %s"), from, when);
	else if(when)
		/* TRANSLATORS: PDF report: when a snapshot was taken (date and local time) */
		g_string_append_printf(line, _("Taken: %s"), when);
	if(watch_position_code(s->position)) {
		if(line->len) g_string_append(line, " \xC2\xB7 ");
		/* TRANSLATORS: PDF report: the watch position of a snapshot */
		g_string_append_printf(line, _("Position: %s"), watch_position_label(s->position));
	}
	if(line->len) muted(r, line->str, 0, 2);
	g_string_free(line, TRUE);
	g_free(from);
	g_free(when);
}

static double value_or(double value, double fallback)
{
	return value > 0 ? value : fallback;
}

/* Paperstrip on the left and waveforms on the right, as on screen */
static void measurement_graphs(struct report *r, const struct report_measurement *m)
{
	const struct snapshot *s = m->snapshot;
	const double block = MEASUREMENT_HEIGHT;
	ensure(r, block);
	const double strip_w = 190, gap = 14;
	const double wave_x = MARGIN_X + strip_w + gap, wave_w = CONTENT_W - strip_w - gap;
	const double legend_h = 16, wave_gap = 8;
	const double wave_h = (block - legend_h - 2 * wave_gap) / 3;

	// No rate guide in the report: it is an aid for the live display
	struct paperstrip_options po = {.tick_seconds = value_or(r->d->paperstrip_tick_seconds, 10),
		.window_seconds = value_or(r->d->paperstrip_window_seconds, 60),
		.guide_rate = NAN,
		.now = s->timestamp,
		.font = SIZE_GRAPH,
		.legend = 1};
	cairo_save(r->cr);
	cairo_translate(r->cr, MARGIN_X, r->y);
	if(!r->count_only) render_paperstrip(r->cr, strip_w, block, s, &po, r->th);
	cairo_restore(r->cr);

	static const int kinds[3] = {WAVEFORM_TIC, WAVEFORM_TOC, WAVEFORM_PERIOD};
	for(int k = 0; k < 3; k++) {
		struct waveform_options wo = {
			.kind = kinds[k], .negative_span = m->negative_span, .font = SIZE_GRAPH};
		cairo_save(r->cr);
		cairo_translate(r->cr, wave_x, r->y + k * (wave_h + wave_gap));
		if(!r->count_only) render_waveform(r->cr, wave_w, wave_h, s, &wo, r->th);
		cairo_restore(r->cr);
	}
	render_waveform_legend(r->cr, r->th, wave_x, r->y + block - 4, wave_w, SIZE_GRAPH);
	r->y += block + 12;
}

/* One diagnosis on its own page: its own notes, readings and graphs */
static void report_measurement(struct report *r, const struct report_measurement *m,
	const char *subtitle, const char *notes, int own_page)
{
	const struct snapshot *s = m->snapshot;
	if(own_page && !r->blank) new_page(r);
	heading(r, m->title ? m->title : _("Snapshot"), own_page ? SIZE_H1 : SIZE_H2, 10,
		own_page ? 0 : 80);
	measurement_line(r, s);
	if(subtitle) muted(r, subtitle, 0, 2);
	r->y += 4;
	// The notes first, as for a run: they say what was being measured
	if(text_set(notes)) {
		heading(r, _("Notes"), SIZE_H2, 4, 2 * SIZE_BODY);
		markdown(r, notes);
		r->y += 4;
	}
	results_table(r, s);
	if(s->is_old) /* TRANSLATORS: PDF report, under the readings of a snapshot */
		muted(r,
			_("The reading was not current when this was taken: there was no valid signal."),
			1, 6);
	measurement_graphs(r, m);
}

/* ---- Runs ---- */

/* "2026-11-25 10:02–12:30", with both dates if it ended another day; NULL
 * if neither end is known. g_free(). */
static char *run_interval(const struct report_run *run)
{
	char *from_day = local_time(run->start, "%Y-%m-%d");
	char *to_day = local_time(run->end, "%Y-%m-%d");
	int same_day = from_day && to_day && !strcmp(from_day, to_day);
	char *from = local_time(run->start, "%Y-%m-%d %H:%M");
	char *to = local_time(run->end, same_day ? "%H:%M" : "%Y-%m-%d %H:%M");
	char *s = NULL;
	if(from && to)
		s = g_strdup_printf(same_day ? "%s\xE2\x80\x93%s" : "%s \xE2\x80\x93 %s", from, to);
	else if(from || to)
		s = g_strdup(from ? from : to);
	g_free(from_day);
	g_free(to_day);
	g_free(from);
	g_free(to);
	return s;
}

/* How long it lasted in seconds, -1 if unknown */
static double run_duration(const struct report_run *run)
{
	if(run->trend) return trend_elapsed(run->trend);
	if(run->start > 0 && run->end >= run->start) return (double)(run->end - run->start);
	return -1;
}

/* "Run 2", "Run 2 name", or "Run 3 (in progress)". g_free(). */
static char *run_name(const struct report_run *run)
{
	/* The same texts as the tabs and the notes panel */
	char *name =
		run->number > 0 ? g_strdup_printf(_("Run %d"), run->number) : g_strdup(_("Run"));
	if(text_set(run->name)) {
		char *t = g_strdup_printf("%s %s", name, run->name);
		g_free(name);
		name = t;
	}
	if(!run->in_progress) return name;
	char *s = g_strdup_printf(_("%s (in progress)"), name);
	g_free(name);
	return s;
}

/* Tables as in the manual: a navy head row with white bold text, thin grey
 * borders. Cells wrap; a table that goes on to another page repeats its head. */
#define TABLE_PAD 3

static PangoLayout *cell_layout(struct report *r, const char *text, double w, int head)
{
	double size = head && r->head_size > 0 ? r->head_size : SIZE_SMALL;
	PangoLayout *l = layout_new(r, size, head, 0, w - 2 * TABLE_PAD);
	// Smaller heads may reach into the padding rather than break a word ("Änderung")
	if(head && r->head_size > 0) pango_layout_set_wrap(l, PANGO_WRAP_WORD);
	pango_layout_set_alignment(l, PANGO_ALIGN_CENTER);
	pango_layout_set_text(l, text ? text : "", -1);
	return l;
}

static double row_height(
	struct report *r, int cols, const double *w, const char *const *text, int head)
{
	double h = 0;
	for(int c = 0; c < cols; c++) {
		PangoLayout *l = cell_layout(r, text[c], w[c], head);
		int lh;
		pango_layout_get_size(l, NULL, &lh);
		h = fmax(h, lh / (double)PANGO_SCALE);
		g_object_unref(l);
	}
	return h + 2 * TABLE_PAD;
}

enum row_kind {
	ROW_BODY,
	ROW_HEAD,
	ROW_SUB // a row under another one (the snapshots of a run), on a pale background
};

static void draw_row(struct report *r, int cols, const double *w, const char *const *text,
	enum row_kind kind, double h)
{
	const int head = kind == ROW_HEAD;
	const double top = r->y;
	double total = 0;
	for(int c = 0; c < cols; c++)
		total += w[c];
	if(kind != ROW_BODY) {
		render_set_rgb(r->cr, head ? r->st->head_fill : r->st->panel, 1);
		cairo_rectangle(r->cr, MARGIN_X, top, total, h);
		cairo_fill(r->cr);
	}
	cairo_set_line_width(r->cr, .35);
	render_set_rgb(r->cr, r->st->line, 1);
	cairo_rectangle(r->cr, MARGIN_X, top, total, h);
	double x = MARGIN_X;
	for(int c = 0; c + 1 < cols; c++) {
		x += w[c];
		cairo_move_to(r->cr, x, top);
		cairo_line_to(r->cr, x, top + h);
	}
	cairo_stroke(r->cr);
	x = MARGIN_X;
	for(int c = 0; c < cols; c++) {
		PangoLayout *l = cell_layout(r, text[c], w[c], head);
		int lh;
		pango_layout_get_size(l, NULL, &lh);
		render_set_rgb(r->cr, head ? r->st->head_text : r->st->ink, 1);
		cairo_move_to(r->cr, x + TABLE_PAD, top + (h - lh / (double)PANGO_SCALE) / 2);
		pango_cairo_show_layout(r->cr, l);
		g_object_unref(l);
		x += w[c];
	}
	r->y = top + h;
}

/* A table: rows x cols texts, row after row; sub (NULL: none) marks the rows
 * that belong to the row above them */
struct table {
	int cols;
	const double *w;
	const char *const *heads;
	char *const *cells;
	const int *sub;
	int rows;
};

static void draw_table(struct report *r, const struct table *t)
{
	const int cols = t->cols;
	const char *const *cells = (const char *const *)t->cells;
	double head_h = row_height(r, cols, t->w, t->heads, 1);
	double first = t->rows ? row_height(r, cols, t->w, cells, 0) : 0;
	ensure(r, head_h + first);
	draw_row(r, cols, t->w, t->heads, ROW_HEAD, head_h);
	for(int i = 0; i < t->rows; i++) {
		const char *const *row = cells + (size_t)i * cols;
		double h = row_height(r, cols, t->w, row, 0);
		if(r->y + h > BODY_BOTTOM) {
			new_page(r);
			r->blank = 0;
			draw_row(r, cols, t->w, t->heads, ROW_HEAD, head_h);
		}
		draw_row(r, cols, t->w, row, t->sub && t->sub[i] ? ROW_SUB : ROW_BODY, h);
	}
	r->y += 8;
}

/* The widths of the columns, from their shares of the width of the page */
static void column_widths(double *w, const double *share, int cols)
{
	for(int c = 0; c < cols; c++)
		w[c] = share[c] * CONTENT_W;
}

/* A cell without a value */
#define NO_VALUE "\xE2\x80\x94"

enum {
	RUN_COLS = 8
};

/* The run in progress is marked as on its tab */
static char *run_number_cell(const struct report_run *run)
{
	if(run->number <= 0) return g_strdup(NO_VALUE);
	return g_strdup_printf(run->in_progress ? "%d \xE2\x97\x8F" : "%d", run->number);
}

/* The name given to the run, above its period */
static char *run_period_cell(const struct report_run *run)
{
	char *interval = run_interval(run);
	if(!interval) interval = g_strdup(NO_VALUE);
	if(!text_set(run->name)) return interval;
	char *cell = g_strdup_printf("%s\n%s", run->name, interval);
	g_free(interval);
	return cell;
}

static char *duration_cell(double seconds)
{
	if(seconds < 0) return g_strdup(NO_VALUE);
	char text[32];
	format_duration(text, sizeof(text), seconds);
	return g_strdup(text);
}

/* The positions measured in a run */
static char *positions_cell(const struct trend *t)
{
	GString *pos = g_string_new(NULL);
	for(int p = POS_NONE + 1; t && p < POS_COUNT; p++)
		if(t->pos_rate[p].n > 0) {
			if(pos->len) g_string_append_c(pos, ' ');
			g_string_append(pos, watch_position_code(p));
		}
	if(!pos->len) g_string_append(pos, NO_VALUE);
	return g_string_free(pos, FALSE);
}

static void run_cells(char **c, const struct report_run *run)
{
	const struct trend *t = run->trend;
	c[0] = run_number_cell(run);
	c[1] = run_period_cell(run);
	c[2] = duration_cell(run_duration(run));
	c[3] = positions_cell(t);
	c[4] = t && t->rate.n ? g_strdup_printf("%+.1f s/d", trend_stats_mean(&t->rate))
			      : g_strdup(NO_VALUE);
	c[5] = t && t->amp.n ? g_strdup_printf("%.0f\xC2\xB0", trend_stats_mean(&t->amp))
			     : g_strdup(NO_VALUE);
	c[6] = t && t->be.n ? g_strdup_printf("%.2f ms", trend_stats_mean(&t->be))
			    : g_strdup(NO_VALUE);
	c[7] = g_strdup_printf("%d", run->snapshots_taken);
}

/* The position of a snapshot of a run, when it was taken and its readings */
static void run_snapshot_cells(char **c, const struct report_measurement *m)
{
	const struct snapshot *s = m->snapshot;
	const char *position = watch_position_code(s->position);
	c[0] = s->run > 0 && s->snap > 0 ? g_strdup_printf("%d.%d", s->run, s->snap)
					 : g_strdup(m->title ? m->title : NO_VALUE);
	c[1] = local_time(s->wall_time, "%Y-%m-%d %H:%M:%S");
	if(!c[1]) c[1] = g_strdup(NO_VALUE);
	c[2] = g_strdup("");
	c[3] = g_strdup(position ? position : NO_VALUE);
	c[4] = g_strdup_printf("%+.1f s/d", s->rate);
	c[5] = !s->rate_only && s->amp > 0 ? g_strdup_printf("%.0f\xC2\xB0", s->amp)
					   : g_strdup(NO_VALUE);
	c[6] = !s->rate_only ? g_strdup_printf("%.2f ms", s->be) : g_strdup(NO_VALUE);
	c[7] = g_strdup("");
}

/* A row for each run, followed by a row for each of its snapshots in the
 * report. Returns the rows: snapshots without a measurement are not listed. */
static int runs_summary_rows(const struct report_data *d, char **cells, int *sub)
{
	int row = 0;
	for(int i = 0; i < d->run_count; i++) {
		const struct report_run *run = &d->runs[i];
		run_cells(cells + (size_t)row++ * RUN_COLS, run);
		for(int k = 0; k < run->snapshot_count; k++) {
			if(!run->snapshots[k].snapshot) continue;
			sub[row] = 1;
			run_snapshot_cells(cells + (size_t)row++ * RUN_COLS, &run->snapshots[k]);
		}
	}
	return row;
}

/* First page: a line per run, with the means of its Trend, and under it a
 * line per snapshot of it in the report */
static void runs_summary(struct report *r)
{
	const struct report_data *d = r->d;
	/* TRANSLATORS: PDF report: heading of the table of the runs on the first page */
	heading(r, _("Runs"), SIZE_H2, 10, 50);
	static const double share[RUN_COLS] = {.11, .22, .11, .13, .12, .10, .10, .11};
	double w[RUN_COLS];
	column_widths(w, share, RUN_COLS);
	const char *heads[RUN_COLS] = {
		/* TRANSLATORS: PDF report, heads of the table of the runs. Short */
		_("Run"), _("Period"), _("Duration"), _("Positions"), _("Mean rate"),
		_("Mean amp."), _("Mean B.E."), _("Snapshots")};
	int max_rows = 0, any_in_progress = 0;
	for(int i = 0; i < d->run_count; i++) {
		max_rows += 1 + d->runs[i].snapshot_count;
		any_in_progress |= d->runs[i].in_progress;
	}
	char **cells = g_new0(char *, (size_t)max_rows *RUN_COLS + 1);
	int *sub = g_new0(int, max_rows + 1);
	const struct table t = {.cols = RUN_COLS,
		.w = w,
		.heads = heads,
		.cells = cells,
		.sub = sub,
		.rows = runs_summary_rows(d, cells, sub)};
	draw_table(r, &t);
	g_free(sub);
	g_strfreev(cells);
	if(any_in_progress) {
		/* TRANSLATORS: PDF report, under the table of the runs, after a dot
		 * that marks a run in the table */
		char *note = g_strdup_printf("\xE2\x97\x8F %s",
			_("The run being recorded when the report was exported."));
		muted(r, note, 1, 4);
		g_free(note);
	}
}

/* The readings of each position, "not set" last */
static void positional_positions(struct report *r, const struct positional_eval *e)
{
	enum {
		COLS = 7
	};
	static const double share[COLS] = {.21, .09, .205, .06, .155, .10, .18};
	double w[COLS];
	column_widths(w, share, COLS);
	const char *heads[COLS] = {_("Position"), _("Time"), _("Rate (s/d)"), "\xCF\x83",
		_("Ampl. (\xC2\xB0)"), _("B.E. (ms)"), ""};
	char **cells = g_new0(char *, (size_t)POS_COUNT *COLS + 1);
	int rows = 0;
	for(int p = POS_NONE + 1; p <= POS_COUNT; p++) {
		int pos = p == POS_COUNT ? POS_NONE : p;
		const struct positional_position *x = &e->pos[pos];
		if(!x->readings) continue;
		char **c = cells + (size_t)rows++ * COLS;
		char text[64];
		c[0] = g_strdup(positional_position_name(pos));
		format_duration(text, sizeof(text), x->seconds);
		c[1] = g_strdup(text);
		c[2] = g_strdup_printf("%+.1f", x->rate);
		c[3] = g_strdup_printf("%.1f", x->rate_sd);
		positional_amp_text(x, text, sizeof(text));
		c[4] = g_strdup(text);
		c[5] = g_strdup_printf("%.2f", x->be);
		positional_position_note(e, pos, text, sizeof(text));
		c[6] = g_strdup(text);
	}
	const struct table t = {.cols = COLS, .w = w, .heads = heads, .cells = cells, .rows = rows};
	draw_table(r, &t);
	g_strfreev(cells);
}

static void positional_criteria(struct report *r, const struct positional_eval *e)
{
	enum {
		COLS = 4
	};
	static const double share[COLS] = {.40, .17, .17, .26};
	double w[COLS];
	column_widths(w, share, COLS);
	const char *heads[COLS] = {_("Criterion"), _("Value"), _("Limit"), _("Result")};
	char **cells = g_new0(char *, (size_t)POSITIONAL_CRITERIA *COLS + 1);
	for(int k = 0; k < POSITIONAL_CRITERIA; k++) {
		const struct positional_criterion_value *v = &e->criteria[k];
		char **c = cells + (size_t)k * COLS;
		char limit[48];
		positional_limit_text(v, limit, sizeof(limit));
		c[0] = g_strdup(positional_criterion_name(k));
		c[1] = v->available ? g_strdup_printf("%+.1f s/d", v->value) : g_strdup(NO_VALUE);
		c[2] = g_strdup(limit);
		c[3] = g_strdup(positional_result_text(e, k));
	}
	/* TRANSLATORS: positional evaluation: heading of the table of COSC criteria */
	muted(r, _("COSC criteria (ISO 3159, movements over 20 mm)"), 0, 3);
	const struct table t = {.cols = COLS,
		.w = w,
		.heads = heads,
		.cells = cells,
		.rows = POSITIONAL_CRITERIA};
	draw_table(r, &t);
	g_strfreev(cells);
}

/* The indicators the standard does not limit, in a line */
static void positional_indicators(struct report *r, const struct positional_eval *e)
{
	GString *other = g_string_new(NULL);
	if(e->amp_drop_available)
		g_string_append_printf(other, "%s: %.0f\xC2\xB0",
			_("Amplitude drop, horizontal to vertical"), e->amp_drop);
	if(e->be_max_available)
		g_string_append_printf(other, "%s%s: %.2f ms", other->len ? " \xC2\xB7 " : "",
			_("Largest beat error of the positions"), e->be_max);
	if(other->len) muted(r, other->str, 0, 6);
	g_string_free(other, TRUE);
}

/* First page (TG-43): the positional evaluation of each run whose Trend has two or
 * more positions measured long enough, as in Tools > Positional evaluation */
static void positional_summary(struct report *r)
{
	const struct report_data *d = r->d;
	int any = 0;
	for(int i = 0; i < d->run_count; i++) {
		struct positional_eval e;
		if(!d->runs[i].trend || !positional_evaluate(d->runs[i].trend, &e) || !e.multi)
			continue;
		if(!any)
			/* TRANSLATORS: PDF report: heading of the positional evaluation on the first page */
			heading(r, _("Positional evaluation"), SIZE_H2, 10, 80);
		any = 1;
		char *name = run_name(&d->runs[i]);
		heading(r, name, SIZE_H3, 6, 60);
		g_free(name);
		positional_positions(r, &e);
		positional_criteria(r, &e);
		positional_indicators(r, &e);
	}
	if(any) muted(r, positional_disclaimer(), 1, 6);
}

/* First page: two runs side by side, before and after. Under each quantity, a
 * column for each run and one for the change; the rate has one more,
 * how much closer to 0 it came (from +10 to −3 s/d: a change of −13, 7 closer).
 * What got better or worse is marked with a triangle (the report may be printed
 * in grey): on the change, and for the rate on how much closer to 0. The time
 * measured in each position is left to the positional evaluation, above: the
 * page has no room for it. */
enum {
	CMP_COLS = 11, // the row, the rate in four, two quantities in three
	CMP_RATE = 1,
	CMP_AMP = 5,
	CMP_BE = 8
};

static const char *direction_mark(int quantity, const struct compare_value *v)
{
	int d = compare_direction(quantity, v);
	return d > 0 ? " \xE2\x96\xB2" : d < 0 ? " \xE2\x96\xBC"
					       : "";
}

/* Before, after and the change; for a rate, also how much closer to 0 */
static void comparison_value(char **c, int quantity, const struct compare_value *v)
{
	char before[24], after[24], change[24];
	compare_cells(quantity, v, before, after, change, sizeof(before));
	c[0] = g_strdup(before);
	c[1] = g_strdup(after);
	if(quantity != COMPARE_RATE && quantity != COMPARE_SPREAD) {
		c[2] = g_strdup_printf("%s%s", change, direction_mark(quantity, v));
		return;
	}
	char closer[24];
	compare_toward_zero(v, closer, sizeof(closer));
	c[2] = g_strdup(change);
	c[3] = g_strdup_printf("%s%s", closer, direction_mark(quantity, v));
}

static void comparison_cells(char **c, const char *label, const struct compare_row *row)
{
	c[0] = g_strdup(label);
	comparison_value(c + CMP_RATE, COMPARE_RATE, &row->rate);
	comparison_value(c + CMP_AMP, COMPARE_AMP, &row->amp);
	comparison_value(c + CMP_BE, COMPARE_BE, &row->be);
}

/* A row with only the rate (the mean of the positions, their largest difference) */
static void comparison_rate_cells(char **c, const char *label, int quantity, const struct compare_value *v)
{
	c[0] = g_strdup(label);
	comparison_value(c + CMP_RATE, quantity, v);
	for(int k = 1; k < CMP_COLS; k++)
		if(!c[k]) c[k] = g_strdup("");
}

/* The quantities over their columns, above the heads of the table */
static void comparison_groups(struct report *r, const double *w, const char *first)
{
	const double gw[4] = {w[0], w[1] + w[2] + w[3] + w[4], w[5] + w[6] + w[7], w[8] + w[9] + w[10]};
	const char *groups[4] = {
		first, _("Rate (s/d)"), _("Amplitude (\xC2\xB0)"), _("Beat error (ms)")};
	double h = row_height(r, 4, gw, groups, 1);
	ensure(r, 2 * h + 20);
	draw_row(r, 4, gw, groups, ROW_HEAD, h);
}

/* A table of the comparison: the groups, the heads and the rows */
static void comparison_table(struct report *r, const char *first, char **cells, int rows)
{
	double w[CMP_COLS];
	w[0] = .14 * CONTENT_W;
	for(int k = 1; k < CMP_COLS; k++)
		w[k] = (1 - .14) / 10 * CONTENT_W;
	/* TRANSLATORS: PDF report, comparison: heads under each quantity: the first run,
	 * the second one, the change from the first to the second and, for the rate, how
	 * much closer to 0 it came. Short */
	const char *before = _("Before"), *after = _("After"), *change = _("Change"),
		   *closer = _("Closer to 0");
	const char *heads[CMP_COLS] = {
		"", before, after, change, closer, before, after, change, before, after, change};
	// Ten narrow columns: their heads a little smaller, and not cut inside a word
	r->head_size = SIZE_SMALL - 1;
	comparison_groups(r, w, first);
	const struct table t = {
		.cols = CMP_COLS, .w = w, .heads = heads, .cells = cells, .rows = rows};
	draw_table(r, &t);
	r->head_size = 0;
}

static void comparison_summary(struct report *r)
{
	const struct report_comparison *cmp = r->d->comparison;
	struct run_comparison c;
	if(!cmp || !compare_runs(cmp->before_trend, cmp->after_trend, &c)) return;
	gchar *title = g_strdup_printf(
		/* TRANSLATORS: PDF report: heading of the comparison of two runs; "Run 1 → Run 2" */
		_("Comparison: %s \xE2\x86\x92 %s"), cmp->before, cmp->after);
	// Its tables together, on the next page if they do not fit: about 20 pt a row
	int lines = (c.named_positions ? c.position_count + 2 : 0) + 5;
	heading(r, title, SIZE_H2, 10, lines * 20 + 30);
	g_free(title);
	if(c.named_positions) {
		char **cells = g_new0(char *, (size_t)POS_COUNT *CMP_COLS + 1);
		for(int i = 0; i < c.position_count; i++)
			comparison_cells(cells + (size_t)i * CMP_COLS,
				positional_position_name(c.positions[i].position), &c.positions[i]);
		comparison_table(r, _("Position"), cells, c.position_count);
		g_strfreev(cells);
	}
	char **cells = g_new0(char *, 3 * CMP_COLS + 1);
	int rows = 0;
	comparison_cells(cells, _("All the readings"), &c.whole);
	rows++;
	const struct compare_value *extra[2] = {&c.mean_of_positions, &c.largest_difference};
	const char *labels[2] = {_("Mean of the positions"), _("Largest difference between positions")};
	const int q[2] = {COMPARE_RATE, COMPARE_SPREAD};
	for(int k = 0; k < 2; k++)
		if(extra[k]->before_ok || extra[k]->after_ok)
			comparison_rate_cells(cells + (size_t)rows++ * CMP_COLS, labels[k], q[k], extra[k]);
	/* TRANSLATORS: Compare runs: heading of the table of the whole runs */
	comparison_table(r, _("Whole run"), cells, rows);
	g_strfreev(cells);
	muted(r,
		/* TRANSLATORS: PDF report: under the comparison of two runs */
		_("Change is after minus before; closer to 0 is how much the rate, or the "
		  "difference between positions, came nearer to 0: from +10 to \xE2\x88\x92"
		  "3 s/d, "
		  "a change of \xE2\x88\x92"
		  "13 and 7 closer to 0. \xE2\x96\xB2 better, "
		  "\xE2\x96\xBC worse: a rate closer to 0, a higher amplitude, a smaller beat error."),
		1, 6);
}

/* A run: from a new page, its heading, notes and Trends, then its final
 * state and its snapshots, each on its own page */
static void report_run(struct report *r, const struct report_run *run)
{
	if(!r->blank) new_page(r);
	char *name = run_name(run);
	char *interval = run_interval(run);
	double dur = run_duration(run);
	GString *title = g_string_new(name);
	if(interval) g_string_append_printf(title, " \xC2\xB7 %s", interval);
	if(dur >= 0) {
		char text[32];
		format_duration(text, sizeof(text), dur);
		g_string_append_printf(title, " (%s)", text);
	}
	heading(r, title->str, SIZE_H1, 0, 0);
	g_string_free(title, TRUE);
	g_free(interval);
	g_free(name);

	// The run's notes are kept with its final state
	const char *notes = run->state.snapshot ? run->state.snapshot->notes : NULL;
	if(text_set(notes)) {
		heading(r, _("Notes"), SIZE_H2, 4, 2 * SIZE_BODY);
		markdown(r, notes);
	}
	if(run->show_trends) {
		if(run->trend)
			report_trends(r, run->trend);
		else {
			heading(r, _("Trends"), SIZE_H2, 10, 20);
			muted(r, _("No readings were recorded"), 1, 6);
		}
	}
	if(run->show_state && run->state.snapshot)
		report_measurement(r, &run->state,
			run->in_progress
				?
				/* TRANSLATORS: PDF report, under the heading of the final state of the run being recorded */
				_("The real-time tab when the report was exported; the run goes on.")
				:
				/* TRANSLATORS: PDF report, under the heading of the final state of a run */
				_("End of the run: the real-time tab when it was stopped, or when the session was saved."),
			NULL, 1);
	for(int k = 0; k < run->snapshot_count; k++) {
		const struct report_measurement *m = &run->snapshots[k];
		if(m->snapshot) report_measurement(r, m, NULL, m->snapshot->notes, 1);
	}
}

static int render_report(cairo_t *cr, const struct report_data *d, int total_pages, int count_only)
{
	struct report r = {.cr = cr,
		.count_only = count_only,
		.d = d,
		.th = render_theme_get(d->theme),
		.st = d->theme == RENDER_DOC_MONO ? &style_mono : &style_colour,
		.y = MARGIN_TOP,
		.page = 1,
		.pages = total_pages,
		.blank = 1};
	// The text drawn by the graphs (Cairo's simple text) in the same family
	fonts_setup();
	graph_font_set(cr);
	header(&r);
	report_header(&r);
	if(d->summary && d->run_count) runs_summary(&r);
	if(d->positional) positional_summary(&r);
	comparison_summary(&r);
	for(int i = 0; i < d->run_count; i++)
		if(d->runs[i].show_pages) report_run(&r, &d->runs[i]);
	if(d->current.snapshot)
		/* TRANSLATORS: PDF report, under the heading of the current state */
		report_measurement(&r, &d->current,
			_("The real-time tab, frozen when the report was exported."), NULL, 1);
	int first = 1;
	for(int i = 0; i < d->other_count; i++) {
		const struct report_measurement *m = &d->others[i];
		if(!m->snapshot) continue;
		if(first) {
			if(!r.blank) new_page(&r);
			/* TRANSLATORS: PDF report: heading of the snapshots of older
			 * files, which do not say in which run they were taken */
			heading(&r, _("Other snapshots"), SIZE_H1, 0, 0);
			muted(&r,
				_("Snapshots of files written before runs: it is not known in which run they were taken."),
				1, 4);
		}
		report_measurement(&r, m, NULL, m->snapshot->notes, !first);
		first = 0;
	}
	footer(&r);
	cairo_show_page(cr);
	return r.page;
}

int report_render(cairo_t *cr, const struct report_data *d, int total_pages)
{
	return render_report(cr, d, total_pages, 0);
}

static void measurement_free(struct report_measurement *m)
{
	if(m->snapshot) snapshot_destroy(m->snapshot);
	g_free(m->title);
	m->snapshot = NULL;
	m->title = NULL;
}

void report_data_free(struct report_data *d)
{
	project_metadata_free(&d->project);
	g_free(d->date);
	for(int i = 0; i < d->run_count; i++) {
		struct report_run *run = &d->runs[i];
		g_free(run->name);
		trend_free(run->trend);
		measurement_free(&run->state);
		for(int k = 0; k < run->snapshot_count; k++)
			measurement_free(&run->snapshots[k]);
		g_free(run->snapshots);
	}
	g_free(d->runs);
	measurement_free(&d->current);
	for(int i = 0; i < d->other_count; i++)
		measurement_free(&d->others[i]);
	g_free(d->others);
	if(d->logo) g_object_unref(d->logo);
	report_letterhead_clear(&d->letterhead);
	if(d->comparison) {
		g_free(d->comparison->before);
		g_free(d->comparison->after);
		trend_free(d->comparison->before_trend);
		trend_free(d->comparison->after_trend);
		g_free(d->comparison);
	}
	memset(d, 0, sizeof(*d));
}

/* ---- Writing ---- */

#ifdef CAIRO_HAS_PDF_SURFACE
static cairo_status_t write_to_file(void *closure, const unsigned char *data, unsigned int length)
{
	return fwrite(data, 1, length, closure) == length ? CAIRO_STATUS_SUCCESS
							  : CAIRO_STATUS_WRITE_ERROR;
}

static cairo_status_t discard(void *closure, const unsigned char *data, unsigned int length)
{
	UNUSED(closure);
	UNUSED(data);
	UNUSED(length);
	return CAIRO_STATUS_SUCCESS;
}

/* One complete PDF to the stream; 0 if Cairo reports no error. Only counted:
 * without the graphs, which do not change where the pages break. */
static int render_pdf(cairo_write_func_t out, void *closure, const struct report_data *d,
	int total_pages, int *pages, int count_only)
{
	cairo_surface_t *s = cairo_pdf_surface_create_for_stream(out, closure, PAGE_W, PAGE_H);
	if(cairo_surface_status(s) != CAIRO_STATUS_SUCCESS) {
		cairo_surface_destroy(s);
		return 1;
	}
#if CAIRO_VERSION >= CAIRO_VERSION_ENCODE(1, 16, 0)
	const char *title = report_title(d);
	cairo_pdf_surface_set_metadata(s, CAIRO_PDF_METADATA_TITLE, title);
	cairo_pdf_surface_set_metadata(s, CAIRO_PDF_METADATA_CREATOR, PROGRAM_NAME " " VERSION);
#endif
	cairo_t *cr = cairo_create(s);
	int n = render_report(cr, d, total_pages, count_only);
	int failed = cairo_status(cr) != CAIRO_STATUS_SUCCESS;
	cairo_destroy(cr);
	cairo_surface_finish(s);
	if(cairo_surface_status(s) != CAIRO_STATUS_SUCCESS) failed = 1;
	cairo_surface_destroy(s);
	if(pages) *pages = n;
	return failed;
}

/* Two passes: the first counts the pages for "page N of M" */
static int pdf_writer(FILE *f, void *data)
{
	const struct report_data *d = data;
	int pages = 0;
	if(render_pdf(discard, NULL, d, 0, &pages, 1)) return 1;
	return render_pdf(write_to_file, f, d, pages, NULL, 0);
}
#endif

int report_count_pages(const struct report_data *d)
{
	int n = 0;
#ifdef CAIRO_HAS_PDF_SURFACE
	// As the first pass of the export, so that the text breaks the same way
	if(!render_pdf(discard, NULL, d, 0, &n, 1)) return n;
#endif
	cairo_surface_t *s = cairo_recording_surface_create(CAIRO_CONTENT_COLOR_ALPHA, NULL);
	cairo_t *cr = cairo_create(s);
	n = render_report(cr, d, 0, 1);
	cairo_destroy(cr);
	cairo_surface_destroy(s);
	return n;
}

int report_write_pdf(const char *path, const struct report_data *d)
{
#ifdef CAIRO_HAS_PDF_SURFACE
	return session_write_file_safely(path, pdf_writer, (void *)d) ? REPORT_ERROR_WRITE : 0;
#else
	UNUSED(path);
	UNUSED(d);
	return REPORT_ERROR_NO_PDF;
#endif
}
