/*
    tg-expert
    Copyright (C) 2026 jefebus

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 2 as
    published by the Free Software Foundation.
*/

/* Tools > Positional evaluation (TG-43): a window, beside the main one, with
 * the positional evaluation (positional.c) of the Trend of the selected tab,
 * shown again when the Trend gets a reading or another tab is selected. */

#include "tg.h"

#define COLOR_PASS "#2e7d32"
#define COLOR_FAIL "#c62828"
#define COLOR_DIM "#888888"

/* A label in the grid; markup is Pango markup */
static void cell(GtkWidget *grid, int col, int row, float xalign, const char *markup)
{
	GtkWidget *l = gtk_label_new(NULL);
	gtk_label_set_markup(GTK_LABEL(l), markup);
	gtk_label_set_xalign(GTK_LABEL(l), xalign);
	gtk_grid_attach(GTK_GRID(grid), l, col, row, 1, 1);
}

static void cellf(GtkWidget *grid, int col, int row, float xalign, const char *format, ...)
{
	va_list args;
	va_start(args, format);
	char *text = g_markup_vprintf_escaped(format, args);
	va_end(args);
	cell(grid, col, row, xalign, text);
	g_free(text);
}

static GtkWidget *text_label(const char *markup)
{
	GtkWidget *l = gtk_label_new(NULL);
	gtk_label_set_markup(GTK_LABEL(l), markup);
	gtk_label_set_xalign(GTK_LABEL(l), 0);
	gtk_label_set_line_wrap(GTK_LABEL(l), TRUE);
	gtk_label_set_max_width_chars(GTK_LABEL(l), 70);
	return l;
}

static void add_text(GtkWidget *box, const char *format, ...)
{
	va_list args;
	va_start(args, format);
	char *text = g_markup_vprintf_escaped(format, args);
	va_end(args);
	gtk_box_pack_start(GTK_BOX(box), text_label(text), FALSE, FALSE, 0);
	g_free(text);
}

static GtkWidget *new_grid(void)
{
	GtkWidget *grid = gtk_grid_new();
	gtk_grid_set_column_spacing(GTK_GRID(grid), 14);
	gtk_grid_set_row_spacing(GTK_GRID(grid), 3);
	return grid;
}

static void build_positions(GtkWidget *box, const struct positional_eval *e)
{
	GtkWidget *grid = new_grid();
	int row = 0;
	const char *heads[] = {_("Position"), _("Time"), _("Rate (s/d)"), "\xCF\x83",
		_("Ampl. (\xC2\xB0)"), _("B.E. (ms)"), ""};
	for(int i = 0; i < 7; i++)
		cellf(grid, i, row, i == 0 || i == 6 ? 0 : 1, "<b>%s</b>", heads[i]);
	row++;
	for(int p = POS_NONE + 1; p <= POS_COUNT; p++) {
		int pos = p == POS_COUNT ? POS_NONE : p; // "not set" last
		const struct positional_position *x = &e->pos[pos];
		if(!x->readings) continue;
		/* Counted in the evaluation, or the source of a single one */
		int counted = e->multi ? x->used : (e->source < 0 ? 1 : pos == e->source);
		const char *open = counted ? "" : "<span foreground=\"" COLOR_DIM "\">";
		const char *close = counted ? "" : "</span>";
		char d[32];
		format_duration(d, sizeof(d), x->seconds);
		char rate[32], sd[32], amp[48], be[32];
		snprintf(rate, sizeof(rate), "%+.1f", x->rate);
		snprintf(sd, sizeof(sd), "%.1f", x->rate_sd);
		positional_amp_text(x, amp, sizeof(amp));
		snprintf(be, sizeof(be), "%.2f", x->be);
		const char *values[] = {positional_position_name(pos), d, rate, sd, amp, be};
		for(int i = 0; i < 6; i++) {
			char *value = g_markup_escape_text(values[i], -1);
			char *markup = g_strconcat(open, value, close, NULL);
			cell(grid, i, row, i == 0 ? 0 : 1, markup);
			g_free(markup);
			g_free(value);
		}
		char note[160];
		positional_position_note(e, pos, note, sizeof(note));
		cellf(grid, 6, row, 0, "<span foreground=\"" COLOR_DIM "\">%s</span>", note);
		row++;
	}
	gtk_box_pack_start(GTK_BOX(box), grid, FALSE, FALSE, 0);
}

static void build_criteria(GtkWidget *box, const struct positional_eval *e)
{
	/* TRANSLATORS: positional evaluation: heading of the table of COSC criteria */
	add_text(box, "<b>%s</b>", _("COSC criteria (ISO 3159, movements over 20 mm)"));
	GtkWidget *grid = new_grid();
	const char *heads[] = {_("Criterion"), _("Value"), _("Limit"), _("Result")};
	for(int i = 0; i < 4; i++)
		cellf(grid, i, 0, i == 0 || i == 3 ? 0 : 1, "<b>%s</b>", heads[i]);
	for(int i = 0; i < POSITIONAL_CRITERIA; i++) {
		const struct positional_criterion_value *c = &e->criteria[i];
		cellf(grid, 0, i + 1, 0, "%s", positional_criterion_name(i));
		char limit[48];
		positional_limit_text(c, limit, sizeof(limit));
		if(c->available)
			cellf(grid, 1, i + 1, 1, "%+.1f s/d", c->value);
		else
			cell(grid, 1, i + 1, 1, "\xE2\x80\x94");
		cellf(grid, 2, i + 1, 1, "%s", limit);
		if(c->available)
			cellf(grid, 3, i + 1, 0, "<span foreground=\"%s\"><b>%s</b></span>",
				c->pass ? COLOR_PASS : COLOR_FAIL, positional_result_text(e, i));
		else
			cellf(grid, 3, i + 1, 0, "<span foreground=\"" COLOR_DIM "\">%s</span>",
				positional_result_text(e, i));
	}
	gtk_box_pack_start(GTK_BOX(box), grid, FALSE, FALSE, 0);

	if(e->multi && (e->amp_drop_available || e->be_max_available)) {
		/* TRANSLATORS: positional evaluation: indicators that the standard does not limit */
		add_text(box, "<b>%s</b>", _("Other indicators (not in the standard)"));
		GtkWidget *other = new_grid();
		int row = 0;
		if(e->amp_drop_available) {
			cellf(other, 0, row, 0, "%s", _("Amplitude drop, horizontal to vertical"));
			cellf(other, 1, row++, 1, "%.0f\xC2\xB0", e->amp_drop);
		}
		if(e->be_max_available) {
			cellf(other, 0, row, 0, "%s", _("Largest beat error of the positions"));
			cellf(other, 1, row++, 1, "%.2f ms", e->be_max);
		}
		gtk_box_pack_start(GTK_BOX(box), other, FALSE, FALSE, 0);
	}
}

static void build_warnings(GtkWidget *box, const struct positional_eval *e)
{
	char d[32];
	format_duration(d, sizeof(d), POSITIONAL_MIN_S);
	int short_count = 0, unsteady = 0;
	for(int p = POS_NONE + 1; p < POS_COUNT; p++) {
		short_count += e->pos[p].readings && e->pos[p].short_time;
		unsteady += e->pos[p].used && e->pos[p].unsteady;
	}
	if(!e->multi) {
		char m[32];
		format_duration(m, sizeof(m), e->seconds);
		if(e->seconds < POSITIONAL_MIN_S)
			add_text(box, _("Measured only %s: the result is not reliable."), m);
	} else if(e->horizontal < 2 || e->vertical < 3) {
		add_text(box,
			_("ISO 3159 measures both horizontal positions and three vertical ones; "
			  "%d horizontal and %d vertical are counted here."),
			e->horizontal, e->vertical);
	}
	if(short_count) add_text(box, _("Positions measured less than %s are not counted."), d);
	if(unsteady)
		add_text(box,
			_("The rate varies by more than %.0f s/d (\xCF\x83) in some positions: "
			  "their means are less reliable."),
			POSITIONAL_SD_WARN);
}

void positional_build_evaluation(GtkWidget *box, const struct positional_eval *e)
{
	build_positions(box, e);
	build_criteria(box, e);
	build_warnings(box, e);
}

static void build(struct main_window *w, GtkWidget *box)
{
	int kind;
	const char *name;
	const struct trend *t = interface_selected_trend(w, &kind, &name);
	w->positional_trend = t;
	w->positional_count = t ? t->count : -1;

	const char *what = kind == 0 ? _("Real-time tab") : kind == 1 ? _("Run")
								      : _("Snapshot");
	if(name && *name)
		add_text(box, "<big><b>%s: %s</b></big>", what, name);
	else
		add_text(box, "<big><b>%s</b></big>", what);

	struct positional_eval e;
	if(!t) {
		add_text(box, "%s",
			_("A snapshot has no Trend: select the real-time tab or a run."));
		return;
	}
	if(!positional_evaluate(t, &e)) {
		add_text(box, "%s",
			_("No readings yet: the Trend records one every 2 s while the signal "
			  "is good, outside the settling time."));
		return;
	}

	if(e.multi)
		add_text(box,
			_("%d positions counted (%d horizontal, %d vertical), each measured at "
			  "least %d min."),
			e.used, e.horizontal, e.vertical, POSITIONAL_MIN_S / 60);
	else if(e.source >= 0)
		add_text(box,
			_("One position counted, %s: only the average daily rate can be "
			  "evaluated. Measure more positions for the other criteria."),
			watch_position_label(e.source));
	else
		add_text(box, "%s",
			_("No watch position set: all the readings are evaluated, and only "
			  "the average daily rate. Set the position during the measurement for the other "
			  "criteria."));

	positional_build_evaluation(box, &e);
}

void positional_window_update(struct main_window *w, int force)
{
	if(!w->positional_window || !w->positional_box) return;
	const struct trend *t = interface_selected_trend(w, NULL, NULL);
	if(!force && t == w->positional_trend && (t ? t->count : -1) == w->positional_count) return;
	GtkWidget *box = w->positional_box;
	container_clear(GTK_CONTAINER(box));
	build(w, box);
	gtk_widget_show_all(box);
}

static void window_destroyed(GtkWidget *window, struct main_window *w)
{
	UNUSED(window);
	w->positional_window = NULL;
	w->positional_box = NULL;
	w->positional_trend = NULL;
}

void positional_window_open(struct main_window *w)
{
	if(w->positional_window) {
		gtk_window_present(GTK_WINDOW(w->positional_window));
		return;
	}
	GtkWidget *window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
	w->positional_window = window;
	/* TRANSLATORS: title of the window of Tools > Positional evaluation */
	gtk_window_set_title(GTK_WINDOW(window), _("Positional evaluation"));
	gtk_window_set_transient_for(GTK_WINDOW(window), GTK_WINDOW(w->window));
	gtk_window_set_destroy_with_parent(GTK_WINDOW(window), TRUE);
	gtk_window_set_type_hint(GTK_WINDOW(window), GDK_WINDOW_TYPE_HINT_UTILITY);
	gtk_window_set_skip_taskbar_hint(GTK_WINDOW(window), TRUE);
	gtk_window_set_position(GTK_WINDOW(window), GTK_WIN_POS_CENTER_ON_PARENT);
	g_signal_connect(window, "destroy", G_CALLBACK(window_destroyed), w);

	GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, TG_SPACE_MD);
	gtk_container_set_border_width(GTK_CONTAINER(outer), TG_SPACE_LG);
	gtk_container_add(GTK_CONTAINER(window), outer);

	w->positional_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	gtk_box_pack_start(GTK_BOX(outer), w->positional_box, TRUE, TRUE, 0);

	GtkWidget *note = tg_add_class(text_label(""), TG_CLASS_DIM);
	char *text = g_markup_printf_escaped("<small>%s</small>", positional_disclaimer());
	gtk_label_set_markup(GTK_LABEL(note), text);
	g_free(text);
	gtk_box_pack_start(GTK_BOX(outer), note, FALSE, FALSE, 0);

	GtkWidget *buttons = gtk_button_box_new(GTK_ORIENTATION_HORIZONTAL);
	gtk_button_box_set_layout(GTK_BUTTON_BOX(buttons), GTK_BUTTONBOX_END);
	GtkWidget *close = gtk_button_new_with_mnemonic(_("_Close"));
	g_signal_connect_swapped(close, "clicked", G_CALLBACK(gtk_widget_destroy), window);
	gtk_container_add(GTK_CONTAINER(buttons), close);
	gtk_box_pack_start(GTK_BOX(outer), buttons, FALSE, FALSE, 0);

	positional_window_update(w, 1);
	gtk_widget_show_all(window);
}
