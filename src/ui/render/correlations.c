/*
    tg-expert
    Copyright (C) 2026 jefebus

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 2 as
    published by the Free Software Foundation.
*/

/* The scatter plots are drawn by render_correlation(), which only takes data,
 * a size, options and a theme (TG-31), so that the PDF report uses the same
 * code as the screen. The GTK callbacks below only gather those from the
 * output panel. */

#include "tg.h"

/* Legend of the screen page (GTK labels): the colours of the screen theme
 * and the characters closest to the symbols drawn by render_position_symbol() */
struct correlation_legend {
	const char *hex;
	const char *symbol;
};

static const struct correlation_legend legend_styles[POS_COUNT] = {{"#a6a6a6", "◆"},
	{"#4da6ff", "●"}, {"#ff4fd1", "■"}, {"#fac205", "▲"}, {"#59d973", "▼"}, {"#b57dff", "+"},
	{"#ff7a40", "×"}};

struct correlation_plot {
	int valid, selected;
	double xmin, xmax, ymin, ymax;
	double left, top, width, height;
};

static int sample_position(const struct trend_sample *sample)
{
	return sample->position >= POS_NONE && sample->position < POS_COUNT ? sample->position
									    : POS_NONE;
}

static int has_amplitude(const struct trend_sample *sample)
{
	return isfinite(sample->amp) && sample->amp > 0;
}

static int has_beat_error(const struct trend_sample *sample)
{
	return isfinite(sample->be) && sample->be >= 0;
}

/* The point of a reading in a graph; 0 if it has none */
static int correlation_values(
	const struct trend_sample *sample, enum correlation_kind kind, double *x, double *y)
{
	if(sample->settling) return 0;
	switch(kind) {
	case CORRELATION_AMP_RATE:
		*x = sample->amp;
		*y = sample->rate;
		return has_amplitude(sample) && isfinite(sample->rate);
	case CORRELATION_BE_RATE:
		*x = sample->be;
		*y = sample->rate;
		return has_beat_error(sample) && isfinite(sample->rate);
	case CORRELATION_BE_AMP:
		*x = sample->be;
		*y = sample->amp;
		return has_beat_error(sample) && has_amplitude(sample);
	case CORRELATION_COUNT: break;
	}
	return 0;
}

static int in_time_range(const struct trend_sample *sample, double t0, double t1)
{
	return isfinite(sample->t) && sample->t >= t0 && sample->t <= t1;
}

void correlation_time_range(const struct trend *t, int span_s, double *t0, double *t1)
{
	*t1 = t ? trend_elapsed(t) : 0;
	*t0 = 0;
	if(span_s > 0) {
		*t1 = fmax(*t1, span_s);
		*t0 = *t1 - span_s;
	} else if(*t1 < 60)
		*t1 = 60;
}

static void correlation_measure(struct correlation_plot *plot, const struct trend *trend,
	enum correlation_kind kind, int position, double t0, double t1)
{
	memset(plot, 0, sizeof(*plot));
	if(!trend) return;
	for(int i = 0; i < trend->count; i++) {
		const struct trend_sample *sample = &trend->samples[i];
		double x, y;
		if(!in_time_range(sample, t0, t1) || !correlation_values(sample, kind, &x, &y))
			continue;
		plot->valid++;
		if(position >= 0 && sample_position(sample) != position) continue;
		plot->selected++;
	}
}

static void correlation_ranges(
	struct correlation_plot *plot, const struct trend *t, const struct correlation_options *o)
{
	struct trend_plot_ranges ranges;
	trend_get_plot_ranges(t, o->t0, o->t1, o->rate_range, o->be_range, &ranges);
	plot->xmin = o->kind == CORRELATION_AMP_RATE ? ranges.amp_min : ranges.be_min;
	plot->xmax = o->kind == CORRELATION_AMP_RATE ? ranges.amp_max : ranges.be_max;
	plot->ymin = o->kind == CORRELATION_BE_AMP ? ranges.amp_min : ranges.rate_min;
	plot->ymax = o->kind == CORRELATION_BE_AMP ? ranges.amp_max : ranges.rate_max;
}

/* A square plot area; the margins hold the scales and grow with the font
 * (the screen uses 10, which gives the margins it always had) */
static void correlation_geometry(
	struct correlation_plot *plot, double width, double height, double font)
{
	double k = font / 10;
	double left = 58 * k, right = 15 * k, top = 30 * k, bottom = 42 * k;
	double available_width = width - left - right;
	double available_height = height - top - bottom;
	double side = fmin(available_width, available_height);
	plot->left = left + (available_width - side) / 2;
	plot->top = top + (available_height - side) / 2;
	plot->width = plot->height = side;
}

/* Position of a reading in the plot. 0 if it is outside the scales: it is
 * then not drawn, rather than drawn on the border as if it had been read
 * there (with a fixed rate or beat error range). */
static int correlation_point(
	const struct correlation_plot *plot, double x, double y, double *px, double *py)
{
	if(x < plot->xmin || x > plot->xmax || y < plot->ymin || y > plot->ymax) return 0;
	*px = plot->left + (x - plot->xmin) / (plot->xmax - plot->xmin) * plot->width;
	*py = plot->top + (plot->ymax - y) / (plot->ymax - plot->ymin) * plot->height;
	return 1;
}

static int axis_subdivisions(double major_step, int decimals)
{
	long units = lround(major_step * (decimals == 2 ? 100 : 10));
	int best = 0, best_zeros = -1;
	for(int divisions = 5; divisions <= 10; divisions++) {
		if(units % divisions) continue;
		long step = units / divisions;
		if(step <= 0) continue;
		int zeros = 0;
		while(step % 10 == 0) {
			zeros++;
			step /= 10;
		}
		if(zeros > best_zeros) {
			best = divisions;
			best_zeros = zeros;
		}
	}
	g_return_val_if_fail(best != 0, 0);
	return best;
}

static void draw_axis_grid(cairo_t *cr, const struct correlation_plot *plot,
	enum correlation_kind kind, const struct render_theme *th)
{
	int xdiv = axis_subdivisions(
		(plot->xmax - plot->xmin) / 2, kind == CORRELATION_AMP_RATE ? 1 : 2);
	int ydiv = axis_subdivisions((plot->ymax - plot->ymin) / 4, 1);
	if(!xdiv || !ydiv) return;
	cairo_save(cr);
	cairo_set_line_width(cr, th->line_scale);
	render_set_rgb(cr, th->grid, th->grid_alpha);
	cairo_move_to(cr, plot->left + plot->width / 2, plot->top);
	cairo_line_to(cr, plot->left + plot->width / 2, plot->top + plot->height);
	cairo_stroke(cr);

	static const double dashes[] = {3, 3};
	cairo_set_dash(cr, dashes, 2, 0);
	render_set_rgb(cr, th->grid, th->grid_minor_alpha);
	for(int i = 1; i < 2 * xdiv; i++) {
		if(i % xdiv == 0) continue;
		double x = plot->left + plot->width * i / (2 * xdiv);
		cairo_move_to(cr, x, plot->top);
		cairo_line_to(cr, x, plot->top + plot->height);
	}
	for(int i = 1; i < 4 * ydiv; i++) {
		if(i % ydiv == 0) continue;
		double y = plot->top + plot->height * i / (4 * ydiv);
		cairo_move_to(cr, plot->left, y);
		cairo_line_to(cr, plot->left + plot->width, y);
	}
	cairo_stroke(cr);
	cairo_restore(cr);
}

static enum correlation_kind widget_kind(GtkWidget *widget)
{
	return (enum correlation_kind)(
		GPOINTER_TO_INT(g_object_get_data(G_OBJECT(widget), "correlation-kind")) - 1);
}

/* A reading of the plot: 1 with its position in px and py, 0 if it is not one of
 * those shown, -1 if it is shown but beyond the scales */
static int reading_point(const struct correlation_plot *plot, const struct trend_sample *sample,
	const struct correlation_options *o, double *px, double *py)
{
	double x, y;
	if(!in_time_range(sample, o->t0, o->t1) ||
		(o->position >= 0 && o->position != sample_position(sample)) ||
		!correlation_values(sample, o->kind, &x, &y))
		return 0;
	return correlation_point(plot, x, y, px, py) ? 1 : -1;
}

/* The cells of a plot, a pixel on screen and less in a document, where the symbols are
 * smaller: symbols of the same position in the same cell look like one */
struct point_cells {
	double size;
	int columns, rows;
	int *last; // the last reading of each cell and position, plus 1; 0 = none
};

static int *cell_of(const struct point_cells *cells, const struct correlation_plot *plot,
	int position, double px, double py)
{
	int column = CLAMP((int)((px - plot->left) / cells->size), 0, cells->columns - 1);
	int row = CLAMP((int)((py - plot->top) / cells->size), 0, cells->rows - 1);
	return &cells->last[((size_t)position * cells->rows + row) * cells->columns + column];
}

/* The symbols of the readings, oldest first. A long recording has many readings on the
 * same spot: only the last one of each cell is drawn, so that the time to draw depends
 * on the spots and not on the hours recorded, and the newest stay on top. Returns how
 * many readings are beyond the scales. */
static int draw_points(cairo_t *cr, const struct correlation_plot *plot, const struct trend *t,
	const struct correlation_options *o, const struct render_theme *th)
{
	const double k = o->font / 10;
	struct point_cells cells = {.size = k * th->symbol_scale};
	cells.columns = (int)ceil(plot->width / cells.size) + 1;
	cells.rows = (int)ceil(plot->height / cells.size) + 1;
	cells.last = calloc((size_t)POS_COUNT * cells.rows * cells.columns, sizeof(*cells.last));
	double px, py;
	int outside = 0;
	for(int i = 0; i < t->count; i++) {
		int shown = reading_point(plot, &t->samples[i], o, &px, &py);
		if(shown < 0) outside++;
		if(shown > 0 && cells.last)
			*cell_of(&cells, plot, sample_position(&t->samples[i]), px, py) = i + 1;
	}
	for(int i = 0; i < t->count; i++) {
		if(reading_point(plot, &t->samples[i], o, &px, &py) <= 0) continue;
		int position = sample_position(&t->samples[i]);
		// Without memory for the cells, all of them are drawn
		if(cells.last && *cell_of(&cells, plot, position, px, py) != i + 1) continue;
		render_position_symbol(cr, th, position, px, py, 3.5 * k);
	}
	free(cells.last);
	return outside;
}

void render_correlation(cairo_t *cr, double width, double height, const struct trend *t,
	const struct correlation_options *o, const struct render_theme *th)
{
	const double font = o->font > 0 ? o->font : 10;
	const double k = font / 10;
	cairo_save(cr);
	cairo_rectangle(cr, 0, 0, width, height);
	cairo_clip(cr);
	render_set_rgb(cr, th->background, 1);
	cairo_paint(cr);
	if(width < 100 * k || height < 100 * k) goto done;
	if(!t) {
		render_message(cr, th, width, height, _("No long-term statistics"));
		goto done;
	}
	if(!t->count) {
		render_message(cr, th, width, height, _("No readings were recorded"));
		goto done;
	}

	struct correlation_plot plot;
	correlation_measure(&plot, t, o->kind, o->position, o->t0, o->t1);
	if(!plot.valid) {
		render_message(cr, th, width, height,
			_("No valid points for this graph in the selected time range"));
		goto done;
	}
	if(!plot.selected) {
		render_message(cr, th, width, height, _("No points for the selected position"));
		goto done;
	}
	correlation_ranges(&plot, t, o);
	correlation_geometry(&plot, width, height, font);
	// The font family is the caller's: the screen's default sans, or the
	// report's
	cairo_set_font_size(cr, font);
	cairo_set_line_width(cr, th->line_scale);
	for(int i = 0; i <= 4; i++) {
		double y = plot.top + plot.height * i / 4;
		double value = plot.ymax - (plot.ymax - plot.ymin) * i / 4;
		render_set_rgb(cr, th->grid, th->grid_alpha);
		cairo_move_to(cr, plot.left, y);
		cairo_line_to(cr, plot.left + plot.width, y);
		cairo_stroke(cr);
		char text[32];
		snprintf(text, sizeof(text), "%.1f", value);
		render_set_rgb(cr, th->label, 1);
		render_text(cr, plot.left - 5 * k, y + 3 * k, 1, text);
	}
	for(int i = 0; i <= 2; i++) {
		double x = plot.left + plot.width * i / 2;
		double value = plot.xmin + (plot.xmax - plot.xmin) * i / 2;
		char text[32];
		snprintf(text, sizeof(text), o->kind == CORRELATION_AMP_RATE ? "%.1f" : "%.2f",
			value);
		render_set_rgb(cr, th->label, 1);
		render_text(cr, x, plot.top + plot.height + 14 * k, .5, text);
	}
	render_set_rgb(cr, th->grid, th->grid_alpha);
	cairo_rectangle(cr, plot.left, plot.top, plot.width, plot.height);
	cairo_stroke(cr);
	draw_axis_grid(cr, &plot, o->kind, th);
	render_set_rgb(cr, th->text, 1);
	render_text(cr, plot.left, plot.top - 13 * k, 0,
		o->kind == CORRELATION_BE_AMP ? _("Amplitude (°)") : _("Rate (s/d)"));
	render_text(cr, plot.left + plot.width / 2, plot.top + plot.height + 38 * k, .5,
		o->kind == CORRELATION_AMP_RATE ? _("Amplitude (°)") : _("Beat error (ms)"));

	cairo_save(cr);
	cairo_rectangle(cr, plot.left, plot.top, plot.width, plot.height);
	cairo_clip(cr);
	int outside = draw_points(cr, &plot, t, o, th);
	cairo_restore(cr);
	// Readings beyond a fixed scale are counted, not drawn on the border
	if(outside) {
		/* TRANSLATORS: correlation graph: number of readings beyond the scales,
		 * which are not drawn. Short, shown above the plot at the right */
		char *text = g_strdup_printf(_("Off scale: %d"), outside);
		render_set_rgb(cr, th->label, 1);
		render_text(cr, plot.left + plot.width, plot.top - 13 * k, 1, text);
		g_free(text);
	}
done:
	cairo_restore(cr);
}

/* What the screen shows, taken from the output panel */
static void correlation_screen_options(
	struct correlation_options *o, GtkWidget *widget, const struct output_panel *op)
{
	o->kind = widget_kind(widget);
	o->position = op->correlation_position;
	correlation_time_range(op->trend, op->trend_span_s, &o->t0, &o->t1);
	o->rate_range = op->trend_rate_range;
	o->be_range = op->trend_be_range;
	o->font = 10;
}

static void correlation_draw(
	GtkDrawingArea *drawing_area, cairo_t *cr, int area_width, int area_height, void *data)
{
	GtkWidget *widget = GTK_WIDGET(drawing_area);
	UNUSED(area_width);
	UNUSED(area_height);
	struct output_panel *op = data;
	struct correlation_options o;
	correlation_screen_options(&o, widget, op);
	render_correlation(cr, gtk_widget_get_allocated_width(widget),
		gtk_widget_get_allocated_height(widget), op->trend, &o,
		render_theme_get(RENDER_SCREEN));
}

#define TOOLTIP_RADIUS 8 // pixels around the pointer where a point is looked for

/* The reading whose point is nearest to (x, y), the latest one of several at the same
 * distance; NULL if there is none near */
static const struct trend_sample *nearest_reading(const struct correlation_plot *plot,
	const struct trend *t, const struct correlation_options *o, double x, double y)
{
	const struct trend_sample *nearest = NULL;
	double best = TOOLTIP_RADIUS * TOOLTIP_RADIUS;
	for(int i = 0; i < t->count; i++) {
		double px, py;
		if(reading_point(plot, &t->samples[i], o, &px, &py) <= 0) continue;
		double distance = (px - x) * (px - x) + (py - y) * (py - y);
		if(distance <= best) {
			best = distance;
			nearest = &t->samples[i];
		}
	}
	return nearest;
}

/* A value of a reading with its unit, or that it has none */
static void tooltip_value(char *s, size_t size, int available, const char *format, double value)
{
	if(available)
		snprintf(s, size, format, value);
	else
		snprintf(s, size, "%s", _("Unavailable"));
}

/* The text of the tooltip of a reading, to be freed */
static char *reading_tooltip(const struct trend_sample *sample)
{
	char time[32], rate[40], amp[40], be[40];
	format_duration(time, sizeof(time), sample->t);
	tooltip_value(rate, sizeof(rate), isfinite(sample->rate), "%+.1f s/d", sample->rate);
	tooltip_value(amp, sizeof(amp), has_amplitude(sample), "%.1f°", sample->amp);
	tooltip_value(be, sizeof(be), has_beat_error(sample), "%.2f ms", sample->be);
	return g_strdup_printf(
		_("Elapsed: %s\nPosition: %s\nRate: %s\nAmplitude: %s\nBeat error: %s"), time,
		watch_position_label(sample_position(sample)), rate, amp, be);
}

static gboolean correlation_tooltip(GtkWidget *widget, gint x, gint y, gboolean keyboard_mode,
	GtkTooltip *tooltip, struct output_panel *op)
{
	if(keyboard_mode || !op->trend || !op->trend->count) return FALSE;
	struct correlation_options o;
	correlation_screen_options(&o, widget, op);
	struct correlation_plot plot;
	correlation_measure(&plot, op->trend, o.kind, o.position, o.t0, o.t1);
	correlation_ranges(&plot, op->trend, &o);
	correlation_geometry(&plot, gtk_widget_get_allocated_width(widget),
		gtk_widget_get_allocated_height(widget), o.font);
	if(!plot.selected || plot.width <= 0 || plot.height <= 0) return FALSE;

	const struct trend_sample *nearest = nearest_reading(&plot, op->trend, &o, x, y);
	if(!nearest) return FALSE;
	char *text = reading_tooltip(nearest);
	gtk_tooltip_set_text(tooltip, text);
	g_free(text);
	return TRUE;
}

void correlations_queue_draw(struct output_panel *op)
{
	for(int i = 0; i < CORRELATION_COUNT; i++)
		if(op->correlation_areas[i]) gtk_widget_queue_draw(op->correlation_areas[i]);
}

/* What the graphs of the live Trend show: they are drawn again only when it changes */
static int correlations_changed(struct output_panel *op)
{
	const struct trend *t = op->trend;
	struct correlation_shown now = {.trend = t};
	if(t) {
		now.count = t->count;
		now.start_us = t->start_us;
		now.last_us = t->last_us;
		// With a span, old readings also leave the graphs while no new ones come
		if(op->trend_span_s > 0 && t->count)
			now.tick = (gint64)(trend_elapsed(t) / TREND_INTERVAL_S);
	}
	const struct correlation_shown *old = &op->correlation_shown;
	int same = old->trend == now.trend && old->count == now.count &&
		old->start_us == now.start_us && old->last_us == now.last_us &&
		old->tick == now.tick;
	op->correlation_shown = now;
	return !same;
}

void correlations_update(struct output_panel *op)
{
	if(correlations_changed(op)) correlations_queue_draw(op);
}

static void correlation_position_changed(GtkComboBox *combo, struct output_panel *op)
{
	op->correlation_position = gtk_combo_box_get_active(combo) - 1;
	correlations_queue_draw(op);
}

GtkWidget *correlations_create_page(struct output_panel *op)
{
	static const char *titles[CORRELATION_COUNT] = {
		N_("Amplitude → rate"), N_("B.E. → rate"), N_("B.E. → amplitude")};
	static const char *help[CORRELATION_COUNT] = {
		N_("Within one position, shows how rate changes with amplitude. Isochronism curve."),
		N_("Shows whether beat error and rate change together."),
		N_("Shows whether beat error remains stable or changes at certain amplitudes.")};
	GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	GtkWidget *controls = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	tg_box_pack(GTK_BOX(page), controls, FALSE, FALSE, 0);
	tg_box_pack(GTK_BOX(controls), gtk_label_new(_("Position")), FALSE, FALSE, 0);
	GtkWidget *position = gtk_combo_box_text_new();
	gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(position), _("All"));
	for(int i = POS_NONE; i < POS_COUNT; i++)
		gtk_combo_box_text_append_text(
			GTK_COMBO_BOX_TEXT(position), watch_position_label(i));
	gtk_combo_box_set_active(GTK_COMBO_BOX(position), 0);
	tg_box_pack(GTK_BOX(controls), position, FALSE, FALSE, 0);
	g_signal_connect(position, "changed", G_CALLBACK(correlation_position_changed), op);
	tg_box_pack(GTK_BOX(controls), gtk_label_new(_("Show")), FALSE, FALSE, 0);
	op->correlation_span_combo = op_create_trend_span_combo(op);
	tg_box_pack(GTK_BOX(controls), op->correlation_span_combo, FALSE, FALSE, 0);
	tg_box_pack(GTK_BOX(controls), gtk_label_new(_("B.E.")), FALSE, FALSE, 0);
	op->correlation_be_combo = op_create_trend_be_combo(op);
	tg_box_pack(GTK_BOX(controls), op->correlation_be_combo, FALSE, FALSE, 0);

	GtkWidget *scroll = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(
		GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
	tg_box_pack(GTK_BOX(page), scroll, TRUE, TRUE, 0);
	GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	tg_container_add(scroll, content);

	GtkWidget *legend = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
	tg_box_pack(GTK_BOX(content), legend, FALSE, FALSE, 0);
	for(int i = POS_NONE; i < POS_COUNT; i++) {
		const char *code = watch_position_code(i);
		GtkWidget *label = gtk_label_new(NULL);
		char *markup = g_markup_printf_escaped("<span foreground=\"%s\">%s %s</span>",
			legend_styles[i].hex, legend_styles[i].symbol,
			code ? code : watch_position_label(i));
		gtk_label_set_markup(GTK_LABEL(label), markup);
		g_free(markup);
		gtk_widget_set_tooltip_text(label, watch_position_label(i));
		tg_box_pack(GTK_BOX(legend), label, FALSE, FALSE, 0);
	}

	GtkWidget *graphs = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, TG_SPACE_MD);
	gtk_box_set_homogeneous(GTK_BOX(graphs), TRUE);
	tg_box_pack(GTK_BOX(content), graphs, TRUE, TRUE, 0);
	GtkSizeGroup *help_heights = gtk_size_group_new(GTK_SIZE_GROUP_VERTICAL);
	for(int i = 0; i < CORRELATION_COUNT; i++) {
		// A graph on black with its title above and its description below
		GtkWidget *column = gtk_box_new(GTK_ORIENTATION_VERTICAL, TG_SPACE_SM);
		GtkWidget *frame = tg_add_class(gtk_frame_new(_(titles[i])), TG_CLASS_PANEL);
		gtk_frame_set_label_align(GTK_FRAME(frame), 0);
		tg_add_class(tg_add_class(gtk_frame_get_label_widget(GTK_FRAME(frame)), TG_CLASS_DIM),
			TG_CLASS_CAPTION);
		tg_container_add(frame, column);
		tg_box_pack(GTK_BOX(graphs), frame, TRUE, TRUE, 0);
		GtkWidget *graph =
			tg_add_class(gtk_box_new(GTK_ORIENTATION_VERTICAL, 0), TG_CLASS_INSTRUMENT);
		tg_box_pack(GTK_BOX(column), graph, TRUE, TRUE, 0);
		GtkWidget *area = gtk_drawing_area_new();
		op->correlation_areas[i] = area;
		gtk_widget_set_size_request(area, 240, 200);
		g_object_set_data(G_OBJECT(area), "correlation-kind", GINT_TO_POINTER(i + 1));
		gtk_widget_set_has_tooltip(area, TRUE);
		tg_draw_on_change(area); // correlations_update()
		tg_set_draw_func(area, correlation_draw, op);
		g_signal_connect(area, "query-tooltip", G_CALLBACK(correlation_tooltip), op);
		tg_box_pack(GTK_BOX(graph), area, TRUE, TRUE, 0);
		GtkWidget *description = tg_add_class(gtk_label_new(_(help[i])), TG_CLASS_DIM);
		gtk_label_set_wrap(GTK_LABEL(description), TRUE);
		gtk_label_set_max_width_chars(GTK_LABEL(description), 32);
		gtk_label_set_xalign(GTK_LABEL(description), 0);
		gtk_label_set_yalign(GTK_LABEL(description), 0);
		gtk_size_group_add_widget(help_heights, description);
		tg_box_pack(GTK_BOX(column), description, FALSE, FALSE, 0);
	}
	g_object_unref(help_heights);
	return page;
}
