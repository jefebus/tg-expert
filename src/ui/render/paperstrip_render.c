/*
    tg-expert
    Copyright (C) 2015 Marcello Mamino
    Copyright (C) 2026 jefebus

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 2 as
    published by the Free Software Foundation.
*/

/* TG-31: the paperstrip of a snapshot, drawn from the snapshot and its
 * settings alone, so that the screen (output_panel.c) and the PDF report
 * share it. What only the live display has (centring the trace when it
 * appears, the filtered rate of the guide lines) is worked out by the caller
 * and passed in the options.
 *
 * Layout (agreed with the user): newest beats at the bottom, older ones move
 * up; amplitude and ms scales on top, the ms ruler mirrored so that a fast
 * watch leans right like "/"; the legend at the bottom. */

#include "tg.h"

#define ALPHA_STALE 0.4

/* Paperstrip zoom levels (trace_zoom). At 1x the window is PAPERSTRIP_WINDOW_MS
 * wide (PAPERSTRIP_WINDOW_MS_CAL in calibration), at 2x half of it, and so on. */
const double paperstrip_zoom_levels[] = {0.25, 0.5, 1, 2, 4, 8, 0};

/* The level nearest to a saved trace_zoom (older versions stored other factors) */
int paperstrip_zoom_index(double trace_zoom)
{
	double z = trace_zoom > 0 ? trace_zoom : 1.0;
	int best = 0;
	for(int i = 1; paperstrip_zoom_levels[i]; i++)
		if(fabs(log(paperstrip_zoom_levels[i] / z)) <
			fabs(log(paperstrip_zoom_levels[best] / z)))
			best = i;
	return best;
}

/* Beat period (a second in calibration) divided by the strip width. The width
 * is the same for every bph; beats wrap at its edges. It cannot be
 * wider than one beat, so at 0.25x a fast beat fills the strip. */
double paperstrip_zoom_factor(const struct snapshot *snst)
{
	double zoom = paperstrip_zoom_levels[paperstrip_zoom_index(snst->trace_zoom)];
	int bph = snst->guessed_bph > 0 ? snst->guessed_bph : (snst->bph ? snst->bph : DEFAULT_BPH);
	double period_ms = snst->calibrate ? 1000. : 3600000. / bph;
	double wanted_ms =
		(snst->calibrate ? PAPERSTRIP_WINDOW_MS_CAL : PAPERSTRIP_WINDOW_MS) / zoom;
	double n = period_ms / wanted_ms;
	return n < 1 ? 1 : n;
}

static void set_dotted(cairo_t *c, int dotted)
{
	static const double dots[2] = {2, 4};
	if(dotted)
		cairo_set_dash(c, dots, 2, 0);
	else
		cairo_set_dash(c, NULL, 0, 0);
}

static void axis_style(cairo_t *c, const struct render_theme *th, int major)
{
	render_set_rgb(c, th->axis, major ? th->axis_major_alpha : th->axis_minor_alpha);
	set_dotted(c, !major);
}

static void signal_color(cairo_t *c, struct render_rgb col, int stale)
{
	render_set_rgb(c, col, stale ? ALPHA_STALE : 1);
}

/* One legend entry: the marker in its colour, and the text */
struct legend_entry {
	enum {
		LEGEND_DOT,
		LEGEND_LINE,
		LEGEND_DASH
	} style;
	struct render_rgb col;
	const char *text;
};

/* Draws a legend entry at baseline y; returns where the next one starts. k is the size
 * of the markers: they keep their screen size in pixels, and in a document they follow
 * the text size. */
static double draw_legend_entry(cairo_t *c, const struct render_theme *th, double k, double x,
	double y, const struct legend_entry *entry)
{
	static const double dashes[2] = {4, 3};
	cairo_text_extents_t e;

	cairo_new_path(c);
	render_set_rgb(c, entry->col, 1);
	if(entry->style == LEGEND_DOT) {
		cairo_arc(c, x + 3 * k, y - 3.5 * k, 3 * k, 0, 2 * M_PI);
		cairo_fill(c);
		x += 10 * k;
	} else {
		cairo_set_line_width(c, 1.5 * th->line_scale);
		if(entry->style == LEGEND_DASH) cairo_set_dash(c, dashes, 2, 0);
		cairo_move_to(c, x, y - 3.5 * k);
		cairo_line_to(c, x + 16 * k, y - 3.5 * k);
		cairo_stroke(c);
		set_dotted(c, 0);
		x += 20 * k;
	}
	render_set_rgb(c, th->axis, 0.85);
	cairo_text_extents(c, entry->text, &e);
	cairo_move_to(c, x, y);
	cairo_show_text(c, entry->text);
	return x + e.x_advance + 14 * k;
}

/* The strip while it is drawn: what it shows and its layout, in units of the area */
struct strip {
	cairo_t *c;
	const struct snapshot *snst;
	const struct paperstrip_options *o;
	const struct render_theme *th;
	int width, height;
	int strip_width, left_margin, right_margin;
	double font;
	double plot_top, plot_bottom; // the data, between the scales and the legend
	double sweep;		      // samples of a beat (a second in calibration)
	double sample_rate;	      // of the vertical axis
	double zoom_factor;
	double row_samples; // samples in a unit of height
	double now;	    // the newest row, a whole number of sweeps
	double window_ms;   // width of the strip: a beat, or a second, divided by the zoom
	double ruler;	    // ms between the vertical lines
	double amp_min;	    // left end of the amplitude scale, in degrees
	int stopped;	    // no beats lately: drawn faded
};

#define STRIP_AMP_MAX 360.0 // right end of the amplitude scale, in degrees

/* The legend under the strip. It lists the rate guide only when it is drawn. */
static void draw_legend(const struct strip *st)
{
	const struct render_theme *th = st->th;
	const double font = st->font * 0.9;
	const double k = th->id == RENDER_SCREEN ? 1 : font / 10.8;
	struct legend_entry entries[4];
	int count = 0;
	if(st->snst->calibrate) {
		/* TRANSLATORS: legend of the paperstrip, short, shown in a narrow row */
		entries[count++] = (struct legend_entry){LEGEND_DOT, th->wave, _("reference tick")};
		const char *guide = st->snst->cal_estimate_available
			/* TRANSLATORS: legend of the paperstrip in calibration: lines with the slope of the provisional estimate. Short, shown in a narrow row */
			? _("estimate")
			/* TRANSLATORS: legend of the paperstrip, short, shown in a narrow row. "cal" is the calibration value and stays as is */
			: _("current cal");
		entries[count++] = (struct legend_entry){LEGEND_DASH, th->rate, guide};
	} else {
		/* TRANSLATORS: legend of the paperstrip: the first sound of a watch beat (tic-toc). Short, shown in a narrow row */
		entries[count++] = (struct legend_entry){LEGEND_DOT, th->tic, _("tic")};
		/* TRANSLATORS: legend of the paperstrip: the second sound of a watch beat (tic-toc). Short, shown in a narrow row */
		entries[count++] = (struct legend_entry){LEGEND_DOT, th->toc, _("toc")};
		/* TRANSLATORS: legend of the paperstrip, short, shown in a narrow row */
		entries[count++] = (struct legend_entry){LEGEND_LINE, th->amp, _("amplitude")};
		if(isfinite(st->o->guide_rate)) {
			/* TRANSLATORS: legend of the paperstrip: dashed guide line showing the rate. Short, shown in a narrow row */
			const char *guide = _("rate guide");
			entries[count++] = (struct legend_entry){LEGEND_DASH, th->rate, guide};
		}
	}
	cairo_save(st->c);
	cairo_set_font_size(st->c, font);
	double x = st->left_margin;
	for(int i = 0; i < count; i++)
		x = draw_legend_entry(st->c, th, k, x, st->height - 5, &entries[i]);
	cairo_restore(st->c);
}

static int events_valid(const struct snapshot *s)
{
	return s->events && s->events_count > 0 && s->events_wp >= 0 &&
		s->events_wp < s->events_count;
}

/* No beat in the last 5 s */
static int signal_stopped(const struct snapshot *s, uint64_t time)
{
	return events_valid(s) && s->events[s->events_wp] &&
		time > 5 * s->nominal_sr + s->events[s->events_wp];
}

static int strip_bph(const struct snapshot *s)
{
	if(s->guessed_bph > 0) return s->guessed_bph;
	return s->bph ? s->bph : DEFAULT_BPH;
}

/* The left end of the amplitude scale: 110 degrees, or 80 if a reading is below */
static double strip_amp_min(const struct snapshot *s)
{
	if(s->amp > 0 && s->amp < 110.0) return 80.0;
	for(int i = 0; s->amps && i < s->amps_count; i++)
		if(s->amps[i] > 0 && s->la * s->amps[i] < 110) return 80.0;
	return 110.0;
}

/* Time between the vertical lines, in ms. Normal mode: PAPERSTRIP_DIVISIONS equal
 * divisions, shared with the amplitude scale (25 deg each), so one set of grid lines
 * serves both. Calibration (no amplitude): the smallest round step giving at most 10
 * divisions. */
static double strip_ruler(double window_ms, int calibrate)
{
	static const double steps[] = {0.1, 0.2, 0.5, 1, 2, 5, 10, 20, 50, 100, 0};
	if(!calibrate) return window_ms / PAPERSTRIP_DIVISIONS;
	for(int i = 0; steps[i]; i++)
		if(window_ms / steps[i] <= 10) return steps[i];
	return 100;
}

static int positive(double x)
{
	return isfinite(x) && x > 0;
}

/* The measures that do not depend on the area; 0 if there is nothing to draw with them */
static int strip_scales(struct strip *st)
{
	const struct snapshot *s = st->snst;
	const double safe_sample_rate = s->sample_rate > 0 ? s->sample_rate : s->nominal_sr;
	const int bph = strip_bph(s);
	st->zoom_factor = paperstrip_zoom_factor(s);
	if(s->calibrate) {
		st->sweep = st->sample_rate = s->nominal_sr;
		st->window_ms = 1000. / st->zoom_factor;
	} else {
		st->sweep = safe_sample_rate * 3600. / bph;
		st->sample_rate = safe_sample_rate;
		st->window_ms = 3600000. / (bph * st->zoom_factor);
	}
	return positive(st->sweep) && positive(st->zoom_factor);
}

/* Layout: scales on top, the data in the middle with the newest beats at its bottom edge
 * (older ones move up), legend at the bottom. 0 if it does not fit. */
static int strip_layout(struct strip *st, double area_width, double area_height)
{
	const struct snapshot *s = st->snst;
	// Whole units, as on screen, where the strip has always been laid out in pixels
	st->width = (int)area_width;
	st->height = (int)area_height;
	st->strip_width = round(st->width / (1 + PAPERSTRIP_MARGIN));
	if(st->strip_width <= 0) return 0;
	st->left_margin = (st->width - st->strip_width) / 2;
	st->right_margin = (st->width + st->strip_width) / 2;

	st->font = st->o->font > 0 ? st->o->font : 12;
	const int scale_rows = s->calibrate ? 1 : 2;
	st->plot_top = scale_rows * (st->font + 4) + 4;
	st->plot_bottom = st->height - (st->o->legend ? st->font + 8 : 4);
	if(st->plot_bottom - st->plot_top < 20) return 0;
	st->row_samples =
		st->sample_rate * st->o->window_seconds / (st->plot_bottom - st->plot_top);
	if(!positive(st->row_samples)) return 0;

	st->ruler = strip_ruler(st->window_ms, s->calibrate);
	st->amp_min = strip_amp_min(s);
	st->now = st->sweep * ceil(st->o->now / st->sweep);
	st->stopped = signal_stopped(s, st->o->now);
	return positive(st->o->tick_seconds * st->sample_rate / st->row_samples);
}

/* Where t ms of the beat are. It runs from right to left, so that a fast watch (positive
 * rate) leans to the right with the newest beats at the bottom. */
static double ruler_x(const struct strip *st, double t)
{
	return st->right_margin - t * st->strip_width / st->window_ms;
}

/* The ruler lines, which are also the amplitude lines, and the edges of the window: a beat
 * leaving one edge comes back at the other */
static void draw_vertical_grid(const struct strip *st)
{
	cairo_t *c = st->c;
	for(int k = 1; k * st->ruler < st->window_ms - st->ruler / 2; k++) {
		double x = round(ruler_x(st, k * st->ruler)) + .5;
		cairo_move_to(c, x, st->plot_top);
		cairo_line_to(c, x, st->plot_bottom);
	}
	axis_style(c, st->th, 0);
	cairo_stroke(c);

	cairo_move_to(c, st->left_margin + .5, st->plot_top);
	cairo_line_to(c, st->left_margin + .5, st->plot_bottom);
	cairo_move_to(c, st->right_margin + .5, st->plot_top);
	cairo_line_to(c, st->right_margin + .5, st->plot_bottom);
	axis_style(c, st->th, 1);
	cairo_stroke(c);
}

/* The row of a time since the start, in samples */
static double time_row_y(const struct strip *st, double time)
{
	return st->plot_bottom - 0.5 - round((st->now - time) / st->row_samples);
}

static void draw_time_line(const struct strip *st, double y, int major)
{
	cairo_move_to(st->c, .5, y);
	cairo_line_to(st->c, st->width - .5, y);
	axis_style(st->c, st->th, major);
	cairo_stroke(st->c);
	set_dotted(st->c, 0);
}

static void draw_time_label(const struct strip *st, double y, const char *text)
{
	cairo_text_extents_t extents;
	cairo_text_extents(st->c, text, &extents);
	render_set_rgb(st->c, st->th->axis, 0.7);
	cairo_move_to(st->c, fmax(1, st->left_margin - extents.x_advance - 3), y - 2);
	cairo_show_text(st->c, text);
}

static int64_t at_least_one(double x)
{
	int64_t n = (int64_t)ceil(x);
	return n < 1 ? 1 : n;
}

/* The marks of the time axis chosen by the user, dotted, as many as fit */
static void draw_time_marks(const struct strip *st)
{
	const double tick = st->o->tick_seconds;
	const double mark_samples = tick * st->sample_rate;
	const double mark_rows = mark_samples / st->row_samples;
	const int64_t last = (int64_t)floor(st->now / mark_samples);
	const int64_t stride = at_least_one(1.0 / mark_rows);
	const int64_t label_stride = at_least_one((st->font + 8.0) / (mark_rows * stride));
	for(int64_t offset = 0; offset <= last; offset += stride) {
		const double seconds = (last - offset) * tick;
		const double y = time_row_y(st, seconds * st->sample_rate);
		if(y < st->plot_top) break;
		draw_time_line(st, y, 0);
		if((offset / stride) % label_stride) continue;
		char s[32];
		const unsigned long long minutes = (unsigned long long)(seconds / 60.0);
		if(tick < 10.0)
			snprintf(s, sizeof(s), "%llu:%05.2f", minutes, fmod(seconds, 60.0));
		else
			snprintf(s, sizeof(s), "%llu:%02d", minutes,
				(int)round(fmod(seconds, 60.0)));
		draw_time_label(st, y, s);
	}
}

/* The whole minutes, solid */
static void draw_minutes(const struct strip *st)
{
	int64_t minute = (int64_t)floor(st->now / (60.0 * st->sample_rate));
	for(; minute >= 0; minute--) {
		const double y = time_row_y(st, minute * 60.0 * st->sample_rate);
		if(y < st->plot_top) break;
		draw_time_line(st, y, 1);
		char s[32];
		snprintf(s, sizeof(s), "%llu:00", (unsigned long long)minute);
		draw_time_label(st, y, s);
	}
}

/* The slope of the guide, in columns per row; out of scale if there is none to draw */
static double guide_slope(const struct strip *st)
{
	const struct snapshot *s = st->snst;
	double slope = 1000; // do not display
	if(s->calibrate) {
		// The provisional estimate once there is one: the ticks run parallel to it
		int cal = s->cal_estimate_available ? s->cal_estimate_result : s->cal;
		slope = (double)cal * st->zoom_factor / (10 * 3600 * 24);
	} else if(isfinite(st->o->guide_rate))
		slope = -st->o->guide_rate * st->zoom_factor / (3600. * 24.);
	slope *= -st->strip_width * st->row_samples / st->sweep;
	return slope;
}

/* One guide line from x = start at the bottom; where it leaves the width by one side it
 * goes on at the other. Age is counted in rows from the bottom edge. */
static void guide_path(const struct strip *st, double slope, double start)
{
	cairo_t *c = st->c;
	const double rows = st->plot_bottom, width = st->width;
	double y = 0;
	cairo_move_to(c, start, rows);
	for(;;) {
		double x = fmod(y * slope + start, width);
		if(x < 0) x += width;
		double nx = x + slope * (rows - y);
		if(nx >= 0 && nx <= width) {
			cairo_line_to(c, nx, 0);
			return;
		}
		double d = slope > 0 ? width - x : x;
		y += d / fabs(slope);
		cairo_line_to(c, slope > 0 ? width : 0, rows - y);
		y += 1;
		if(y > rows) return;
		cairo_move_to(c, slope > 0 ? 0 : width, rows - y);
	}
}

/* Rate guide: lines with the slope of the measured rate (in calibration, of the current
 * cal value), dashed in the reference colour. The trace should run parallel to them. */
static void draw_rate_guide(const struct strip *st)
{
	static const double dashes[2] = {6, 4};
	cairo_t *c = st->c;
	const double slope = guide_slope(st);
	cairo_set_line_width(c, 1.2 * st->th->line_scale);
	if(!(slope <= 2 && slope >= -2)) return;
	cairo_set_dash(c, dashes, 2, 0);
	for(int i = 0; i < 4; i++)
		guide_path(st, slope, (double)st->width * (i + .5) / 4);
	render_set_rgb(c, st->th->rate, 0.9);
	cairo_stroke(c);
	set_dotted(c, 0);
}

/* Amplitude history; higher amplitude is further right, like in the tic and toc panels. A
 * reading beyond the scale is not drawn on its edge as if it had been read there: the line
 * breaks instead. */
static void draw_amplitudes(const struct strip *st)
{
	const struct snapshot *s = st->snst;
	cairo_t *c = st->c;
	if(s->calibrate || !s->amps_count || !s->amps || !s->amps_time) return;
	int path_started = 0;
	cairo_set_line_width(c, 1.5 * st->th->line_scale);
	int i = s->amps_wp;
	do {
		if(!s->amps_time[i]) break;
		double event_age = st->now - s->amps_time[i];
		double row = floor(event_age / st->row_samples);
		if(row >= st->plot_bottom) break;

		double amp_norm =
			(s->la * s->amps[i] - st->amp_min) / (STRIP_AMP_MAX - st->amp_min);
		if(amp_norm < 0 || amp_norm > 1) {
			path_started = 0;
			cairo_new_sub_path(c);
		} else {
			double column = st->left_margin + amp_norm * (st->strip_width - 1);
			double y = st->plot_bottom - row - .5;
			if(path_started)
				cairo_line_to(c, column, y);
			else
				cairo_move_to(c, column, y);
			path_started = 1;
		}
		if(--i < 0) i = s->amps_count - 1;
	} while(i != s->amps_wp);
	signal_color(c, st->th->amp, st->stopped);
	cairo_stroke(c);
}

/* The column of a beat, from the left margin. Consecutive beats are one sweep apart, so
 * they fall on the same column. */
static double beat_column(const struct strip *st, double age)
{
	// Position in the beat, relative to the centre: -sweep/2 to sweep/2
	double phase = fmod(age + st->snst->trace_centering, st->sweep);
	if(phase < 0) phase += st->sweep;
	// Mirrored horizontally: later in the beat is further left, so a fast watch
	// (positive rate) leans right, parallel to the rate guide
	double x = floor(st->width / 2.0 -
		(phase - st->sweep / 2) * st->zoom_factor * st->strip_width / st->sweep);
	x = fmod(x - st->left_margin, st->strip_width);
	if(x < 0) x += st->strip_width;
	return x + st->left_margin;
}

/* The dot of a beat, repeated every width of the strip, so that it is also in the outer
 * margins and the dots remain visible on both sides of a crossing */
static void draw_beat_dots(const struct strip *st, double x, int row)
{
	const int screen = st->th->id == RENDER_SCREEN;
	const double size = screen ? PAPERSTRIP_DOT_SIZE : 1.5;
	const double dot_left = screen ? (PAPERSTRIP_DOT_SIZE - 1) / 2 : size / 2;
	for(x -= st->strip_width; x - dot_left < st->width; x += st->strip_width) {
		if(x - dot_left + size <= 0) continue;
		// A square: around the beat position across, from its row upwards, so
		// that the newest row stays inside the plot
		cairo_rectangle(st->c, x - dot_left, st->plot_bottom - row - size, size, size);
		cairo_fill(st->c);
	}
}

/* Beats: one dot per beat, tic and toc in their colours (neutral for the reference ticks
 * of a calibration). Faded when the signal is lost. */
static void draw_beats(const struct strip *st)
{
	const struct snapshot *s = st->snst;
	if(!events_valid(s)) return;
	int i = s->events_wp;
	do {
		if(!s->events[i]) break;
		double age = st->now - s->events[i];
		int row = floor(age / st->row_samples);
		if(row >= st->plot_bottom) break;
		struct render_rgb dot = st->th->wave;
		if(!s->calibrate && s->events_tictoc)
			dot = s->events_tictoc[i] ? st->th->tic : st->th->toc;
		signal_color(st->c, dot, st->stopped);
		draw_beat_dots(st, beat_column(st, age), row);
		if(--i < 0) i = s->events_count - 1;
	} while(i != s->events_wp);
}

/* Everything that is clipped to the data area */
static void draw_strip_data(const struct strip *st)
{
	cairo_t *c = st->c;
	cairo_save(c);
	cairo_rectangle(c, 0, st->plot_top, st->width, st->plot_bottom - st->plot_top);
	cairo_clip(c);
	cairo_set_line_width(c, st->th->line_scale);
	draw_vertical_grid(st);
	cairo_set_font_size(c, st->font * 0.8);
	draw_time_marks(st);
	draw_minutes(st);
	draw_rate_guide(st);
	draw_amplitudes(st);
	draw_beats(st);
	cairo_restore(c);
}

/* Equal divisions give ms values that are not round: fewer decimals for wider steps */
static void ruler_label(const struct strip *st, char *s, size_t size, double ms)
{
	const int digits = st->ruler >= 10 ? 0 : st->ruler >= 1 ? 1
								: 2;
	if(st->snst->calibrate)
		snprintf(s, size, "%g", ms);
	else
		snprintf(s, size, "%.*f", digits, ms);
}

/* How many lines apart the labels are, so that they do not overlap */
static int scale_stride(const struct strip *st)
{
	char s[32];
	cairo_text_extents_t extents;
	ruler_label(st, s, sizeof(s), st->window_ms);
	cairo_text_extents(st->c, s, &extents);
	double widest = extents.x_advance;
	if(!st->snst->calibrate) {
		cairo_text_extents(st->c, "360\xC2\xB0", &extents);
		widest = fmax(widest, extents.x_advance);
	}
	const double spacing = st->strip_width * st->ruler / st->window_ms;
	int stride = spacing > 0 ? (int)ceil((widest + st->font / 2.0) / spacing) : 1;
	return stride < 1 ? 1 : stride;
}

/* Degrees on the grid lines, from STRIP_AMP_MAX at the right edge */
static void draw_amplitude_scale(const struct strip *st, int stride, double y)
{
	const double step = (STRIP_AMP_MAX - st->amp_min) / PAPERSTRIP_DIVISIONS;
	render_set_rgb(st->c, st->th->amp, 1);
	for(int k = 0; k <= PAPERSTRIP_DIVISIONS; k += stride) {
		char s[32];
		cairo_text_extents_t extents;
		snprintf(s, sizeof(s), "%.0f\xC2\xB0", STRIP_AMP_MAX - k * step);
		cairo_text_extents(st->c, s, &extents);
		cairo_move_to(st->c, ruler_x(st, k * st->ruler) - extents.x_advance / 2, y);
		cairo_show_text(st->c, s);
	}
}

/* Position in the beat in ms. It counts from the right edge, so the unit goes where the
 * numbers grow. */
static void draw_ms_scale(const struct strip *st, int stride, double y)
{
	cairo_t *c = st->c;
	cairo_text_extents_t extents;
	cairo_text_extents(c, "ms", &extents);
	const double unit_x = st->font / 4;
	const double unit_end = unit_x + extents.x_advance;
	render_set_rgb(c, st->th->axis, 1);
	for(int k = 0; k * st->ruler <= st->window_ms + 1e-9; k += stride) {
		char s[32];
		ruler_label(st, s, sizeof(s), k * st->ruler);
		cairo_text_extents(c, s, &extents);
		double x = ruler_x(st, k * st->ruler) - extents.x_advance / 2;
		if(x < unit_end + st->font / 2 || x + extents.x_advance > st->width)
			continue; // keep clear of the unit
		cairo_move_to(c, x, y);
		cairo_show_text(c, s);
	}
	cairo_move_to(c, unit_x, y);
	cairo_show_text(c, "ms");
}

/* On top: the amplitude in degrees over the position in the beat in ms */
static void draw_scales(const struct strip *st)
{
	cairo_set_line_width(st->c, st->th->line_scale);
	cairo_set_font_size(st->c, st->font);
	const int stride = scale_stride(st);
	if(st->snst->calibrate) {
		draw_ms_scale(st, stride, st->font + 2);
	} else {
		draw_amplitude_scale(st, stride, st->font + 2);
		draw_ms_scale(st, stride, 2 * st->font + 6);
	}
}

void render_paperstrip(cairo_t *c, double area_width, double area_height,
	const struct snapshot *snst, const struct paperstrip_options *o,
	const struct render_theme *th)
{
	struct strip st = {.c = c, .snst = snst, .o = o, .th = th};
	if(!strip_scales(&st)) return;
	cairo_save(c);
	cairo_rectangle(c, 0, 0, area_width, area_height);
	cairo_clip(c);
	render_set_rgb(c, th->background, 1);
	cairo_paint(c);
	if(strip_layout(&st, area_width, area_height)) {
		draw_strip_data(&st);
		draw_scales(&st);
		if(o->legend) draw_legend(&st);
	}
	cairo_restore(c);
}
