/*
    tg-expert
    Copyright (C) 2015 Marcello Mamino
    Copyright (C) 2026 jefebus

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 2 as
    published by the Free Software Foundation.
*/

/* TG-31: the Trend page (statistics since the start and per position, and
 * the rate, amplitude and beat error graphs), drawn from the data alone, so
 * that the screen (output_panel.c) and the PDF report share it. */

#include "tg.h"

static void set_dotted(cairo_t *c, int dotted)
{
	static const double dots[2] = {2, 4};
	if(dotted)
		cairo_set_dash(c, dots, 2, 0);
	else
		cairo_set_dash(c, NULL, 0, 0);
}

/* Text with its left edge (align 0), centre (0.5) or right edge (1) at x */
static void trend_text(cairo_t *c, double x, double y, double align, const char *s)
{
	render_text(c, x, y, align, s);
}

/* The Trend page while it is drawn */
struct trend_page {
	cairo_t *c;
	const struct render_theme *th;
	const struct trend *t;
	const struct trend_render_options *o;
	double width, height, font;
};

static void trend_message(const struct trend_page *pg, const char *line1, const char *line2)
{
	cairo_t *c = pg->c;
	cairo_set_font_size(c, pg->font);
	render_set_rgb(c, pg->th->axis, 0.85);
	trend_text(c, pg->width / 2.0, pg->height / 2.0 - pg->font, 0.5, line1);
	if(line2) {
		cairo_set_font_size(c, pg->font * 0.8);
		render_set_rgb(c, pg->th->axis, 0.6);
		trend_text(c, pg->width / 2.0, pg->height / 2.0 + pg->font * 0.6, 0.5, line2);
	}
}

/* Line style of a grid line of the theme: major = solid, minor = dotted and
 * fainter. Call set_dotted(c, 0) after stroking. */
static void theme_axis_style(cairo_t *c, const struct render_theme *th, int major)
{
	render_set_rgb(c, th->axis, major ? th->axis_major_alpha : th->axis_minor_alpha);
	set_dotted(c, !major);
}

/* The readings that fall on one pixel column of a graph */
struct trend_column {
	double x, min, max, sum;
	int n;
	int gap_before; // no reading for a while before it: the line is broken
};

enum trend_series {
	TREND_SERIES_RATE,
	TREND_SERIES_AMPLITUDE,
	TREND_SERIES_BEAT_ERROR
};

/* One of the three graphs: where it is, its scale and its series */
struct trend_graph {
	enum trend_series series;
	double top, bottom, min, max;
	struct render_rgb col;
};

/* The row of a value in a graph */
static double graph_y(const struct trend_graph *g, double v)
{
	return g->bottom - (v - g->min) / (g->max - g->min) * (g->bottom - g->top);
}

/* The column of a time on the axis, which may be beyond its ends */
static double time_x(const struct trend_time_axis *a, double t)
{
	return a->gx + (t - a->t0) / (a->t1 - a->t0) * a->gw;
}

static double series_value(const struct trend_sample *s, enum trend_series series)
{
	return series == TREND_SERIES_RATE	   ? s->rate
		: series == TREND_SERIES_AMPLITUDE ? s->amp
						   : s->be;
}

static void column_add(struct trend_column *col, double v)
{
	if(v < col->min) col->min = v;
	if(v > col->max) col->max = v;
	col->sum += v;
	col->n++;
}

/* Collapse the readings shown by the axis into columns of one unit (pixel or
 * point), at most max of them. Each column keeps its minimum and maximum, so
 * that no extreme reading is hidden. Readings without an amplitude are skipped
 * in its series. */
static int trend_columns(const struct trend *t, const struct trend_time_axis *a,
	enum trend_series series, struct trend_column *cols, int max)
{
	int n = 0;
	double prev_t = -1;
	for(int i = 0; i < t->count; i++) {
		const struct trend_sample *s = &t->samples[i];
		if(s->t < a->t0 || s->t > a->t1) continue;
		const double v = series_value(s, series);
		if(series == TREND_SERIES_AMPLITUDE && v <= 0) continue;
		const double x = floor(time_x(a, s->t)) + .5;
		const int gap = prev_t >= 0 && s->t - prev_t > 3 * TREND_INTERVAL_S;
		prev_t = s->t;
		if(n && !gap && cols[n - 1].x == x)
			column_add(&cols[n - 1], v);
		else if(n < max)
			cols[n++] = (struct trend_column){x, v, v, v, 1, gap};
	}
	return n;
}

#define TREND_STROKE_POINTS 16 // points of a line drawn at once on screen

static double column_mean(const struct trend_column *col)
{
	return col->sum / col->n;
}

static int column_inside(const struct trend_graph *g, const struct trend_column *col)
{
	const double mean = column_mean(col);
	return mean >= g->min && mean <= g->max;
}

/* The spread of the readings of each column, faint */
static void trend_draw_spread(cairo_t *c, const struct render_theme *th, const struct trend_graph *g,
	const struct trend_column *cols, int n)
{
	const int screen = th->id == RENDER_SCREEN;
	cairo_set_line_width(c, th->line_scale);
	render_set_rgb(c, g->col, 0.35);
	for(int i = 0; i < n; i++) {
		if(cols[i].n < 2) continue;
		const double top = graph_y(g, cols[i].max), bottom = graph_y(g, cols[i].min);
		if(screen) {
			// The same pixels as the line, a column at a time: much faster than
			// a path with all of them
			cairo_rectangle(c, cols[i].x - .5, top, 1, bottom - top);
			cairo_fill(c);
		} else {
			cairo_move_to(c, cols[i].x, bottom);
			cairo_line_to(c, cols[i].x, top);
		}
	}
	if(!screen) cairo_stroke(c);
}

/* The means of the columns as a line. It breaks where there are no readings and where the
 * mean is beyond the scale; returns the readings of those columns. */
static int trend_draw_means(cairo_t *c, const struct render_theme *th, const struct trend_graph *g,
	const struct trend_column *cols, int n)
{
	int off = 0;
	int points = 0; // of the path so far
	cairo_set_line_width(c, 1.5 * th->line_scale);
	render_set_rgb(c, g->col, 1);
	for(int i = 0; i < n; i++) {
		if(!column_inside(g, &cols[i])) {
			off += cols[i].n;
			continue;
		}
		const double y = graph_y(g, column_mean(&cols[i]));
		const int starts = i == 0 || cols[i].gap_before || !column_inside(g, &cols[i - 1]);
		const int ends =
			i + 1 == n || cols[i + 1].gap_before || !column_inside(g, &cols[i + 1]);
		// A reading on its own is drawn as a short dash, so that it shows
		if(starts) cairo_move_to(c, cols[i].x - (ends ? 1 : 0), y);
		if(starts && !ends) continue;
		cairo_line_to(c, cols[i].x + (starts ? 1 : 0), y);
		// The time of a stroke grows faster than its length. The next piece starts with
		// the last segment of this one, so that their joint does not show.
		if(th->id == RENDER_SCREEN && !ends && ++points >= TREND_STROKE_POINTS) {
			cairo_stroke(c);
			cairo_move_to(c, cols[i - 1].x, graph_y(g, column_mean(&cols[i - 1])));
			cairo_line_to(c, cols[i].x, y);
			points = 0;
		}
	}
	cairo_stroke(c);
	return off;
}

/* The series of a graph: the spread of each column faint, its mean as a line. A
 * mean beyond the scale is not drawn on the border as if read there: the line
 * breaks, and the readings are counted and returned. The spread is cut at the
 * edges of the graph. */
static int trend_draw_series(cairo_t *c, const struct render_theme *th,
	const struct trend_time_axis *a, const struct trend_graph *g,
	const struct trend_column *cols, int n)
{
	cairo_save(c);
	cairo_rectangle(c, a->gx - 2, g->top - 2, a->gw + 4, g->bottom - g->top + 4);
	cairo_clip(c);
	trend_draw_spread(c, th, g, cols, n);
	int off = trend_draw_means(c, th, g, cols, n);
	cairo_restore(c);
	return off;
}

/* Horizontal grid line at a value of a graph, with its label left of the graph */
static void trend_hline(const struct trend_page *pg, const struct trend_time_axis *a,
	const struct trend_graph *g, double v, const char *format)
{
	cairo_t *c = pg->c;
	const double y = graph_y(g, v);
	char label[32];
	snprintf(label, sizeof(label), format, v);
	cairo_set_line_width(c, pg->th->line_scale);
	cairo_move_to(c, a->gx, round(y) + .5);
	cairo_line_to(c, a->gx + a->gw, round(y) + .5);
	// The line at 0 is solid
	theme_axis_style(c, pg->th, v == 0);
	cairo_stroke(c);
	set_dotted(c, 0);
	render_set_rgb(c, pg->th->axis, 0.7);
	trend_text(c, a->gx - 4, y + 4, 1, label);
}

/* A dashed line at the average of the readings, from x and w wide */
static void trend_draw_average(cairo_t *c, const struct render_theme *th,
	const struct trend_graph *g, double x, double w, const struct trend_stats *stats)
{
	double mean = trend_stats_mean(stats);
	if(!stats->n || mean < g->min || mean > g->max) return;

	static const double dashes[2] = {6, 4};
	double y = round(graph_y(g, mean)) + .5;
	cairo_set_line_width(c, th->line_scale);
	cairo_set_dash(c, dashes, 2, 0);
	cairo_move_to(c, x, y);
	cairo_line_to(c, x + w, y);
	render_set_rgb(c, g->col, 0.8);
	cairo_stroke(c);
	set_dotted(c, 0);
}

/* Title of a graph at the left and, at the right, how many readings are
 * beyond its scale */
static void trend_graph_title(const struct trend_page *pg, const struct trend_time_axis *a,
	const struct trend_graph *g, const char *title, int off)
{
	cairo_t *c = pg->c;
	const double y = g->top - pg->font * 0.4;
	cairo_set_font_size(c, pg->font * 0.9);
	render_set_rgb(c, g->col, 1);
	trend_text(c, a->gx, y, 0, title);
	if(off) {
		char *s = g_strdup_printf(_("Off scale: %d"), off);
		cairo_set_font_size(c, pg->font * 0.8);
		render_set_rgb(c, pg->th->axis, 0.7);
		trend_text(c, a->gx + a->gw, y, 1, s);
		g_free(s);
	}
}

int render_trend_time_axis(const struct trend *t, double width,
	const struct trend_render_options *o, struct trend_time_axis *axis)
{
	const double font = o->font > 0 ? o->font : 12;
	const double elapsed = trend_elapsed(t);
	axis->gx = 3.5 * font;
	axis->gw = width - axis->gx - 8;
	axis->t0 = 0;
	axis->t1 = elapsed;
	if(o->span_s > 0) {
		axis->t1 = fmax(elapsed, o->span_s);
		axis->t0 = axis->t1 - o->span_s;
	} else if(axis->t1 < 60)
		axis->t1 = 60;
	return t && t->count && axis->gw > 0;
}

double render_trend_time_at(const struct trend_time_axis *axis, double x)
{
	double f = (x - axis->gx) / axis->gw;
	if(f < 0) f = 0;
	if(f > 1) f = 1;
	return axis->t0 + f * (axis->t1 - axis->t0);
}

/* The positions with readings, besides "not set" */
static int trend_set_positions(const struct trend *t)
{
	int n = 0;
	for(int p = POS_NONE + 1; t && p < POS_COUNT; p++)
		if(t->pos_rate[p].n) n++;
	return n;
}

/* Where the statistics and the table of positions go. Compact, for the screen: the
 * lines are closer and, if the width allows, the tables are side by side, so that
 * the graphs get the height. */
struct trend_tables {
	double line;   // from one row to the next
	int beside;    // the table of positions is beside the statistics, not under them
	double x, w;   // the statistics
	double px, pw; // the table of positions
};

#define TREND_BESIDE_MIN_FONTS 56 // least width for the tables side by side, in text sizes

static struct trend_tables trend_tables_layout(
	const struct trend *t, double width, double font, int compact)
{
	struct trend_tables l = {.line = font * (compact ? 1.2 : 1.35)};
	l.beside = compact && trend_set_positions(t) && width - 8 >= TREND_BESIDE_MIN_FONTS * font;
	// Of limited width, centred: on a wide area (or a page) the columns do not drift apart
	double w = fmin(width - 8, font * (l.beside ? 66 : 42));
	l.x = l.px = (width - w) / 2;
	l.w = l.pw = w;
	if(l.beside) {
		l.w = w * 0.57;
		l.pw = w * 0.37;
		l.px = l.x + w - l.pw;
	}
	return l;
}

/* The label of a mark as drawn: at most max characters, cut with an ellipsis */
static void mark_label(char *s, size_t size, const struct trend_mark *m, int max)
{
	const char *label = trend_mark_label(m);
	if(g_utf8_strlen(label, -1) <= max) {
		snprintf(s, size, "%s", label);
		return;
	}
	const char *end = g_utf8_offset_to_pointer(label, max - 1);
	snprintf(s, size, "%.*s\xE2\x80\xA6", (int)(end - label), label);
}

/* What the last mark changed: the averages before and after it, in the position of the
 * latest reading: sides[0] and [1]. The label is cut until the line fits in width w. */
static void trend_draw_mark_effect(cairo_t *c, const struct trend *t, const struct trend_zone *sides,
	double x, double y, double w)
{
	const struct trend_mark *m = trend_last_mark(t);
	const struct trend_zone *before = &sides[0], *after = &sides[1];
	const char *code = trend_set_positions(t) > 1 ? watch_position_code(before->position) : NULL;
	double r0 = trend_stats_shown_mean(&before->rate, 1);
	double r1 = trend_stats_shown_mean(&after->rate, 1);
	double b0 = trend_stats_shown_mean(&before->be, 2);
	double b1 = trend_stats_shown_mean(&after->be, 2);
	char label[96], pos[16] = "", a0[16], a1[16], s[384];
	if(code) snprintf(pos, sizeof(pos), ", %s", code);
	snprintf(a0, sizeof(a0), before->amp.n ? "%.0f" : "\xE2\x80\x94",
		trend_stats_mean(&before->amp));
	snprintf(a1, sizeof(a1), after->amp.n ? "%.0f" : "\xE2\x80\x94",
		trend_stats_mean(&after->amp));
	for(int max = 24; max >= 4; max -= 2) {
		mark_label(label, sizeof(label), m, max);
		snprintf(s, sizeof(s),
			/* TRANSLATORS: Trend page: the averages before and after the last mark of an event.
			 * The first %s is the mark ("Winding", or the text given to it), the second empty or
			 * the position (", DU"); then rate, amplitude and beat error (B.E.), with the change
			 * in brackets. Keep it short, and the units */
			_("\xE2\x80\x9C%s\xE2\x80\x9D%s: rate %+.1f \xE2\x86\x92 %+.1f s/d (%+.1f), "
			  "ampl. %s \xE2\x86\x92 %s\xC2\xB0, B.E. %.2f \xE2\x86\x92 %.2f ms (%+.2f)"),
			label, pos, r0, r1, r1 - r0, a0, a1, b0, b1, b1 - b0);
		cairo_text_extents_t e;
		cairo_text_extents(c, s, &e);
		if(e.x_advance <= w) break;
	}
	trend_text(c, x, y, 0, s);
}

/* The line of the last mark: what it changed or, without readings before it to compare
 * with, how long ago it was and the averages since */
static void trend_draw_since_mark(cairo_t *c, const struct trend *t, double x, double y, double w)
{
	const struct trend_mark *m = trend_last_mark(t);
	struct trend_zone sides[2];
	if(trend_mark_effect(t, &sides[0], &sides[1])) {
		trend_draw_mark_effect(c, t, sides, x, y, w);
		return;
	}
	struct trend_stats rate, amp, be;
	trend_stats_since(t, m->t, &rate, &amp, &be);
	char label[96], d[32], r[16], a[16], b[16], s[256];
	mark_label(label, sizeof(label), m, 24);
	double end = trend_elapsed(t);
	format_duration(d, sizeof(d), end > m->t ? end - m->t : 0);
	snprintf(r, sizeof(r), rate.n ? "%+.1f" : "\xE2\x80\x94", trend_stats_mean(&rate));
	snprintf(a, sizeof(a), amp.n ? "%.0f" : "\xE2\x80\x94", trend_stats_mean(&amp));
	snprintf(b, sizeof(b), be.n ? "%.2f" : "\xE2\x80\x94", trend_stats_mean(&be));
	/* TRANSLATORS: Trend page: the averages of the readings since the last mark of an
	 * event. The first %s is the mark ("Winding", or the text given to it), the second
	 * how long ago it was (0:12:30), then rate, amplitude and beat error. Keep the units */
	snprintf(s, sizeof(s), _("Since \xE2\x80\x9C%s\xE2\x80\x9D, %s: avg %s s/d, %s\xC2\xB0, %s ms"),
		label, d, r, a, b);
	trend_text(c, x, y, 0, s);
}

/* The zones between marks, drawn each with its own averages; none without marks, and
 * then the averages are those of the whole run */
struct trend_zones {
	const struct trend *t;
	struct trend_zone *z;
	int n;
};

static const struct trend_stats *zone_stats(const struct trend_zone *z, enum trend_series series)
{
	return series == TREND_SERIES_RATE	   ? &z->rate
		: series == TREND_SERIES_AMPLITUDE ? &z->amp
						   : &z->be;
}

/* The same, kept within the graph */
static double axis_x(const struct trend_time_axis *a, double t)
{
	return time_x(a, fmin(a->t1, fmax(a->t0, t)));
}

/* The dashed line of the average of a graph: of each zone, or of the whole run */
static void trend_draw_averages(cairo_t *c, const struct render_theme *th,
	const struct trend_zones *zones, const struct trend_time_axis *a, const struct trend_graph *g)
{
	const struct trend *t = zones->t;
	const struct trend_zone whole = {.rate = t->rate, .amp = t->amp, .be = t->be};
	if(!zones->n)
		trend_draw_average(c, th, g, a->gx, a->gw, zone_stats(&whole, g->series));
	for(int i = 0; i < zones->n; i++) {
		double x0 = axis_x(a, zones->z[i].t0), x1 = axis_x(a, zones->z[i].t1);
		if(x1 > x0)
			trend_draw_average(
				c, th, g, x0, x1 - x0, zone_stats(&zones->z[i], g->series));
	}
}

/* Title of a graph, with the average its dashed line is at */
static void trend_average_title(
	char *s, size_t size, const struct trend *t, enum trend_series series, int zoned)
{
	const struct trend_stats *st = series == TREND_SERIES_RATE ? &t->rate
		: series == TREND_SERIES_AMPLITUDE		   ? &t->amp
								   : &t->be;
	static const char *const plain[] = {[TREND_SERIES_RATE] = N_("Rate (s/d)"),
		[TREND_SERIES_AMPLITUDE] = N_("Amplitude (degrees)"),
		[TREND_SERIES_BEAT_ERROR] = N_("Beat error (ms)")};
	static const char *const between[] = {
		/* TRANSLATORS: title of a Trend graph with marks of events: a dashed line at the average of each stretch between two marks */
		[TREND_SERIES_RATE] = N_("Rate (s/d), dashed: averages between marks"),
		/* TRANSLATORS: title of a Trend graph with marks of events: a dashed line at the average of each stretch between two marks */
		[TREND_SERIES_AMPLITUDE] = N_("Amplitude (\xC2\xB0), dashed: averages between marks"),
		/* TRANSLATORS: title of a Trend graph with marks of events: a dashed line at the average of each stretch between two marks */
		[TREND_SERIES_BEAT_ERROR] = N_("Beat error (ms), dashed: averages between marks")};
	double mean = trend_stats_mean(st);
	if(!st->n || zoned)
		snprintf(s, size, "%s", _(st->n ? between[series] : plain[series]));
	else if(series == TREND_SERIES_RATE)
		snprintf(s, size, _("Rate (s/d), dashed: average %+.1f"), mean);
	else if(series == TREND_SERIES_BEAT_ERROR)
		snprintf(s, size, _("Beat error (ms), dashed: average %.2f"), mean);
	else if(t->tic_amp.n && t->toc_amp.n)
		snprintf(s, size, _("Amplitude (\xC2\xB0), dashed: average %.1f (%.1f/%.1f)"), mean,
			trend_stats_mean(&t->tic_amp), trend_stats_mean(&t->toc_amp));
	else
		snprintf(s, size, _("Amplitude (\xC2\xB0), dashed: average %.1f"), mean);
}

#define MARK_LABEL_CHARS 16  // of the labels drawn on the graphs
#define TREND_LABEL_ROWS 3.4 // height of the codes and labels at the top of the rate graph, in text sizes

/* Where the position code and the labels of marks over zone i end, at the top of the
 * rate graph; its left edge if there are none */
static double zone_labels_end(cairo_t *c, double font, const struct trend_zones *zones, int i,
	const struct trend_time_axis *a)
{
	const struct trend *t = zones->t;
	const struct trend_zone *z = &zones->z[i];
	const double x1 = axis_x(a, z->t1);
	double end = axis_x(a, z->t0);
	char s[96];
	cairo_text_extents_t e;
	cairo_set_font_size(c, font * 0.8);
	const char *code = watch_position_code(z->position);
	if(code && (!i || zones->z[i - 1].position != z->position)) {
		cairo_text_extents(c, code, &e);
		end += 3 + e.x_advance;
	}
	for(int k = 0; k < t->mark_count; k++) {
		if(t->marks[k].t < a->t0 || t->marks[k].t > a->t1) continue;
		double x = axis_x(a, t->marks[k].t);
		if(x >= x1) break;
		mark_label(s, sizeof(s), &t->marks[k], MARK_LABEL_CHARS);
		cairo_text_extents(c, s, &e);
		end = fmax(end, x + 5 + e.x_advance);
	}
	return end;
}

/* The average of each zone as a number over its dashed line, or under it where it does
 * not fit. In a zone too narrow for it there is only the line. */
static void trend_draw_zone_numbers(cairo_t *c, const struct render_theme *th, double font,
	const struct trend_zones *zones, const struct trend_time_axis *a, const struct trend_graph *g)
{
	static const char *const formats[] = {[TREND_SERIES_RATE] = "%+.1f",
		[TREND_SERIES_AMPLITUDE] = "%.0f\xC2\xB0",
		[TREND_SERIES_BEAT_ERROR] = "%.2f"};
	const double labels = g->series == TREND_SERIES_RATE ? g->top + TREND_LABEL_ROWS * font : g->top;
	for(int i = 0; i < zones->n; i++) {
		const struct trend_stats *st = zone_stats(&zones->z[i], g->series);
		const double mean = trend_stats_mean(st);
		if(!st->n || mean < g->min || mean > g->max) continue;
		char s[32];
		snprintf(s, sizeof(s), formats[g->series],
			g->series == TREND_SERIES_RATE ? trend_stats_shown_mean(st, 1) : mean);
		cairo_text_extents_t e;
		cairo_set_font_size(c, font);
		cairo_text_extents(c, s, &e);
		const double w = e.x_advance + 6;
		const double line_y = graph_y(g, mean);
		const double over = line_y - font * 0.45, under = line_y + font * 1.2;
		const double x0 = axis_x(a, zones->z[i].t0), x1 = axis_x(a, zones->z[i].t1);
		double x = x0, y = over - font * 0.9 < g->top ? under : over;
		if(y - font * 0.9 < labels) { // beside the labels, or under the line and them
			x = zone_labels_end(c, font, zones, i, a);
			if(x1 - x < w && under - font * 0.9 >= labels && under < g->bottom) {
				x = x0;
				y = under;
			}
		}
		if(x1 - x < w) continue;
		cairo_set_font_size(c, font);
		cairo_rectangle(c, (x + x1 - w) / 2, y - font * 0.85, w, font * 1.05);
		render_set_rgb(c, th->background, 0.85);
		cairo_fill(c);
		render_set_rgb(c, g->col, 1);
		trend_text(c, (x + x1) / 2, y, 0.5, s);
	}
}

/* The table of positions, from y; returns where it ends */
static double trend_draw_positions(cairo_t *c, const struct render_theme *th, const struct trend *t,
	double font, const struct trend_tables *l, double y)
{
	const double line = l->line, x0 = l->px;
	const double label_w = l->pw * 0.24, col_w = (l->pw - label_w - 6) / 4;
	char s[96], d[32];
	cairo_set_font_size(c, font * 0.8);
	static const char *pos_heads[4] = {
		/* TRANSLATORS: Trend page column head: time spent in this position (duration). Short, shown in a narrow column */
		N_("time"),
		/* TRANSLATORS: Trend page column head: average rate in this position. Short, shown in a narrow column */
		N_("rate"),
		/* TRANSLATORS: Trend page column head: average amplitude in this position. Short, shown in a narrow column */
		N_("ampl."),
		/* TRANSLATORS: Trend page column head: beat error in this position. Short, shown in a narrow column */
		N_("B.E.")};
	render_set_rgb(c, th->axis, 0.6);
	/* TRANSLATORS: Trend page column head over the list of watch positions. Short, shown in a narrow column */
	trend_text(c, x0 + 4, y, 0, _("Position"));
	for(int i = 0; i < 4; i++)
		trend_text(
			c, x0 + label_w + (i + 1) * col_w, y, 1, _(pos_heads[i]));
	y += line;
	cairo_set_font_size(c, font);
	double best = 0, worst = 0;
	int first = 1;
	for(int p = POS_NONE; p < POS_COUNT; p++) {
		if(!t->pos_rate[p].n) continue;
		const char *code = watch_position_code(p);
		render_set_rgb(c, th->axis, code ? 0.9 : 0.6);
		/* TRANSLATORS: Trend page: readings taken while no watch position was set. Short, shown in a narrow column */
		trend_text(c, x0 + 4, y, 0, code ? code : _("not set"));
		format_duration(d, sizeof(d), t->pos_rate[p].n * TREND_INTERVAL_S);
		trend_text(c, x0 + label_w + col_w, y, 1, d);
		double rate = trend_stats_mean(&t->pos_rate[p]);
		snprintf(s, sizeof(s), "%+.1f", rate);
		render_set_rgb(c, th->rate, 1);
		trend_text(c, x0 + label_w + 2 * col_w, y, 1, s);
		if(t->pos_amp[p].n)
			snprintf(s, sizeof(s), "%.0f",
				trend_stats_mean(&t->pos_amp[p]));
		else
			snprintf(s, sizeof(s), "\xE2\x80\x94");
		render_set_rgb(c, th->amp, 1);
		trend_text(c, x0 + label_w + 3 * col_w, y, 1, s);
		snprintf(s, sizeof(s), "%.2f", trend_stats_mean(&t->pos_be[p]));
		render_set_rgb(c, th->be, 1);
		trend_text(c, x0 + label_w + 4 * col_w, y, 1, s);
		y += line;
		if(code) {
			if(first || rate > best) best = rate;
			if(first || rate < worst) worst = rate;
			first = 0;
		}
	}
	cairo_set_font_size(c, font * 0.8);
	render_set_rgb(c, th->axis, 0.7);
	if(trend_set_positions(t) >= 2)
		snprintf(s, sizeof(s),
			_("Positional error (largest difference in rate): %.1f s/d"),
			best - worst);
	else
		snprintf(s, sizeof(s), "%s",
			_("Measure more positions to see the positional error."));
	trend_text(c, x0 + 4, y, 0, s);
	y += line * 1.2;
	return y;
}

/* Height that the statistics take with this layout: the same steps as
 * render_trend(), for a trend with readings */
static double trend_tables_height(
	const struct trend *t, double font, const struct trend_tables *l)
{
	const double line = l->line, top = font + 4;
	// Column heads, rate, amplitude row(s), beat error, duration and coverage, settings
	int amp_rows = t && (t->tic_amp.n || t->toc_amp.n) ? 3 : 1;
	// With marks, a line for the readings since the last one
	double stats = (3 + amp_rows + 0.85 + (t && t->mark_count ? 0.85 : 0) + 1.2) * line;
	int rows = trend_set_positions(t);
	if(!rows) return top + stats + line * 1.2;
	if(t->pos_rate[POS_NONE].n) rows++;
	double positions = (1 + rows + 1.2) * line;
	return top + (l->beside ? fmax(stats, positions) : stats + positions);
}

double render_trend_stats_height(const struct trend *t, double font)
{
	struct trend_tables l = trend_tables_layout(t, 0, font, 0);
	return trend_tables_height(t, font, &l);
}

#define TREND_GRAPHS_MIN_FONTS 11 // least room for the three graphs, in text sizes

/* Height that the compact statistics and the graphs need with this width and text
 * size, so that the screen can scroll instead of leaving the graphs out; 0 without
 * readings */
double render_trend_min_height(const struct trend *t, double width, double font)
{
	if(!t || !t->count) return 0;
	struct trend_tables l = trend_tables_layout(t, width, font, 1);
	return trend_tables_height(t, font, &l) + TREND_GRAPHS_MIN_FONTS * font + font + 6;
}

/* Why there are no readings to show */
static void trend_draw_empty(const struct trend_page *pg)
{
	if(!pg->t)
		trend_message(pg, _("No long-term statistics"),
			_("This snapshot was saved without them."));
	else if(pg->o->paused == OP_PAUSED)
		/* TRANSLATORS: Trend page of the real-time tab when the run is paused */
		trend_message(pg, _("Paused"), _("Press Record to go on with the run."));
	else if(pg->o->paused)
		/* TRANSLATORS: Trend page of the real-time tab when no run is open */
		trend_message(pg, _("Stopped"), _("Press Record to start a new run."));
	else if(pg->o->calibrating)
		trend_message(pg, _("Not recorded during calibration"), NULL);
	else if(pg->t->frozen)
		trend_message(pg, _("No readings were recorded"), NULL);
	else
		trend_message(pg, _("Waiting for a steady signal"),
			_("A reading is recorded every 2 s while the signal is good."));
}

#define TREND_STATS_COLUMNS 6 // now, avg, min, max, spread and sigma

/* Where the columns of the statistics end */
static double stats_column_x(const struct trend_tables *l, int column)
{
	const double label_w = l->w * 0.24;
	const double col_w = (l->w - label_w - 6) / TREND_STATS_COLUMNS;
	return l->x + label_w + (column + 1) * col_w;
}

static void trend_draw_stats_heads(
	const struct trend_page *pg, const struct trend_tables *l, double y)
{
	/* The last head is the sigma symbol: not translated, it is not marked */
	static const char *const heads[TREND_STATS_COLUMNS] = {
		/* TRANSLATORS: Trend page column head: the latest reading. Short, shown in a narrow column */
		N_("now"),
		/* TRANSLATORS: Trend page column head: average. Short, shown in a narrow column */
		N_("avg"),
		/* TRANSLATORS: Trend page column head: minimum. Short, shown in a narrow column */
		N_("min"),
		/* TRANSLATORS: Trend page column head: maximum. Short, shown in a narrow column */
		N_("max"),
		/* TRANSLATORS: Trend page column head: difference between maximum and minimum. Short, shown in a narrow column */
		N_("spread"), "\xCF\x83"};
	cairo_set_font_size(pg->c, pg->font * 0.8);
	render_set_rgb(pg->c, pg->th->axis, 0.6);
	for(int i = 0; i < TREND_STATS_COLUMNS; i++)
		trend_text(pg->c, stats_column_x(l, i), y, 1, _(heads[i]));
}

/* A row of the statistics */
struct trend_stats_row {
	const char *name;
	struct render_rgb col;
	double alpha;
	const struct trend_stats *st;
	double now;
	int now_optional; // the latest value may be missing: 0
	int digits, sign;
};

static void trend_draw_stats_row(const struct trend_page *pg, const struct trend_tables *l,
	const struct trend_stats_row *row, double y)
{
	const struct trend_stats *st = row->st;
	const double values[TREND_STATS_COLUMNS] = {row->now, trend_stats_mean(st), st->min, st->max,
		st->max - st->min, trend_stats_sd(st)};
	render_set_rgb(pg->c, row->col, row->alpha);
	trend_text(pg->c, l->x + 4, y, 0, _(row->name));
	render_set_rgb(pg->c, pg->th->axis, 0.9);
	for(int i = 0; i < TREND_STATS_COLUMNS; i++) {
		const int missing = i ? !st->n : row->now_optional && row->now <= 0;
		char s[96];
		if(missing)
			snprintf(s, sizeof(s), "\xE2\x80\x94");
		else if(i < 4 && row->sign)
			snprintf(s, sizeof(s), "%+.*f", row->digits, values[i]);
		else
			snprintf(s, sizeof(s), "%.*f", row->digits + (i == 5), values[i]);
		trend_text(pg->c, stats_column_x(l, i), y, 1, s);
	}
}

/* Statistics since the start, from y; returns where they end */
static double trend_draw_stats_rows(
	const struct trend_page *pg, const struct trend_tables *l, double y)
{
	const struct trend *t = pg->t;
	const struct render_theme *th = pg->th;
	const double tic_now = pg->o->now_tic_amp, toc_now = pg->o->now_toc_amp;
	const struct trend_sample *last = &t->samples[t->count - 1];
	const struct trend_stats_row rows[] = {
		/* TRANSLATORS: Trend page row: rate in seconds per day (s/d). Short, shown in a narrow column */
		{N_("Rate s/d"), th->rate, 1, &t->rate, last->rate, 0, 1, 1},
		/* TRANSLATORS: Trend page row: amplitude in degrees. Keep the degree sign. Short, shown in a narrow column */
		{N_("Ampl. \xC2\xB0"), th->amp, 1, &t->amp, last->amp, 1, 0, 0},
		/* TRANSLATORS: Trend page row: tic amplitude in degrees. Keep the degree sign. Short, shown in a narrow column */
		{N_("  tic \xC2\xB0"), th->amp, 0.7, &t->tic_amp, tic_now, 1, 0, 0},
		/* TRANSLATORS: Trend page row: toc amplitude in degrees. Keep the degree sign. Short, shown in a narrow column */
		{N_("  toc \xC2\xB0"), th->amp, 0.7, &t->toc_amp, toc_now, 1, 0, 0},
		/* TRANSLATORS: Trend page row: beat error in milliseconds (ms). Short, shown in a narrow column */
		{N_("Beat err. ms"), th->be, 1, &t->be, last->be, 0, 2, 0},
	};
	/* When showing tic/toc, keep the combined amplitude row and add tic/toc under it */
	const int tic_toc = t->tic_amp.n || t->toc_amp.n || tic_now > 0 || toc_now > 0;
	/* Without them only the first three rows have been drawn since they exist: the
	 * third one is then the tic, empty */
	const int count = tic_toc ? (int)G_N_ELEMENTS(rows) : 3;
	cairo_set_font_size(pg->c, pg->font);
	for(int i = 0; i < count; i++) {
		trend_draw_stats_row(pg, l, &rows[i], y);
		y += l->line;
	}
	return y;
}

/* How long, how much of it with a signal, what the last mark changed and the settings
 * used, from y; returns where they end */
static double trend_draw_stats_notes(
	const struct trend_page *pg, const struct trend_tables *l, double y)
{
	cairo_t *c = pg->c;
	const struct trend *t = pg->t;
	const double elapsed = trend_elapsed(t);
	const double coverage =
		elapsed > 0 ? fmin(100, t->count * TREND_INTERVAL_S * 100.0 / elapsed) : 100;
	char s[96], d[32];
	format_duration(d, sizeof(d), elapsed);
	cairo_set_font_size(c, pg->font * 0.8);
	render_set_rgb(c, pg->th->axis, 0.7);
	/* TRANSLATORS: Trend page. %s is a duration such as 2:15:03, the number is a percentage */
	snprintf(s, sizeof(s),
		t->full ? _("%s since the start, %.0f %% with signal (100 h limit reached)")
			: _("%s since the start, %.0f %% with signal"),
		d, coverage);
	trend_text(c, l->x + 4, y, 0, s);
	y += l->line * 0.85;
	if(t->mark_count) {
		trend_draw_since_mark(c, t, l->x + 4, y, l->w - 4);
		y += l->line * 0.85;
	}
	/* TRANSLATORS: Trend page: the settings used for the readings. "cal" is the calibration value and stays as is */
	snprintf(s, sizeof(s), _("%d bph, lift angle %.0f\xC2\xB0, cal %+.1f s/d"), t->bph, t->la,
		t->cal / 10.0);
	trend_text(c, l->x + 4, y, 0, s);
	return y + l->line * 1.2;
}

/* The tables, from the top; returns where they end */
static double trend_draw_tables(const struct trend_page *pg)
{
	cairo_t *c = pg->c;
	const double font = pg->font, top = font + 4;
	const struct trend_tables l = trend_tables_layout(pg->t, pg->width, font, pg->o->compact);
	trend_draw_stats_heads(pg, &l, top);
	double y = trend_draw_stats_rows(pg, &l, top + l.line);
	y = trend_draw_stats_notes(pg, &l, y);

	// Per position, if positions were set: beside the statistics or under them
	if(l.beside) return fmax(y, trend_draw_positions(c, pg->th, pg->t, font, &l, top));
	if(trend_set_positions(pg->t)) return trend_draw_positions(c, pg->th, pg->t, font, &l, y);
	cairo_set_font_size(c, font * 0.8);
	render_set_rgb(c, pg->th->axis, 0.6);
	trend_text(c, l.x + 4, y, 0,
		_("Set the watch position to also get statistics per position."));
	return y + l.line * 1.2;
}

/* The three graphs on their shared time axis */
struct trend_graphs {
	struct trend_time_axis axis;
	struct trend_graph rate, amp, be;
	struct trend_zones zones; // with marks, the averages are of the stretches between them
};

/* The three graphs one under the other between top and bottom, with their scales: fixed
 * or the smallest round ones that hold the readings shown */
static void trend_graphs_layout(
	const struct trend_page *pg, struct trend_graphs *gs, double top, double bottom)
{
	const struct render_theme *th = pg->th;
	const double font = pg->font;
	const double graph_height = (bottom - top) / 3;
	const double split1 = top + graph_height;
	const double split2 = top + 2 * graph_height;
	struct trend_plot_ranges ranges;
	render_trend_time_axis(pg->t, pg->width, pg->o, &gs->axis);
	trend_get_plot_ranges(pg->t, gs->axis.t0, gs->axis.t1, pg->o->rate_range, pg->o->be_range,
		&ranges);
	gs->rate = (struct trend_graph){TREND_SERIES_RATE, top + font * 1.2, split1 - font * 0.5,
		-ranges.rate_max, ranges.rate_max, th->rate};
	// The amplitude scale is expanded for readings below the usual 120 degrees
	gs->amp = (struct trend_graph){TREND_SERIES_AMPLITUDE, split1 + font * 1.2,
		split2 - font * 0.5, (int)ranges.amp_min, 360, th->amp};
	gs->be = (struct trend_graph){
		TREND_SERIES_BEAT_ERROR, split2 + font * 1.2, bottom, 0, ranges.be_max, th->be};
}

/* Settling after a position change: kept, but tinted and not in the statistics */
static void trend_draw_settling(const struct trend_page *pg, const struct trend_graphs *gs)
{
	const struct trend_time_axis *a = &gs->axis;
	const double half = TREND_INTERVAL_S / 2.0;
	const double w = fmax(1, TREND_INTERVAL_S / (a->t1 - a->t0) * a->gw);
	render_set_rgb(pg->c, pg->th->toc, 0.14);
	for(int i = 0; i < pg->t->count; i++) {
		const struct trend_sample *s = &pg->t->samples[i];
		if(!s->settling || s->t + half < a->t0 || s->t - half > a->t1) continue;
		cairo_rectangle(pg->c, time_x(a, s->t - half), gs->rate.top, w,
			gs->be.bottom - gs->rate.top);
	}
	cairo_fill(pg->c);
}

/* The range chosen on screen to delete its readings (TG-45): the whole height */
static void trend_draw_selection(const struct trend_page *pg, const struct trend_graphs *gs)
{
	const struct trend_time_axis *axis = &gs->axis;
	const struct trend_render_options *o = pg->o;
	cairo_t *c = pg->c;
	if(!o->selection) return;
	const double a = fmax(axis->t0, fmin(o->selection_t0, o->selection_t1));
	const double b = fmin(axis->t1, fmax(o->selection_t0, o->selection_t1));
	if(b < a) return;
	const double xa = time_x(axis, a);
	const double xb = fmax(xa + 1, time_x(axis, b));
	cairo_rectangle(c, xa, gs->rate.top, xb - xa, gs->be.bottom - gs->rate.top);
	render_set_rgb(c, pg->th->axis, 0.2);
	cairo_fill_preserve(c);
	cairo_set_line_width(c, pg->th->line_scale);
	render_set_rgb(c, pg->th->axis, 0.8);
	cairo_stroke(c);
}

/* What is under the grid and the curves */
static void trend_draw_backgrounds(const struct trend_page *pg, const struct trend_graphs *gs)
{
	cairo_save(pg->c);
	cairo_rectangle(pg->c, gs->axis.gx, gs->rate.top, gs->axis.gw,
		gs->be.bottom - gs->rate.top);
	cairo_clip(pg->c);
	trend_draw_settling(pg, gs);
	trend_draw_selection(pg, gs);
	cairo_restore(pg->c);
}

/* A round step giving labels at least 5 characters apart */
static int trend_time_step(const struct trend_time_axis *a, double font)
{
	static const int steps[] = {
		10, 30, 60, 120, 300, 600, 900, 1800, 3600, 7200, 10800, 21600, 43200, 86400, 0};
	for(int i = 0; steps[i]; i++)
		if((a->t1 - a->t0) / steps[i] <= a->gw / (font * 4.5)) return steps[i];
	return 86400;
}

static void graph_vline(cairo_t *c, const struct trend_graph *g, double x)
{
	cairo_move_to(c, x, g->top);
	cairo_line_to(c, x, g->bottom);
}

/* Time grid and labels */
static void trend_draw_time_grid(const struct trend_page *pg, const struct trend_graphs *gs)
{
	cairo_t *c = pg->c;
	const struct trend_time_axis *a = &gs->axis;
	const int step = trend_time_step(a, pg->font);
	cairo_set_font_size(c, pg->font * 0.8);
	cairo_set_line_width(c, pg->th->line_scale);
	for(double tm = ceil(a->t0 / step) * step; tm <= a->t1 + 1e-6; tm += step) {
		char d[32];
		const double x = round(time_x(a, tm)) + .5;
		graph_vline(c, &gs->rate, x);
		graph_vline(c, &gs->amp, x);
		graph_vline(c, &gs->be, x);
		theme_axis_style(c, pg->th, 0);
		cairo_stroke(c);
		set_dotted(c, 0);
		format_duration(d, sizeof(d), tm);
		render_set_rgb(c, pg->th->axis, 0.7);
		trend_text(c, x, pg->height - 4, 0.5, d);
	}
}

/* The horizontal lines of a graph: every 60 degrees of amplitude, four steps in the others */
static void trend_draw_value_grid(
	const struct trend_page *pg, const struct trend_time_axis *a, const struct trend_graph *g)
{
	const int is_rate = g->series == TREND_SERIES_RATE;
	const double step =
		g->series == TREND_SERIES_AMPLITUDE ? 60 : (g->max - g->min) / 4;
	cairo_set_font_size(pg->c, pg->font * 0.8);
	for(int i = 0; g->min + i * step <= g->max; i++) {
		const double v = g->min + i * step;
		trend_hline(pg, a, g, v, is_rate && v != 0 ? "%+g" : "%g");
	}
}

/* The scale, the averages, the curve and the title of a graph; cols is room for its columns */
static void trend_draw_graph(const struct trend_page *pg, const struct trend_graphs *gs,
	const struct trend_graph *g, struct trend_column *cols, int max_cols)
{
	char s[96];
	trend_draw_value_grid(pg, &gs->axis, g);
	trend_draw_averages(pg->c, pg->th, &gs->zones, &gs->axis, g);
	int n = trend_columns(pg->t, &gs->axis, g->series, cols, max_cols);
	int off = trend_draw_series(pg->c, pg->th, &gs->axis, g, cols, n);
	trend_average_title(s, sizeof(s), pg->t, g->series, gs->zones.n);
	trend_graph_title(pg, &gs->axis, g, s, off);
}

/* Position changes: a line through all three graphs, with the new position */
static void trend_draw_position_changes(const struct trend_page *pg, const struct trend_graphs *gs)
{
	cairo_t *c = pg->c;
	const struct trend_time_axis *a = &gs->axis;
	int previous = -1;
	cairo_set_font_size(c, pg->font * 0.8);
	cairo_set_line_width(c, pg->th->line_scale);
	for(int i = 0; i < pg->t->count; i++) {
		const struct trend_sample *s = &pg->t->samples[i];
		if(s->t < a->t0 || s->t > a->t1 || s->position == previous) continue;
		const double x = round(time_x(a, s->t)) + .5;
		if(previous >= 0) {
			cairo_move_to(c, x, gs->rate.top);
			cairo_line_to(c, x, gs->be.bottom);
			render_set_rgb(c, pg->th->toc, 0.8);
			cairo_stroke(c);
		}
		const char *code = watch_position_code(s->position);
		if(code || previous >= 0) {
			render_set_rgb(c, pg->th->toc, 1);
			trend_text(c, x + 3, gs->rate.top + pg->font, 0, code ? code : "\xE2\x80\x94");
		}
		previous = s->position;
	}
}

/* Marks of events (adjustment, winding, notes): a dotted line through the three
 * graphs with their label, in two rows under the codes of the positions so that
 * close ones do not cover each other */
static void trend_draw_marks(const struct trend_page *pg, const struct trend_graphs *gs)
{
	cairo_t *c = pg->c;
	const struct trend_time_axis *a = &gs->axis;
	const double font = pg->font;
	set_dotted(c, 1);
	for(int i = 0; i < pg->t->mark_count; i++) {
		const struct trend_mark *m = &pg->t->marks[i];
		if(m->t < a->t0 || m->t > a->t1) continue;
		const double x = round(time_x(a, m->t)) + .5;
		cairo_move_to(c, x, gs->rate.top);
		cairo_line_to(c, x, gs->be.bottom);
		render_set_rgb(c, pg->th->text, 0.7);
		cairo_stroke(c);
		char s[96];
		mark_label(s, sizeof(s), m, MARK_LABEL_CHARS);
		// On a patch of the background, so that the curves under it do not hide it
		const double y = gs->rate.top + font * (2.1 + (i % 2));
		cairo_text_extents_t e;
		cairo_text_extents(c, s, &e);
		set_dotted(c, 0);
		cairo_rectangle(c, x + 1, y - font * 0.8, e.x_advance + 4, font);
		render_set_rgb(c, pg->th->background, 0.85);
		cairo_fill(c);
		set_dotted(c, 1);
		render_set_rgb(c, pg->th->text, 0.9);
		trend_text(c, x + 3, y, 0, s);
	}
	set_dotted(c, 0);
}

/* The three graphs between top and bottom */
static void trend_draw_graphs(const struct trend_page *pg, double top, double bottom)
{
	struct trend_graphs gs = {.zones = {.t = pg->t}};
	trend_graphs_layout(pg, &gs, top, bottom);
	const int max_cols = (int)gs.axis.gw * 4 + 16;
	struct trend_column *cols = malloc(max_cols * sizeof(*cols));
	if(!cols) return;
	if(pg->t->mark_count) gs.zones.n = trend_zones(pg->t, &gs.zones.z);

	const struct trend_graph *const graphs[] = {&gs.rate, &gs.amp, &gs.be};
	trend_draw_backgrounds(pg, &gs);
	trend_draw_time_grid(pg, &gs);
	for(size_t i = 0; i < G_N_ELEMENTS(graphs); i++)
		trend_draw_graph(pg, &gs, graphs[i], cols, max_cols);
	trend_draw_position_changes(pg, &gs);
	trend_draw_marks(pg, &gs);
	// Over the lines and the curves
	for(size_t i = 0; i < G_N_ELEMENTS(graphs); i++)
		trend_draw_zone_numbers(pg->c, pg->th, pg->font, &gs.zones, &gs.axis, graphs[i]);
	free(gs.zones.z);
	free(cols);
}

/* The Trend page in a width x height area at the origin of c: the statistics
 * since the start and per position, then the rate, amplitude and beat error
 * graphs on a shared time axis (each part only if asked for in o->sections) */
void render_trend(cairo_t *c, double width, double height, const struct trend *t,
	const struct trend_render_options *o, const struct render_theme *th)
{
	const double font = o->font > 0 ? o->font : 12;
	const struct trend_page pg = {c, th, t, o, width, height, font};
	cairo_save(c);
	cairo_rectangle(c, 0, 0, width, height);
	cairo_clip(c);
	render_set_rgb(c, th->background, 1);
	cairo_paint(c);
	cairo_set_line_width(c, th->line_scale);
	if(!t || !t->count) {
		trend_draw_empty(&pg);
	} else {
		double top = font * 0.5; // graphs only: they start at the top
		const double bottom = height - (font + 6);
		if(o->sections & TREND_RENDER_STATS) top = trend_draw_tables(&pg);
		// Without enough room they are left out (the screen scrolls, see
		// render_trend_min_height)
		if((o->sections & TREND_RENDER_GRAPHS) &&
			bottom - top >= TREND_GRAPHS_MIN_FONTS * font)
			trend_draw_graphs(&pg, top, bottom);
	}
	cairo_restore(c);
}
