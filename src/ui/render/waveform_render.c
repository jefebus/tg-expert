/*
    tg-expert
    Copyright (C) 2015 Marcello Mamino
    Copyright (C) 2026 jefebus

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 2 as
    published by the Free Software Foundation.
*/

/* TG-31: the averaged waveforms of a snapshot (tic, toc and full period),
 * drawn from the snapshot alone, so that the screen (output_panel.c) and the
 * PDF report share them. The averaged sound shown is that of the snapshot's
 * own analysis window: it is not an average of a whole test. */

#include "tg.h"

#define ALPHA_STALE 0.4 // a stale reading keeps its colour, faded
#define ALPHA_BAND 0.18 // tic / toc windows in the period panel

static void set_dotted(cairo_t *c, int dotted)
{
	static const double dots[2] = {2, 4};
	if(dotted)
		cairo_set_dash(c, dots, 2, 0);
	else
		cairo_set_dash(c, NULL, 0, 0);
}

static void axis_style(cairo_t *c, const struct render_theme *th, struct render_rgb col, int major)
{
	render_set_rgb(c, col, major ? th->axis_major_alpha : th->axis_minor_alpha);
	set_dotted(c, !major);
}

static void signal_color(cairo_t *c, struct render_rgb col, int stale)
{
	render_set_rgb(c, col, stale ? ALPHA_STALE : 1);
}

/* On screen, lines sit on pixel centres to stay sharp; in a document the
 * coordinates are kept exact */
static double snap(const struct render_theme *th, double v)
{
	return th->id == RENDER_SCREEN ? round(v) + .5 : v;
}

/* The middle line: on screen, the pixel row the panels always used */
static double half(const struct render_theme *th, double height)
{
	return th->id == RENDER_SCREEN ? floor(height / 2) + .5 : height / 2;
}

/* On screen, a whole pixel */
static double screen_round(const struct render_theme *th, double v)
{
	return th->id == RENDER_SCREEN ? round(v) : v;
}

/* The last row or column of a panel where a line is seen */
static double far_edge(const struct render_theme *th, double size)
{
	return size - (th->id == RENDER_SCREEN ? .5 : 0);
}

/* A panel without a waveform: the middle line alone */
static void draw_flat_line(
	cairo_t *c, const struct render_theme *th, double width, double height)
{
	cairo_move_to(c, snap(th, 0), half(th, height));
	cairo_line_to(c, far_edge(th, width), half(th, height));
	render_set_rgb(c, th->axis, ALPHA_STALE);
	cairo_stroke(c);
}

static double amplitude_to_time(double lift_angle, double amp)
{
	return asin(lift_angle / (2 * amp)) / M_PI;
}

/* A stretch of the folded waveform, in samples; it may go beyond the ends of the period */
struct waveform_range {
	double from, to;
};

/* The largest value of the count samples from a position of the folded waveform */
static float folded_peak(const struct processing_buffers *p, double from, int count)
{
	float v = 0;
	for(int k = 0; k < count; k++) {
		double x = fmod(from + k, p->period);
		if(x < 0) x += p->period;
		int j = (int)floor(x);
		if(j >= 0 && j < p->sample_count && p->waveform[j] > v) v = p->waveform[j];
	}
	return v;
}

/* The envelope of a range of the folded waveform, mirrored around the middle line, as
 * one closed path. Each column takes the largest value of the samples it covers, so that
 * no peak is lost when there are more samples than columns. */
static void waveform_path(cairo_t *c, const struct render_theme *th, struct waveform_range range,
	const struct processing_buffers *p, double width, double height)
{
	int columns = (int)ceil(width);
	if(columns < 1 || p->period <= 0 || p->waveform_max <= 0) return;
	double per_column = (range.to - range.from) / columns;
	double *ys = malloc(columns * sizeof(*ys));
	if(!ys) return;
	const int count = per_column > 1 ? (int)ceil(per_column) : 1;
	for(int i = 0; i < columns; i++) {
		float v = folded_peak(p, range.from + i * per_column, count);
		ys[i] = screen_round(th, v * 0.4 / p->waveform_max * height);
	}
	double mid = half(th, height);
	cairo_move_to(c, .5 * width / columns, mid - ys[0]);
	for(int i = 1; i < columns; i++)
		cairo_line_to(c, (i + .5) * width / columns, mid - ys[i]);
	for(int i = columns - 1; i >= 0; i--)
		cairo_line_to(c, (i + .5) * width / columns, mid + ys[i]);
	free(ys);
}

/* A time axis: from left ms, span ms wide */
struct ms_axis {
	double left, span;
};

/* The step of the labelled lines: a round one giving at most ~10 labels */
static int ms_major_step(double span_ms)
{
	static const int majors[] = {5, 10, 20, 25, 50, 100, 200, 250, 500, 0};
	for(int i = 0; majors[i]; i++)
		if(span_ms / majors[i] <= 10) return majors[i];
	return 1000;
}

/* The column of a time; 0 if it is on the edges or beyond them */
static int ms_axis_x(const struct ms_axis *axis, double ms, double width, double *x)
{
	*x = (ms - axis->left) * width / axis->span;
	return !(*x <= 0 || *x >= width);
}

/* Vertical grid with ms labels. Major (solid, labelled) lines use a round step; minor
 * (dotted) lines divide each major step in 5. */
static void draw_ms_axis(cairo_t *c, const struct render_theme *th, double width, double height,
	double font, const struct ms_axis *axis)
{
	if(axis->span <= 0 || width <= 0) return;
	const double minor = ms_major_step(axis->span) / 5.0;
	const long k0 = (long)ceil(axis->left / minor);
	const long k1 = (long)floor((axis->left + axis->span) / minor);
	double x;

	cairo_set_line_width(c, th->line_scale);
	for(long k = k0; k <= k1; k++) {
		if(!ms_axis_x(axis, k * minor, width, &x)) continue;
		cairo_move_to(c, snap(th, x), snap(th, 0));
		cairo_line_to(c, snap(th, x), far_edge(th, height));
		axis_style(c, th, th->axis, !(k % 5));
		cairo_stroke(c);
	}
	set_dotted(c, 0);

	cairo_set_font_size(c, font);
	cairo_text_extents_t extents;
	cairo_text_extents(c, "ms", &extents);
	const double unit_x = width - extents.x_advance - font / 4;

	render_set_rgb(c, th->axis, 1);
	for(long k = k0; k <= k1; k++) {
		if(k % 5 || !ms_axis_x(axis, k * minor, width, &x)) continue;
		char s[32];
		snprintf(s, sizeof(s), "%ld", lround(k * minor));
		cairo_text_extents(c, s, &extents);
		// keep labels clear of the "ms" unit at the right edge
		if(round(x) + font / 4 + extents.x_advance > unit_x - font / 2) continue;
		cairo_move_to(c, round(x) + font / 4, height - font / 2);
		cairo_show_text(c, s);
	}

	cairo_move_to(c, unit_x, height - font / 2);
	cairo_show_text(c, "ms");
}

/* The 0 ms of the tic or toc, in samples before its reference: the mean of the falls
 * (beat_zero.c), or the reference itself in older files */
static double beat_zero(const struct processing_buffers *p, int is_toc)
{
	if(!p || !p->zero_set) return 0;
	return is_toc ? p->toc_zero : p->tic_zero;
}

/* The tic or toc panel while it is drawn. The time runs to the right in ms, 0 at the
 * zero of the beat (see beat_zero()). */
struct beat_panel {
	cairo_t *c;
	double width, height;
	const struct snapshot *snst;
	const struct processing_buffers *p; // NULL: no waveform, only the scales
	const struct waveform_options *o;
	const struct render_theme *th;
	int is_toc;
	int negative_span, total_span; // ms shown before the zero, and in all
	double zero;		       // samples before the reference
	double pulse, fall_offset;     // of the detected lift, in samples before the reference
	double ms;		       // samples in one
};

static struct beat_panel beat_panel_init(cairo_t *c, double width, double height,
	const struct snapshot *snst, const struct waveform_options *o,
	const struct render_theme *th)
{
	struct beat_panel b = {.c = c, .width = width, .height = height, .snst = snst, .o = o, .th = th};
	const struct processing_buffers *p = snst->rate_only ? NULL : snst->pb;
	b.p = p;
	b.is_toc = o->kind == WAVEFORM_TOC;
	b.negative_span = o->negative_span > 0 ? o->negative_span : NEGATIVE_SPAN;
	b.total_span = b.negative_span + POSITIVE_SPAN;
	b.zero = beat_zero(p, b.is_toc);
	b.ms = 0.001 * snst->sample_rate;
	if(p) {
		b.pulse = b.is_toc ? p->toc_pulse : p->tic_pulse;
		b.fall_offset = b.is_toc ? p->toc_fall_offset : p->tic_fall_offset;
	}
	return b;
}

/* ms between the labelled lines: at least 40 px apart on screen; in a document, in
 * proportion to the text size */
static int beat_major_step(const struct beat_panel *b)
{
	static const int steps[] = {5, 10, 20, 25, 50, 100, 200, 500};
	const double min_gap = b->th->id == RENDER_SCREEN ? 40 : 40 * b->o->font / 12;
	int step = 0;
	while(step < (int)G_N_ELEMENTS(steps) - 1 &&
		steps[step] * b->width / b->total_span < min_gap)
		step++;
	return steps[step];
}

/* The column of a whole number of ms from the zero */
static double beat_ms_x(const struct beat_panel *b, int ms)
{
	double x = (b->negative_span + ms) * b->width / b->total_span;
	return b->th->id == RENDER_SCREEN ? (int)x : x;
}

/* A text at the right end of a scale */
static void draw_unit(const struct beat_panel *b, const char *unit, double y)
{
	cairo_text_extents_t extents;
	cairo_text_extents(b->c, unit, &extents);
	cairo_move_to(b->c, b->width - extents.x_advance - b->o->font / 4, y);
	cairo_show_text(b->c, unit);
}

/* Time axis, in the bottom half */
static void draw_beat_time_axis(const struct beat_panel *b)
{
	cairo_t *c = b->c;
	const double font = b->o->font;
	const int major = beat_major_step(b), minor = major / 5;
	for(int i = -(b->negative_span / minor) * minor; i < POSITIVE_SPAN; i += minor) {
		if(i <= -b->negative_span) continue;
		const double x = snap(b->th, beat_ms_x(b, i));
		cairo_move_to(c, x, half(b->th, b->height));
		cairo_line_to(c, x, far_edge(b->th, b->height));
		axis_style(c, b->th, b->th->axis, !(i % major));
		cairo_stroke(c);
	}
	set_dotted(c, 0);
	render_set_rgb(c, b->th->axis, 1);
	for(int i = -(b->negative_span / major) * major; i < POSITIVE_SPAN; i += major) {
		if(i <= -b->negative_span) continue;
		char s[16];
		snprintf(s, sizeof(s), "%d", i);
		cairo_move_to(c, beat_ms_x(b, i) + font / 4, b->height - font / 2);
		cairo_show_text(c, s);
	}
	draw_unit(b, "ms", b->height - font / 2);
}

/* The column of an amplitude; 0 if it is out of the panel. The scale starts at the zero;
 * without one, at the fall. */
static int beat_amplitude_x(const struct beat_panel *b, int amp, double *x)
{
	const struct snapshot *s = b->snst;
	const double period = b->p ? b->p->period / s->sample_rate : 7200. / s->guessed_bph;
	const double scale_ms = b->p && !b->p->zero_set && s->sample_rate > 0
		? 1000 * b->fall_offset / s->sample_rate
		: 0;
	const double t = period * amplitude_to_time(s->la, amp);
	*x = b->width * (b->negative_span - scale_ms - 1000 * t) / b->total_span;
	if(*x < 0 || *x >= b->width) return 0;
	*x = screen_round(b->th, *x);
	return 1;
}

/* Amplitude scale, in the top half: solid every 50 deg, dotted every 10 deg */
static void draw_beat_amplitude_scale(const struct beat_panel *b)
{
	cairo_t *c = b->c;
	const double font = b->o->font;
	double x;
	for(int i = 10; i < 360; i += 10) {
		if(2 * i < b->snst->la || !beat_amplitude_x(b, i, &x)) continue;
		cairo_move_to(c, snap(b->th, x), snap(b->th, 0));
		cairo_line_to(c, snap(b->th, x), half(b->th, b->height));
		axis_style(c, b->th, b->th->amp, !(i % 50));
		cairo_stroke(c);
	}
	set_dotted(c, 0);

	double last_x = 0;
	render_set_rgb(c, b->th->amp, 1);
	for(int i = 50; i < 360; i += 50) {
		if(!beat_amplitude_x(b, i, &x) || !(x > last_x)) continue;
		char s[16];
		cairo_text_extents_t extents;
		snprintf(s, sizeof(s), "%d", i);
		cairo_move_to(c, x + font / 4, font * 3 / 2);
		cairo_show_text(c, s);
		cairo_text_extents(c, s, &extents);
		last_x = x + font / 4 + extents.x_advance;
	}
	draw_unit(b, "deg", font * 3 / 2);
}

static double waveform_peak(const float *waveform, int count)
{
	double peak = 0.0;
	for(int i = 0; i < count; i++) {
		const double v = fabs(waveform[i]);
		if(v > peak) peak = v;
	}
	return peak;
}

/* The smooth waveform between samples from and to of the period */
static void draw_smooth_curve(const struct beat_panel *b, double from, double to, double gain)
{
	cairo_t *c = b->c;
	const int n = b->p->smooth_count;
	const double mid = half(b->th, b->height);
	const int first = (int)ceil(from);
	cairo_set_source_rgb(c, .3, 1, .7);
	for(int s = first; s <= (int)floor(to); s++) {
		int j = s % n;
		if(j < 0) j += n;
		double x = (s - from) * b->width / (to - from);
		double y = mid - gain * b->p->smooth_waveform[j];
		if(s == first)
			cairo_move_to(c, x, y);
		else
			cairo_line_to(c, x, y);
	}
	cairo_stroke(c);
}

static void draw_threshold(const struct beat_panel *b, double threshold_height)
{
	static const double dash[] = {4, 3};
	const double y = half(b->th, b->height) - threshold_height;
	cairo_set_dash(b->c, dash, 2, 0);
	cairo_set_source_rgb(b->c, 1, .65, .2);
	cairo_move_to(b->c, 0, y);
	cairo_line_to(b->c, b->width, y);
	cairo_stroke(b->c);
}

/* On screen, the smooth waveform the amplitude is taken from and, in the debug view, its
 * threshold, on the same vertical scale */
static void draw_amplitude_detection(const struct beat_panel *b, double from, double to)
{
	const struct processing_buffers *p = b->p;
	const struct waveform_options *o = b->o;
	const int show_smooth = !o->debug_view || o->show_amp_smooth;
	const int show_threshold = o->debug_view && o->show_amp_threshold;
	if(b->th->id != RENDER_SCREEN || !(show_smooth || show_threshold)) return;
	if(!p->smooth_waveform || p->smooth_count <= 0 || !(to > from)) return;
	const double peak = waveform_peak(p->smooth_waveform, p->smooth_count);
	const double gain = peak > 0.0 ? 0.35 * b->height / peak : 0.0;
	cairo_save(b->c);
	cairo_set_line_width(b->c, b->th->line_scale);
	cairo_set_dash(b->c, NULL, 0, 0);
	if(show_smooth) draw_smooth_curve(b, from, to, gain);
	if(show_threshold && p->trace && p->trace->threshold_valid)
		draw_threshold(b, gain * p->trace->threshold);
	cairo_restore(b->c);
}

/* The column of a point of the sound, in samples before the reference of the beat */
static double beat_offset_x(const struct beat_panel *b, double offset)
{
	return (b->negative_span - (offset - b->zero) / b->ms) * b->width / b->total_span;
}

static void draw_pulse_line(const struct beat_panel *b, double offset, struct render_rgb col)
{
	const double x = screen_round(b->th, beat_offset_x(b, offset));
	cairo_move_to(b->c, x, 1);
	cairo_line_to(b->c, x, b->height - 1);
	signal_color(b->c, col, b->snst->is_old);
	cairo_stroke(b->c);
}

/* An arrow head at x, pointing left (direction 1) or right (-1) */
static void arrow_head(cairo_t *c, double x, double y, double size, int direction)
{
	cairo_move_to(c, x + direction * size, y - size);
	cairo_line_to(c, x, y);
	cairo_line_to(c, x + direction * size, y + size);
}

/* The detected lift as an interval, in ms and as the amplitude it gives (debug view) */
static void draw_amplitude_interval(const struct beat_panel *b)
{
	cairo_t *c = b->c;
	const double x0 = beat_offset_x(b, b->pulse);
	const double x1 = beat_offset_x(b, b->fall_offset);
	const double y = b->height * .78;
	const double arrow = MIN(5, (x1 - x0) / 3);
	const double lift = b->pulse - b->fall_offset;
	const double amp = b->snst->la * .5 / sin(M_PI * lift / b->p->period);
	char text[64];
	cairo_text_extents_t extents;
	snprintf(text, sizeof(text), "%.2f ms / %.1f deg", lift / b->ms, amp);
	cairo_save(c);
	cairo_set_source_rgb(c, 1, .31, .82);
	cairo_set_line_width(c, 2);
	cairo_move_to(c, x0, y);
	cairo_line_to(c, x1, y);
	arrow_head(c, x0, y, arrow, 1);
	arrow_head(c, x1, y, arrow, -1);
	cairo_stroke(c);
	cairo_set_font_size(c, b->o->font);
	cairo_text_extents(c, text, &extents);
	cairo_move_to(c, MAX(0, MIN(b->width - extents.width, (x0 + x1 - extents.width) / 2)),
		y - 6);
	cairo_show_text(c, text);
	cairo_restore(c);
}

/* The averaged sound of the beat and what was detected in it */
static void draw_beat_sound(const struct beat_panel *b)
{
	cairo_t *c = b->c;
	const struct processing_buffers *p = b->p;
	const struct render_theme *th = b->th;
	const double offset = (b->is_toc ? p->toc : p->tic) - b->zero;
	const double from = offset - b->ms * b->negative_span;
	const double to = offset + b->ms * POSITIVE_SPAN;

	if(!b->o->debug_view || b->o->show_folded) {
		waveform_path(c, th, (struct waveform_range){from, to}, p, b->width, b->height);
		cairo_set_line_width(c, th->line_scale);
		signal_color(c, b->is_toc ? th->toc : th->tic, b->snst->is_old);
		cairo_stroke_preserve(c);
		cairo_fill(c);
	}
	draw_amplitude_detection(b, from, to);
	if(b->pulse > 0 && b->ms > 0) {
		cairo_set_line_width(c, 2 * th->line_scale);
		draw_pulse_line(b, b->pulse, th->rate);
		draw_pulse_line(b, b->fall_offset, th->amp);
		if(th->id == RENDER_SCREEN && b->o->show_amp_interval &&
			b->pulse > b->fall_offset && p->period > 0)
			draw_amplitude_interval(b);
	}
}

/* Tic or toc panel: the averaged sound of one beat, the amplitude scale on
 * top, the ms axis below and the detected lift pulse */
static void render_beat(cairo_t *c, double width, double height, const struct snapshot *snst,
	const struct waveform_options *o, const struct render_theme *th)
{
	const struct beat_panel b = beat_panel_init(c, width, height, snst, o, th);
	cairo_set_font_size(c, o->font);
	cairo_set_line_width(c, th->line_scale);
	draw_beat_time_axis(&b);
	draw_beat_amplitude_scale(&b);
	if(b.p)
		draw_beat_sound(&b);
	else
		draw_flat_line(c, th, width, height);
}

/* Full period panel: tic and toc, with their windows tinted */
static void render_period(cairo_t *c, double width, double height, const struct snapshot *snst,
	const struct waveform_options *o, const struct render_theme *th)
{
	const struct processing_buffers *p = snst->rate_only ? NULL : snst->pb;
	int old = snst->is_old;
	double tic = 0, toc, a = 0, b = 0;
	int negative_span = o->negative_span > 0 ? o->negative_span : NEGATIVE_SPAN;

	if(p) {
		tic = p->tic - beat_zero(p, 0);
		toc = (p->tic < p->toc ? p->toc : p->toc + p->period) - beat_zero(p, 1);
		a = (tic + toc) / 2 - p->period / 2;
		b = (tic + toc) / 2 + p->period / 2;
		double before = negative_span * .001 * snst->sample_rate;
		double after = POSITIVE_SPAN * .001 * snst->sample_rate;

		cairo_rectangle(c, (tic - a - before) * width / p->period, 0,
			(before + after) * width / p->period, height);
		render_set_rgb(c, th->tic, ALPHA_BAND); // tic window
		cairo_fill(c);

		cairo_rectangle(c, (toc - a - before) * width / p->period, 0,
			(before + after) * width / p->period, height);
		render_set_rgb(c, th->toc, ALPHA_BAND); // toc window
		cairo_fill(c);
	}

	// Time axis in ms, 0 at the tic (same convention as the tic/toc panels)
	double sr = snst->sample_rate > 0 ? snst->sample_rate : snst->nominal_sr;
	double span_ms = p ? 1000. * p->period / sr : 1000. * 7200. / snst->guessed_bph;
	const struct ms_axis axis = {p ? 1000. * (a - tic) / sr : 0, span_ms};
	draw_ms_axis(c, th, width, height, o->font, &axis);

	cairo_set_line_width(c, th->line_scale);
	if(p) {
		waveform_path(c, th, (struct waveform_range){a, b}, p, width, height);
		signal_color(c, th->wave, old);
		cairo_stroke_preserve(c);
		cairo_fill(c);
	} else
		draw_flat_line(c, th, width, height);
}

/* One item of the waveform legend: a filled swatch or a line, then its text */
struct legend_item {
	int line;
	struct render_rgb col;
	double alpha;
	const char *text;
};

/* The measures of an item, for a text of size 1 */
#define LEGEND_SWATCH 1.4
#define LEGEND_PAD 0.4
#define LEGEND_GAP 1.5

static double legend_item_width(cairo_t *c, double font, const struct legend_item *item)
{
	cairo_text_extents_t e;
	cairo_text_extents(c, item->text, &e);
	return font * (LEGEND_SWATCH + LEGEND_PAD) + e.x_advance;
}

static void draw_legend_item(cairo_t *c, double x, double y, double font,
	const struct legend_item *item, const struct render_theme *th)
{
	double w = font * LEGEND_SWATCH, h = font * 0.7;
	cairo_new_path(c);
	render_set_rgb(c, item->col, item->alpha);
	if(item->line) {
		cairo_set_line_width(c, 2 * th->line_scale);
		cairo_move_to(c, x, y - h / 2);
		cairo_line_to(c, x + w, y - h / 2);
		cairo_stroke(c);
	} else {
		cairo_rectangle(c, x, y - h, w, h);
		cairo_fill(c);
	}
	render_set_rgb(c, th->text, 1);
	render_text(c, x + w + font * LEGEND_PAD, y, 0, item->text);
}

/* Legend of the waveform panels on one line from (x, y) (baseline), in the
 * colours of the theme. The text is made smaller if it does not fit in width:
 * its length depends on the language. */
void render_waveform_legend(
	cairo_t *c, const struct render_theme *th, double x, double y, double width, double font)
{
	const struct legend_item items[] = {
		/* TRANSLATORS: legend of the waveform graphs in the report: the first sound of a beat. Short */
		{0, th->tic, 1, _("tic")},
		/* TRANSLATORS: legend of the waveform graphs in the report: the second sound of a beat. Short */
		{0, th->toc, 1, _("toc")},
		/* TRANSLATORS: legend of the waveform graphs: the sound of a whole period (tic and toc). Short */
		{0, th->wave, 1, _("full period")},
		/* TRANSLATORS: legend of the waveform graphs: the line at the detected lift pulse. Short */
		{1, th->rate, 1, _("lift pulse")},
		/* TRANSLATORS: legend of the waveform graphs: the amplitude scale in degrees at the top. Short */
		{1, th->amp, th->axis_major_alpha, _("amplitude scale (deg)")},
	};
	const int count = G_N_ELEMENTS(items);
	cairo_save(c);
	cairo_set_font_size(c, font);
	double total = (count - 1) * font * LEGEND_GAP;
	for(int i = 0; i < count; i++)
		total += legend_item_width(c, font, &items[i]);
	if(total > width) {
		font *= width / total;
		cairo_set_font_size(c, font);
	}
	for(int i = 0; i < count; i++) {
		draw_legend_item(c, x, y, font, &items[i], th);
		x += legend_item_width(c, font, &items[i]) + font * LEGEND_GAP;
	}
	cairo_restore(c);
}

void render_waveform(cairo_t *c, double width, double height, const struct snapshot *s,
	const struct waveform_options *o, const struct render_theme *th)
{
	struct waveform_options opt = *o;
	if(opt.font <= 0) opt.font = 12;
	cairo_save(c);
	cairo_rectangle(c, 0, 0, width, height);
	cairo_clip(c);
	render_set_rgb(c, th->background, 1);
	cairo_paint(c);
	cairo_set_line_width(c, th->line_scale);
	if(s) {
		if(opt.kind == WAVEFORM_PERIOD)
			render_period(c, width, height, s, &opt, th);
		else
			render_beat(c, width, height, s, &opt, th);
	}
	cairo_restore(c);
}
