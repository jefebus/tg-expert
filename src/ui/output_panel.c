/*
    tg
    Copyright (C) 2015 Marcello Mamino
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

#include "tg.h"

/* Colour semantics, the same in every panel:
 *   tic = grey, toc = gold, amplitude = magenta, rate/reference = azure,
 *   beat error, axes and grids = white (solid = major, dotted = minor),
 *   error = red, status OK (watch icon, calibration done) = green.
 * A stale reading keeps its colour but is drawn faded.
 * The graphs (waveforms, paperstrip, Trend, correlations) take their colours
 * from the screen theme in render.c, which holds the same values; the ones
 * below are for the results bar and the status icons drawn here. */
cairo_pattern_t *black, *white, *red, *green;

struct color {
	double r, g, b;
};
static const struct color COL_AMP = {1, .310, .816}; // magenta #FF4FD0
static const struct color COL_RATE = {.302, .651, 1};
static const struct color COL_BE = {.710, .486, 1};	 // purple #B57CFF
static const struct color COL_WAVE = {.902, .902, .902}; // neutral, for both beats
static const struct color COL_AXIS = {1, 1, 1};
static const struct color COL_DIVIDER = {.55, .55, .55}; // results bar: titles / values
static const struct color COL_SWATCH = {0, 0, 0};	 // behind the layer swatches
/* The algorithm diagnostics page (debug builds and Expert settings) */
static const struct color COL_DEBUG_BG = {.08, .08, .08};
static const struct color COL_DEBUG_TEXT = {.9, .9, .9};
static const struct color COL_DEBUG_GRID = {.35, .35, .35};

#define ALPHA_STALE 0.4

static void define_color(cairo_pattern_t **gc, double r, double g, double b)
{
	*gc = cairo_pattern_create_rgb(r, g, b);
}

void initialize_palette()
{
	define_color(&black, 0, 0, 0);
	define_color(&white, 1, 1, 1);
	define_color(&red, 1, .231, .188);
	define_color(&green, 0, 0.8, 0);
}

static void set_color(cairo_t *c, struct color col, double alpha)
{
	cairo_set_source_rgba(c, col.r, col.g, col.b, alpha);
}

/* Colour of measured data: faded when the reading is stale */
static void set_signal_color(cairo_t *c, struct color col, int stale)
{
	set_color(c, col, stale ? ALPHA_STALE : 1);
}

static void draw_debug_graph(
	double a, double b, cairo_t *c, struct processing_buffers *p, GtkWidget *da)
{
	if(!p->debug) return;

	GtkAllocation temp;
	gtk_widget_get_allocation(da, &temp);
	int width = temp.width;
	int height = temp.height;

	int i;
	float max = 0;

	int ai = round(a);
	int bi = 1 + round(b);
	if(ai < 0) ai = 0;
	if(bi > p->debug_size) bi = p->debug_size;
	for(i = ai; i < bi; i++)
		if(p->debug[i] > max) max = p->debug[i];

	if(max <= 0) return;
	int first = 1;
	for(i = 0; i < width; i++) {
		if(round(a + i * (b - a) / width) != round(a + (i + 1) * (b - a) / width)) {
			int j = round(a + i * (b - a) / width);
			if(j < 0) j = 0;
			if(j >= p->debug_size) j = p->debug_size - 1;

			int k = round((0.1 + p->debug[j] / max) * 0.8 * height);

			if(first) {
				cairo_move_to(c, i + .5, height - k - .5);
				first = 0;
			} else
				cairo_line_to(c, i + .5, height - k - .5);
		}
	}
}

static double amplitude_to_time(double lift_angle, double amp)
{
	return asin(lift_angle / (2 * amp)) / M_PI;
}

/* ms shown before the tic or toc in the waveform panels: enough to see the
 * lift pulse of the smallest amplitude the algorithm accepts */
int waveform_negative_span(const struct snapshot *s)
{
	double rate = s->sample_rate > 0 ? s->sample_rate : s->nominal_sr;
	double period = s->pb && rate > 0 ? s->pb->period / rate
		: s->guessed_bph > 0	  ? 7200. / s->guessed_bph
					  : 0;
	double min_amp = algorithm_parameters[ALG_AMP_MIN];
	double required = 0;
	if(period > 0 && min_amp > 0 && s->la > 0 && s->la <= 2 * min_amp)
		required = 1000 * period * amplitude_to_time(s->la, min_amp);
	if(!isfinite(required) || required <= NEGATIVE_SPAN) return NEGATIVE_SPAN;
	return (int)ceil(required);
}

static double draw_watch_icon(cairo_t *c, int signal, int happy, int light)
{
	happy = !!happy;
	cairo_set_line_width(c, 3);
	cairo_set_source(c, happy ? green : red);
	cairo_move_to(c, OUTPUT_WINDOW_HEIGHT * 0.5, OUTPUT_WINDOW_HEIGHT * 0.5);
	cairo_line_to(c, OUTPUT_WINDOW_HEIGHT * 0.75, OUTPUT_WINDOW_HEIGHT * (0.75 - 0.5 * happy));
	cairo_move_to(c, OUTPUT_WINDOW_HEIGHT * 0.5, OUTPUT_WINDOW_HEIGHT * 0.5);
	cairo_line_to(c, OUTPUT_WINDOW_HEIGHT * 0.35, OUTPUT_WINDOW_HEIGHT * (0.65 - 0.3 * happy));
	cairo_stroke(c);
	cairo_arc(c, OUTPUT_WINDOW_HEIGHT * 0.5, OUTPUT_WINDOW_HEIGHT * 0.5,
		OUTPUT_WINDOW_HEIGHT * 0.4, 0, 2 * M_PI);
	cairo_stroke(c);
	int l = OUTPUT_WINDOW_HEIGHT * 0.8 / (2 * NSTEPS - 1);
	int i;
	cairo_set_line_width(c, 1);
	for(i = 0; i < signal; i++) {
		cairo_move_to(
			c, OUTPUT_WINDOW_HEIGHT + 0.5 * l, OUTPUT_WINDOW_HEIGHT * 0.9 - 2 * i * l);
		cairo_line_to(
			c, OUTPUT_WINDOW_HEIGHT + 1.5 * l, OUTPUT_WINDOW_HEIGHT * 0.9 - 2 * i * l);
		cairo_line_to(c, OUTPUT_WINDOW_HEIGHT + 1.5 * l,
			OUTPUT_WINDOW_HEIGHT * 0.9 - (2 * i + 1) * l);
		cairo_line_to(c, OUTPUT_WINDOW_HEIGHT + 0.5 * l,
			OUTPUT_WINDOW_HEIGHT * 0.9 - (2 * i + 1) * l);
		cairo_line_to(
			c, OUTPUT_WINDOW_HEIGHT + 0.5 * l, OUTPUT_WINDOW_HEIGHT * 0.9 - 2 * i * l);
		cairo_stroke_preserve(c);
		cairo_fill(c);
	}
	if(light) {
		int l = OUTPUT_WINDOW_HEIGHT * 0.15;
		cairo_set_line_width(c, 2);
		cairo_move_to(c, OUTPUT_WINDOW_HEIGHT * 0.5 - 0.5 * l, OUTPUT_WINDOW_HEIGHT * 0.2);
		cairo_line_to(
			c, OUTPUT_WINDOW_HEIGHT * 0.5 - 0.5 * l, OUTPUT_WINDOW_HEIGHT * 0.2 + l);
		cairo_line_to(c, OUTPUT_WINDOW_HEIGHT * 0.5, OUTPUT_WINDOW_HEIGHT * 0.2 + l);
		cairo_move_to(
			c, OUTPUT_WINDOW_HEIGHT * 0.5 - 0.2 * l, OUTPUT_WINDOW_HEIGHT * 0.2 + 1);
		cairo_line_to(
			c, OUTPUT_WINDOW_HEIGHT * 0.5 + 0.8 * l, OUTPUT_WINDOW_HEIGHT * 0.2 + 1);
		cairo_move_to(
			c, OUTPUT_WINDOW_HEIGHT * 0.5 + 0.3 * l, OUTPUT_WINDOW_HEIGHT * 0.2 + 1);
		cairo_line_to(c, OUTPUT_WINDOW_HEIGHT * 0.5 + 0.3 * l,
			OUTPUT_WINDOW_HEIGHT * 0.2 + l + 1);
		cairo_stroke(c);
	}
	return OUTPUT_WINDOW_HEIGHT + 3 * l;
}

static enum audio_input_status get_input_status(struct snapshot *snst)
{
	if(snst->pb && !snst->is_old) return AUDIO_STATUS_OK;
	return snst->bph ? AUDIO_STATUS_BPH_UNCONFIRMED : AUDIO_STATUS_BPH_UNKNOWN;
}

/* What is shown for each status; the release build tells only what is missing */
static const char *detection_status_message(enum detection_status status)
{
	static const char *const messages[] = {
		[DETECTION_STATUS_OK] = NULL,
#ifdef DEBUG
		[DETECTION_STATUS_NO_WAVEFORM] =
			N_("No watch detected: no valid beat period found."),
		[DETECTION_STATUS_PERIOD_TOO_LONG] =
			N_("No watch detected: the detected period is too long."),
		[DETECTION_STATUS_NO_BEAT] =
			N_("No watch detected: tic and toc could not be separated."),
		[DETECTION_STATUS_UNSTABLE] =
			N_("No watch detected: the beat period is too unstable."),
		[DETECTION_STATUS_RATE_ONLY] = N_(
			"Rate only: tic and toc could not be separated; beat error and amplitude are unavailable."),
		[DETECTION_STATUS_AMPLITUDE_NOT_FOUND] =
			N_("Amplitude unavailable: lift pulses could not be measured."),
		[DETECTION_STATUS_AMPLITUDE_TOO_LOW] =
			N_("Amplitude unavailable: the measured amplitude is too low."),
		[DETECTION_STATUS_AMPLITUDE_TOO_HIGH] =
			N_("Amplitude unavailable: the measured amplitude is too high."),
		[DETECTION_STATUS_AMPLITUDE_INCONSISTENT] =
			N_("Amplitude unavailable: tic and toc amplitudes differ too much."),
#else
		[DETECTION_STATUS_NO_WAVEFORM] = N_("No watch detected."),
		[DETECTION_STATUS_PERIOD_TOO_LONG] = N_("No watch detected."),
		[DETECTION_STATUS_NO_BEAT] = N_("No watch detected."),
		[DETECTION_STATUS_UNSTABLE] = N_("No watch detected."),
		[DETECTION_STATUS_RATE_ONLY] =
			N_("Rate only: beat error and amplitude unavailable."),
		[DETECTION_STATUS_AMPLITUDE_NOT_FOUND] = N_("Amplitude unavailable."),
		[DETECTION_STATUS_AMPLITUDE_TOO_LOW] = N_("Amplitude unavailable."),
		[DETECTION_STATUS_AMPLITUDE_TOO_HIGH] = N_("Amplitude unavailable."),
		[DETECTION_STATUS_AMPLITUDE_INCONSISTENT] = N_("Amplitude unavailable."),
#endif
	};
	if((size_t)status >= G_N_ELEMENTS(messages)) {
		g_warning("Unknown detection status: %d", status);
		return _("No watch detected.");
	}
	return messages[status] ? _(messages[status]) : NULL;
}

/* The same status for all those with the same message, so that it is not
 * shown again when one of them follows another */
static enum detection_status detection_status_shown(enum detection_status status)
{
#ifndef DEBUG
	switch(status) {
	case DETECTION_STATUS_PERIOD_TOO_LONG:
	case DETECTION_STATUS_NO_BEAT:
	case DETECTION_STATUS_UNSTABLE: return DETECTION_STATUS_NO_WAVEFORM;
	case DETECTION_STATUS_AMPLITUDE_TOO_LOW:
	case DETECTION_STATUS_AMPLITUDE_TOO_HIGH:
	case DETECTION_STATUS_AMPLITUDE_INCONSISTENT: return DETECTION_STATUS_AMPLITUDE_NOT_FOUND;
	default: break;
	}
#endif
	return status;
}

static void update_detection_status(struct output_panel *op)
{
	if(!op->detection_status_label || !op->snst) return;

	enum detection_status status = detection_status_shown(op->snst->detection_status);
	gint64 now = g_get_monotonic_time();
	if(status == op->shown_detection_status ||
		(op->detection_status_until && now < op->detection_status_until))
		return;

	op->shown_detection_status = status;
	op->detection_status_until = status == DETECTION_STATUS_OK ? 0 : now + 2000000;
	const char *message = detection_status_message(status);
	/* An empty label has no height; a space keeps the status line in place. */
	gtk_label_set_text(GTK_LABEL(op->detection_status_label), message ? message : " ");
	gtk_widget_set_tooltip_text(op->detection_status_label, message);
}

static void update_audio_presence(struct output_panel *op)
{
	gint64 now = g_get_monotonic_time();
	if(op->audio_meter_time && now - op->audio_meter_time < 500000) return;
	op->audio_meter_time = now;
	op->audio_meter_level = 0.6f * op->audio_meter_level + 0.4f * get_audio_level();

	if(!op->audio_meter_active) {
		if(op->audio_meter_level >= 0.008f)
			op->audio_meter_transition_count++;
		else
			op->audio_meter_transition_count = 0;
		if(op->audio_meter_transition_count >= 2) {
			op->audio_meter_active = 1;
			op->audio_meter_transition_count = 0;
		}
	} else {
		if(op->audio_meter_level <= 0.004f)
			op->audio_meter_transition_count++;
		else
			op->audio_meter_transition_count = 0;
		if(op->audio_meter_transition_count >= 3) {
			op->audio_meter_active = 0;
			op->audio_meter_transition_count = 0;
		}
	}
}

static double draw_input_status(cairo_t *c, double x, enum audio_input_status status)
{
	static const struct color status_colors[] = {
		{.55, .55, .55}, {1, .72, .12}, {1, .31, .25}, {.15, .85, .35}};
	static const char *status_marks[] = {"0", "?", "!", ""};
	set_color(c, status_colors[status], 1);
	cairo_set_font_size(c, OUTPUT_WINDOW_HEIGHT * 0.28);
	cairo_move_to(c, x, OUTPUT_WINDOW_HEIGHT * 0.76);
	cairo_show_text(c, status_marks[status]);
	return x + 24;
}

static void cairo_init(cairo_t *c)
{
	cairo_set_line_width(c, 1);

	cairo_set_source(c, black);
	cairo_paint(c);
}

static double print_s(cairo_t *c, double x, double y, char *s)
{
	cairo_text_extents_t extents;
	cairo_move_to(c, x, y);
	cairo_show_text(c, s);
	cairo_text_extents(c, s, &extents);
	x += extents.x_advance;
	return x;
}

static double print_number(cairo_t *c, double x, double y, char *s)
{
	cairo_text_extents_t extents;
	cairo_text_extents(c, "0", &extents);
	double z = extents.x_advance;
	char t[2];
	t[1] = 0;
	while((t[0] = *s++)) {
		cairo_text_extents(c, t, &extents);
		cairo_move_to(c, x + (z - extents.x_advance) / 2, y);
		cairo_show_text(c, t);
		x += z;
	}
	return x;
}

/* Two-row results table, like a hardware timegrapher: column titles on top,
 * values below. The columns share the width to the right of the watch icon. */
#define RESULT_COLUMNS 5
#define RESULT_TITLE_ROW 0.22 // vertical centre of each row, as a fraction of the height
#define RESULT_LINE 0.44
#define RESULT_VALUE_ROW 0.72

#define RESULT_AMP_COLUMN 1

struct results_table {
	double x0, width, height;
	/* Digits and unit are kept apart: digits go in fixed-width cells so that
	 * the values do not jitter, the unit follows them. The amplitude may be
	 * "305° (323/287)" = 16 bytes, written as plain text. */
	char num[RESULT_COLUMNS][20];
	const char *unit[RESULT_COLUMNS];
	double font; // of the values
	double cell; // width of a digit
};

/* The rate, amplitude and beat error, or --- for what is not measured */
static void format_measurements(struct results_table *t, const struct snapshot *snst)
{
	for(int i = 0; i < 3; i++) {
		strcpy(t->num[i], "---");
		t->unit[i] = "";
	}
	if(!snst->pb) return;
	int rate = round(snst->rate);
	snprintf(t->num[0], sizeof(t->num[0]), "%s%d",
		rate > 0	   ? "+"
			: rate < 0 ? "-"
				   : "",
		abs(rate));
	t->unit[0] = "s/d";
	if(snst->rate_only) return;
	if(snst->amp > 0)
		snapshot_amp_string(
			t->num[RESULT_AMP_COLUMN], sizeof(t->num[RESULT_AMP_COLUMN]), snst);
	snprintf(t->num[2], sizeof(t->num[2]), "%.2f", snst->be);
	t->unit[2] = "ms";
}

static void format_watch(struct results_table *t, const struct snapshot *snst)
{
	snprintf(t->num[3], sizeof(t->num[3]), "%.0f", snst->la); // whole degrees only
	t->unit[3] = "\xC2\xB0";
	int show_candidate_bph = snst->audio_status == AUDIO_STATUS_BPH_UNCONFIRMED;
	if(show_candidate_bph && snst->candidate_bph && snst->bph && snst->is_old)
		snprintf(t->num[4], sizeof(t->num[4]), "~%d", snst->candidate_bph);
	else
		snprintf(t->num[4], sizeof(t->num[4]), "%d", snst->guessed_bph);
	t->unit[4] = "";
}

/* Width of the value of column i, with its unit, at the current font size */
static double result_width(cairo_t *c, const struct results_table *t, int i)
{
	cairo_text_extents_t e;
	if(i == RESULT_AMP_COLUMN) {
		cairo_text_extents(c, t->num[i], &e);
		return e.x_advance;
	}
	cairo_text_extents(c, t->unit[i], &e);
	return t->cell * strlen(t->num[i]) + e.x_advance;
}

static void set_results_font(cairo_t *c, struct results_table *t, double font)
{
	cairo_text_extents_t e;
	t->font = font;
	cairo_set_font_size(c, font);
	cairo_text_extents(c, "0", &e);
	t->cell = e.x_advance;
}

/* One font size for all values, reduced when the window is too narrow */
static void fit_results_font(cairo_t *c, struct results_table *t)
{
	double col_w = t->width / RESULT_COLUMNS;
	double widest = 0;
	set_results_font(c, t, OUTPUT_FONT * 0.85);
	for(int i = 0; i < RESULT_COLUMNS; i++) {
		double wd = result_width(c, t, i);
		if(wd > widest) widest = wd;
	}
	if(widest > col_w * 0.92) set_results_font(c, t, t->font * (col_w * 0.92 / widest));
}

/* The column titles, and the line between them and the values */
static void draw_result_titles(cairo_t *c, const struct results_table *t)
{
	static const char *titles[RESULT_COLUMNS] = {"RATE", "AMP.", "B.E.", "L.A.", "BEAT"};
	double col_w = t->width / RESULT_COLUMNS;
	cairo_text_extents_t e;
	cairo_save(c);
	cairo_select_font_face(c, "sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
	cairo_set_font_size(c, t->font * 0.5);
	cairo_text_extents(c, "RATE", &e);
	double y_title = RESULT_TITLE_ROW * t->height - e.y_bearing - e.height / 2;
	cairo_set_source(c, white);
	for(int i = 0; i < RESULT_COLUMNS; i++) {
		cairo_text_extents(c, titles[i], &e);
		cairo_move_to(c, t->x0 + col_w * (i + 0.5) - e.x_advance / 2, y_title);
		cairo_show_text(c, titles[i]);
	}
	cairo_restore(c);

	set_color(c, COL_DIVIDER, 1);
	cairo_set_line_width(c, 1);
	cairo_move_to(c, t->x0, round(RESULT_LINE * t->height) + .5);
	cairo_line_to(c, t->x0 + t->width, round(RESULT_LINE * t->height) + .5);
	cairo_stroke(c);
}

/* Rate in the rate colour, amplitude in the amplitude colour, the rest
 * white. Measured values are faded while the reading is stale. */
static void set_result_color(cairo_t *c, const struct snapshot *snst, int i)
{
	if(i >= 3)
		set_color(c, COL_AXIS, 1);
	else if(!snst->pb)
		set_color(c, COL_AXIS, ALPHA_STALE);
	else if(i == 0)
		set_signal_color(c, COL_RATE, snst->is_old);
	else if(i == RESULT_AMP_COLUMN)
		set_signal_color(c, COL_AMP, snst->is_old);
	else
		set_signal_color(c, COL_BE, snst->is_old);
}

static void draw_result_values(
	cairo_t *c, struct results_table *t, const struct snapshot *snst)
{
	double col_w = t->width / RESULT_COLUMNS;
	cairo_text_extents_t e;
	cairo_set_font_size(c, t->font);
	cairo_text_extents(c, "0", &e);
	double y_value = RESULT_VALUE_ROW * t->height - e.y_bearing - e.height / 2;
	for(int i = 0; i < RESULT_COLUMNS; i++) {
		set_result_color(c, snst, i);
		double x = t->x0 + col_w * (i + 0.5) - result_width(c, t, i) / 2;
		if(i == RESULT_AMP_COLUMN) {
			print_s(c, x, y_value, t->num[i]);
		} else {
			x = print_number(c, x, y_value, t->num[i]);
			print_s(c, x, y_value, (char *)t->unit[i]);
		}
	}
}

static void draw_results_table(
	cairo_t *c, double x0, double width, double height, const struct snapshot *snst)
{
	if(width <= 0) return;
	struct results_table t = {.x0 = x0, .width = width, .height = height};
	format_measurements(&t, snst);
	format_watch(&t, snst);
	fit_results_font(c, &t);
	draw_result_titles(c, &t);
	draw_result_values(c, &t, snst);
}

/* The status of the audio input next to the watch icon, with its tooltip:
 * the live one, or the one kept by a snapshot. Returns where it ends. */
static double draw_audio_status(cairo_t *c, double x, struct output_panel *op, GtkWidget *widget)
{
	static const char *const message[] = {/* TRANSLATORS: status tooltip. Keep the leading "0:" */
		N_("0: no audio input. The four squares by the clock show analysis windows with a valid period."),
		/* TRANSLATORS: status tooltip. Keep the leading "?:" */
		N_("?: audio is present, but no beat rate has been recognized yet. The four squares show analysis windows with a valid period."),
		/* TRANSLATORS: status tooltip. Keep the leading "!:" and the column name BEAT, it is not translated */
		N_("!: no valid rhythm at the selected beat rate. A free estimate, when available, is marked with ~ in the BEAT column. The four squares show analysis windows with a valid period."),
		/* TRANSLATORS: status tooltip */
		N_("Audio input and a valid beat period are detected. The four squares show analysis windows with a valid period.")};
	struct snapshot *snst = op->snst;
	if(op->computer) {
		if(snst->calibrate) return x;
		update_audio_presence(op);
		snst->audio_status =
			op->audio_meter_active ? get_input_status(snst) : AUDIO_STATUS_NO_INPUT;
	} else if(snst->audio_status < AUDIO_STATUS_NO_INPUT ||
		snst->audio_status > AUDIO_STATUS_OK) {
		return x;
	}
	enum audio_input_status status = snst->audio_status;
	if(op->audio_status != status) {
		gtk_widget_set_tooltip_text(widget, _(message[status]));
		op->audio_status = status;
	}
	return draw_input_status(c, x + 3, status);
}

static double widest_text(cairo_t *c, const char *const *texts, int count)
{
	double widest = 0;
	for(int i = 0; i < count; i++) {
		cairo_text_extents_t e;
		cairo_text_extents(c, texts[i], &e);
		if(widest < e.x_advance) widest = e.x_advance;
	}
	return widest;
}

/* "cal (done)": the state, in the space of the widest one. Returns where it ends. */
static double draw_calibration_state(
	cairo_t *c, double x, double y, const struct snapshot *snst)
{
	static const char *const states[] = {"wait", "acq.", "done", "fail"};
	cairo_set_source(c, white);
	x = print_s(c, x, y, "cal");
	cairo_set_font_size(c, OUTPUT_FONT * 2 / 3);
	x = print_s(c, x, y, " (");
	cairo_move_to(c, x, y);
	x += widest_text(c, states, G_N_ELEMENTS(states));
	switch(snst->cal_state) {
	case 1:
		cairo_set_source(c, green);
		cairo_show_text(c, "done");
		break;
	case 0:
		if(snst->signal == NSTEPS)
			cairo_set_source(c, white);
		else
			set_color(c, COL_AXIS, ALPHA_STALE);
		cairo_show_text(c, snst->signal == NSTEPS ? "acq." : "wait");
		break;
	case -1:
		cairo_set_source(c, red);
		cairo_show_text(c, "fail");
		break;
	}
	cairo_set_source(c, white);
	return print_s(c, x, y, ")");
}

/* The state of the calibration, and its result or progress */
static void draw_calibration(cairo_t *c, double x, const struct snapshot *snst)
{
	cairo_text_extents_t extents;
	cairo_set_font_size(c, OUTPUT_FONT);
	cairo_text_extents(c, "0", &extents);
	double y = (double)OUTPUT_WINDOW_HEIGHT / 2 - extents.y_bearing - extents.height / 2;

	x = draw_calibration_state(c, x, y, snst);
	cairo_set_font_size(c, OUTPUT_FONT);
	char s[20];
	if(snst->cal_state == 1) {
		sprintf(s, " %s%d.%d", snst->cal_result < 0 ? "-" : "+",
			abs(snst->cal_result) / 10, abs(snst->cal_result) % 10);
		x = print_s(c, x, y, s);
		cairo_set_font_size(c, OUTPUT_FONT * 2 / 3);
		print_s(c, x, y, " s/d");
	} else if(snst->cal_state == 0) {
		sprintf(s, " %d", snst->cal_percent);
		x = print_number(c, x, y, s);
		print_s(c, x, y, " %");
	}
}

#ifdef DEBUG
/* Frame rate, small and out of the way in the top right corner */
static void draw_frame_rate(cairo_t *c, int width)
{
	static GTimer *timer = NULL;
	if(!timer) {
		timer = g_timer_new();
		return;
	}
	char s[100];
	sprintf(s, "%.2f fps", 1. / g_timer_elapsed(timer, NULL));
	cairo_set_source(c, white);
	cairo_set_font_size(c, 12);
	print_s(c, width - 90, 14, s);
	g_timer_reset(timer);
}
#endif

static void output_draw_event(GtkDrawingArea *drawing_area, cairo_t *c, int area_width, int area_height, void *data)
{
	GtkWidget *widget = GTK_WIDGET(drawing_area);
	UNUSED(area_width);
	UNUSED(area_height);
	struct output_panel *op = data;
	cairo_init(c);

	struct snapshot *snst = op->snst;
	int width = gtk_widget_get_allocated_width(widget);
	int height = gtk_widget_get_allocated_height(widget);

	double x = draw_watch_icon(c, snst->signal,
		snst->calibrate ? snst->signal == NSTEPS : snst->signal, snst->is_light);
	x = draw_audio_status(c, x, op, widget);
	if(snst->calibrate)
		draw_calibration(c, x, snst);
	else
		draw_results_table(c, x + 10, width - x - 20, height, snst);
#ifdef DEBUG
	draw_frame_rate(c, width);
#endif
}

/* The waveform panels are drawn by render_waveform() (waveform_render.c);
 * these only gather the size, the text size and the snapshot of the panel */
static void draw_waveform_panel(
	GtkWidget *da, cairo_t *c, struct output_panel *op, enum waveform_kind kind)
{
	GtkAllocation a;
	gtk_widget_get_allocation(da, &a);
	int font = tg_window_width(da) / 90;
	if(font < 12) font = 12;
	struct waveform_options o = {.kind = kind,
		.negative_span = waveform_negative_span(op->snst),
		.font = font,
		.show_amp_interval = 1};
	render_waveform(c, a.width, a.height, op->snst, &o, render_theme_get(RENDER_SCREEN));
}

static void tic_draw_event(GtkDrawingArea *drawing_area, cairo_t *c, int area_width, int area_height, void *data)
{
	GtkWidget *widget = GTK_WIDGET(drawing_area);
	UNUSED(area_width);
	UNUSED(area_height);
	struct output_panel *op = data;
	UNUSED(widget);
	draw_waveform_panel(op->tic_drawing_area, c, op, WAVEFORM_TIC);
}

static void toc_draw_event(GtkDrawingArea *drawing_area, cairo_t *c, int area_width, int area_height, void *data)
{
	GtkWidget *widget = GTK_WIDGET(drawing_area);
	UNUSED(area_width);
	UNUSED(area_height);
	struct output_panel *op = data;
	UNUSED(widget);
	draw_waveform_panel(op->toc_drawing_area, c, op, WAVEFORM_TOC);
}

static void period_draw_event(GtkDrawingArea *drawing_area, cairo_t *c, int area_width, int area_height, void *data)
{
	GtkWidget *widget = GTK_WIDGET(drawing_area);
	UNUSED(area_width);
	UNUSED(area_height);
	struct output_panel *op = data;
	UNUSED(widget);
	draw_waveform_panel(op->period_drawing_area, c, op, WAVEFORM_PERIOD);
}

/* The measured rate changes a little with every reading, which would make the
 * rate guide lines swing all the time. For the live display the guide follows a
 * low-pass filtered rate instead; a big change is a new situation (another
 * watch, a different bph) and is followed at once. Saved snapshots are static
 * and use their own rate. */
#define GUIDE_RATE_TAU 10.0 // filter time constant, seconds
#define GUIDE_RATE_JUMP 5.0 // s/d

static double guide_rate(struct output_panel *op)
{
	double rate = op->snst->rate;
	if(!op->computer) return rate;

	gint64 now = audio_clock_us();
	if(!op->guide_time || fabs(rate - op->guide_rate) > GUIDE_RATE_JUMP) {
		op->guide_rate = rate;
	} else {
		// Time based, so that the number of redraws makes no difference
		double dt = (now - op->guide_time) / 1e6;
		op->guide_rate += (1 - exp(-dt / GUIDE_RATE_TAU)) * (rate - op->guide_rate);
	}
	op->guide_time = now;
	return op->guide_rate;
}

static int center_trace(struct output_panel *op);

/* The paperstrip is drawn by render_paperstrip() (paperstrip_render.c). The
 * live display adds two things to the snapshot data: the trace is centred
 * once when it appears, and the rate guide follows a filtered rate. */
static void paperstrip_draw_event(GtkDrawingArea *drawing_area, cairo_t *c, int area_width, int area_height, void *data)
{
	GtkWidget *widget = GTK_WIDGET(drawing_area);
	UNUSED(area_width);
	UNUSED(area_height);
	struct output_panel *op = data;
	struct snapshot *snst = op->snst;
	const int valid_events_wp = snst->events && snst->events_count > 0 &&
		snst->events_wp >= 0 && snst->events_wp < snst->events_count;
	// The strip is a fixed ms range, so a new trace would usually start outside
	// it: centre the live trace once when it appears (start, Clear, audio restart)
	if(!valid_events_wp || !snst->events[snst->events_wp])
		op->trace_centered = 0;
	else if(op->computer && !op->trace_centered)
		op->trace_centered = center_trace(op);

	struct paperstrip_options o = {.tick_seconds = op->paperstrip_tick_seconds,
		.window_seconds = op->paperstrip_window_seconds,
		.guide_rate = NAN,
		.now = snst->timestamp ? snst->timestamp : get_timestamp(snst->is_light),
		.legend = 1};
	if(!snst->calibrate) {
		if(valid_events_wp && snst->events[snst->events_wp])
			o.guide_rate = guide_rate(op);
		else
			op->guide_time = 0; // no trace: start over when it comes back
	}

	GtkAllocation a;
	gtk_widget_get_allocation(op->paperstrip_drawing_area, &a);
	int font = tg_window_width(widget) / 90;
	if(font < 12) font = 12;
	o.font = font;
	render_paperstrip(c, a.width, a.height, snst, &o, render_theme_get(RENDER_SCREEN));
}

static const struct color trace_colors[TRACE_STAGE_COUNT + 5] = {{.90, .90, .90}, {.30, .65, 1},
	{1, .52, .22}, {.80, .50, 1}, {.35, .95, .45}, {1, .85, .20}, {1, .35, .55},
	{.90, .90, .90}, {.30, 1, .70}, {1, .65, .20}, {1, .31, .82}, {.90, .90, .90}};

static void debug_swatch_draw(GtkDrawingArea *drawing_area, cairo_t *c, int area_width, int area_height, void *data)
{
	GtkWidget *widget = GTK_WIDGET(drawing_area);
	UNUSED(area_width);
	UNUSED(area_height);
	UNUSED(widget);
	int index = GPOINTER_TO_INT(data);
	set_color(c, COL_SWATCH, 1);
	cairo_rectangle(c, 0, 0, 16, 16);
	cairo_fill(c);
	set_color(c, trace_colors[index], 1);
	cairo_rectangle(c, 2, 2, 12, 12);
	cairo_fill(c);
}

static void debug_redraw(struct output_panel *op)
{
	gtk_widget_queue_draw(op->debug_signal_area);
	gtk_widget_queue_draw(op->debug_fold_area[0]);
	gtk_widget_queue_draw(op->debug_fold_area[1]);
	gtk_widget_queue_draw(op->debug_drawing_area);
	gtk_widget_queue_draw(op->tic_drawing_area);
	gtk_widget_queue_draw(op->toc_drawing_area);
}

static void debug_layer_changed(GtkWidget *widget, struct output_panel *op)
{
	UNUSED(widget);
	debug_redraw(op);
}

/* The part of the diagnostic capture shown */
struct debug_view {
	const struct algorithm_trace *trace;
	double width, height; // of the drawing area
	int start, count;     // samples
	int reference;	      // the sample of time 0
};

/* The span and the position chosen in the panel; around the tic, if there is one */
static struct debug_view debug_view_chosen(
	struct output_panel *op, const struct algorithm_trace *trace, double width, double height)
{
	const char *span_id = gtk_combo_box_get_active_id(GTK_COMBO_BOX(op->debug_span));
	double ms = span_id ? g_ascii_strtod(span_id, NULL) : 200;
	int count = MIN(trace->count, MAX(1, (int)round(ms * trace->sample_rate / 1000)));
	double position = gtk_range_get_value(GTK_RANGE(op->debug_position)) / 100;
	int reference = trace->tic_valid ? trace->tic_index : trace->count;
	int start = trace->tic_valid
		? reference - (int)round(count * .75) + (int)round((position - .5) * count)
		: (int)round((trace->count - count) * position);
	return (struct debug_view){trace, width, height, start, count, reference};
}

/* The horizontal axis, and a dashed line at the tic */
static void draw_debug_grid(cairo_t *c, const struct debug_view *v)
{
	set_color(c, COL_DEBUG_GRID, 1);
	cairo_move_to(c, 0, v->height / 2);
	cairo_line_to(c, v->width, v->height / 2);
	cairo_stroke(c);
	if(!v->trace->tic_valid || v->reference < v->start || v->reference >= v->start + v->count)
		return;
	double x = (v->reference - v->start) * v->width / v->count;
	double dash[] = {4, 3};
	cairo_set_dash(c, dash, 2, 0);
	cairo_move_to(c, x, 0);
	cairo_line_to(c, x, v->height);
	cairo_stroke(c);
	cairo_set_dash(c, NULL, 0, 0);
}

/* One stage of the signal: from the lowest to the highest sample of each pixel */
static void draw_debug_stage(cairo_t *c, const struct debug_view *v, int stage)
{
	const struct algorithm_trace *trace = v->trace;
	const float *samples = trace->data + (size_t)stage * trace->count;
	double peak = trace->peak;
	for(int x = 0; x < (int)v->width; x++) {
		int from = v->start + (int)((double)x * v->count / v->width);
		int to = v->start + (int)((double)(x + 1) * v->count / v->width);
		if(to <= from) to = from + 1;
		if(to <= 0 || from >= trace->count) continue;
		from = MAX(0, from);
		to = MIN(trace->count, to);
		float lo = samples[from], hi = samples[from];
		for(int j = from + 1; j < to; j++) {
			if(samples[j] < lo) lo = samples[j];
			if(samples[j] > hi) hi = samples[j];
		}
		if(!isfinite(lo) || !isfinite(hi)) continue;
		double y0 = v->height / 2 - lo * .42 * v->height / peak;
		double y1 = v->height / 2 - hi * .42 * v->height / peak;
		cairo_move_to(c, x + .5, y0);
		cairo_line_to(c, x + .5, y1 == y0 ? y1 + 1 : y1);
	}
	cairo_stroke(c);
}

/* The stages chosen in the panel; without noise suppression there is no such stage */
static void draw_debug_stages(cairo_t *c, struct output_panel *op, const struct debug_view *v)
{
	for(int stage = 0; stage < TRACE_STAGE_COUNT; stage++) {
		if(!tg_toggle_get(GTK_WIDGET(op->debug_layers[stage])) ||
			(stage == TRACE_NOISE && !v->trace->noise_applied))
			continue;
		set_color(c, trace_colors[stage], op->snst->is_old ? ALPHA_STALE : 1);
		draw_debug_stage(c, v, stage);
	}
}

static void draw_debug_captions(cairo_t *c, const struct debug_view *v)
{
	const struct algorithm_trace *trace = v->trace;
	char axis[128];
	snprintf(axis, sizeof(axis), "%.0f ... %.0f ms",
		1000.0 * (v->start - v->reference) / trace->sample_rate,
		1000.0 * (v->start + v->count - v->reference) / trace->sample_rate);
	set_color(c, COL_DEBUG_TEXT, 1);
	cairo_move_to(c, 8, v->height - 6);
	cairo_show_text(c, axis);
	cairo_move_to(c, 8, 18);
	cairo_show_text(c,
		trace->tic_valid ? _("Time relative to tic")
				 : _("Tic reference unavailable; time from block end"));
	if(!trace->noise_applied) {
		cairo_move_to(c, 8, 34);
		cairo_show_text(c, _("Noise suppression is inactive in Light mode."));
	}
}

static void debug_signal_draw(GtkDrawingArea *drawing_area, cairo_t *c, int area_width, int area_height, void *data)
{
	UNUSED(drawing_area);
	struct output_panel *op = data;
	set_color(c, COL_DEBUG_BG, 1);
	cairo_paint(c);
	const struct processing_buffers *p = op->snst ? op->snst->pb : NULL;
	const struct algorithm_trace *trace = p ? p->trace : NULL;
	if(!trace || trace->count <= 0 || trace->sample_rate <= 0) {
		set_color(c, COL_DEBUG_TEXT, 1);
		cairo_move_to(c, 8, 20);
		cairo_show_text(c,
			p && p->trace_failed ? _("Diagnostic capture could not be allocated.")
					     : _("Waiting for diagnostic data."));
		return;
	}

	const struct debug_view v = debug_view_chosen(op, trace, area_width, area_height);
	draw_debug_grid(c, &v);
	if(trace->peak > 0 && area_width > 0 && area_height > 0) draw_debug_stages(c, op, &v);
	draw_debug_captions(c, &v);
}

static void debug_fold_draw(GtkDrawingArea *drawing_area, cairo_t *c, int area_width, int area_height, void *data)
{
	GtkWidget *widget = GTK_WIDGET(drawing_area);
	UNUSED(area_width);
	UNUSED(area_height);
	struct output_panel *op = data;
	GtkAllocation area;
	gtk_widget_get_allocation(widget, &area);
	struct waveform_options options = {
		.kind = widget == op->debug_fold_area[1] ? WAVEFORM_TOC : WAVEFORM_TIC,
		.negative_span = waveform_negative_span(op->snst),
		.font = 12,
		.debug_view = 1,
		.show_folded = tg_toggle_get(GTK_WIDGET(op->debug_layers[TRACE_STAGE_COUNT])),
		.show_amp_smooth = tg_toggle_get(GTK_WIDGET(op->debug_layers[TRACE_STAGE_COUNT + 1])),
		.show_amp_threshold = tg_toggle_get(GTK_WIDGET(op->debug_layers[TRACE_STAGE_COUNT + 2])),
		.show_amp_interval = tg_toggle_get(GTK_WIDGET(op->debug_layers[TRACE_STAGE_COUNT + 3]))};
	render_waveform(
		c, area.width, area.height, op->snst, &options, render_theme_get(RENDER_SCREEN));
}

static void debug_draw_event(GtkDrawingArea *drawing_area, cairo_t *c, int area_width, int area_height, void *data)
{
	GtkWidget *widget = GTK_WIDGET(drawing_area);
	UNUSED(area_width);
	UNUSED(area_height);
	struct output_panel *op = data;
	UNUSED(widget);
	cairo_init(c);

	struct snapshot *snst = op->snst;
	struct processing_buffers *p = snst && !snst->calibrate ? snst->pb : NULL;

	if(p && p->trace &&
		tg_toggle_get(GTK_WIDGET(op->debug_layers[TRACE_STAGE_COUNT + 4])) &&
		p->debug && p->debug_size > 1 && p->sample_rate > 0) {
		double a = p->sample_rate / 10.0;
		double b = MIN(p->sample_rate * 2.0, p->debug_size - 1);
		if(b <= a) return;

		draw_debug_graph(a, b, c, p, op->debug_drawing_area);

		set_signal_color(c, COL_WAVE, snst->is_old);
		cairo_stroke(c);
		GtkAllocation area;
		gtk_widget_get_allocation(widget, &area);
		char axis[64];
		snprintf(axis, sizeof(axis), "%.0f ... %.0f ms", 1000 * a / p->sample_rate,
			1000 * b / p->sample_rate);
		cairo_move_to(c, 8, area.height - 6);
		cairo_show_text(c, axis);
	}
}

static void handle_clear_trace(GtkButton *b, struct output_panel *op)
{
	UNUSED(b);
	if(op->computer) {
		lock_computer(op->computer);
		if(!op->snst->calibrate) {
			memset(op->snst->events, 0, op->snst->events_count * sizeof(uint64_t));
			memset(op->snst->events_tictoc, 0,
				op->snst->events_count * sizeof(unsigned char));
			memset(op->snst->amps, 0, op->snst->amps_count * sizeof(*op->snst->amps));
			memset(op->snst->amps_time, 0,
				op->snst->amps_count * sizeof(*op->snst->amps_time));
			op->snst->trace_zoom = 1.0;
			op->computer->clear_trace = 1;
			op->computer->clear_zero = 1;
		}
		unlock_computer(op->computer);
		gtk_widget_queue_draw(op->paperstrip_drawing_area);
	}
}

/* One turn of the strip, in samples: a beat period, or a second while
 * calibrating; 0 if it is not known */
static double trace_sweep(const struct snapshot *snst)
{
	double sweep = 0;
	if(snst->calibrate)
		sweep = (double)snst->nominal_sr;
	else if(snst->sample_rate > 0 && snst->guessed_bph > 0)
		sweep = snst->sample_rate * 3600. / snst->guessed_bph;
	return isfinite(sweep) && sweep > 0 ? sweep : 0;
}

/* The newest beat on the strip, 0 if there is none */
static uint64_t newest_event(const struct snapshot *snst)
{
	if(!snst || !snst->events || snst->events_count <= 0) return 0;
	if(snst->events_wp < 0 || snst->events_wp >= snst->events_count) return 0;
	return snst->events[snst->events_wp];
}

/* Put the newest beat in the centre of the strip. Returns 0 if there is no beat yet. */
static int center_trace(struct output_panel *op)
{
	struct snapshot *snst = op->snst;
	uint64_t last_ev = newest_event(snst);
	if(!last_ev) return 0;
	double time = snst->timestamp ? snst->timestamp : get_timestamp(snst->is_light);
	double sweep = trace_sweep(snst);
	if(sweep <= 0) return 0;
	double now = sweep * ceil(time / sweep);
	if(!isfinite(now)) return 0;
	// The drawing puts the beat at fmod(age + trace_centering, sweep); the centre is sweep / 2
	double new_centering = fmod(0.5 * sweep - fmod(now - last_ev, sweep), sweep);
	if(new_centering < 0) new_centering += sweep;
	if(!isfinite(new_centering)) return 0;
	snst->trace_centering = new_centering;
	gtk_widget_queue_draw(op->paperstrip_drawing_area);
	return 1;
}

static void handle_center_trace(GtkButton *b, struct output_panel *op)
{
	UNUSED(b);
	center_trace(op);
}

static void shift_trace(struct output_panel *op, double direction)
{
	struct snapshot *snst = op->snst;
	if(!snst) return;
	double chart_width;
	double zoom_factor;
	if(snst->calibrate) {
		chart_width = (double)snst->nominal_sr;
		zoom_factor = paperstrip_zoom_factor(snst);
	} else {
		if(snst->sample_rate <= 0 || snst->guessed_bph <= 0) return;
		chart_width = snst->sample_rate * 3600. / snst->guessed_bph;
		zoom_factor = paperstrip_zoom_factor(snst);
	}
	if(!isfinite(chart_width) || chart_width <= 0 || !isfinite(zoom_factor) || zoom_factor <= 0)
		return;
	// One grid division of the strip; the position is kept within one beat
	double step = chart_width / zoom_factor / PAPERSTRIP_DIVISIONS;
	snst->trace_centering = fmod(snst->trace_centering + step * direction, chart_width);
	if(snst->trace_centering < 0) snst->trace_centering += chart_width;
	gtk_widget_queue_draw(op->paperstrip_drawing_area);
}

static void zoom_trace(struct output_panel *op, double factor)
{
	struct snapshot *snst = op->snst;
	if(!snst) return;
	/* One level of paperstrip_zoom_levels in the direction of factor */
	int i = paperstrip_zoom_index(snst->trace_zoom);
	if(factor > 1 && paperstrip_zoom_levels[i + 1])
		i++;
	else if(factor < 1 && i > 0)
		i--;
	snst->trace_zoom = paperstrip_zoom_levels[i];
	gtk_widget_queue_draw(op->paperstrip_drawing_area);
}

static void handle_paperstrip_setting_change(GtkSpinButton *spin, struct output_panel *op)
{
	UNUSED(spin);
	op->paperstrip_tick_seconds =
		gtk_spin_button_get_value(GTK_SPIN_BUTTON(op->paperstrip_tick_spin));
	op->paperstrip_window_seconds =
		gtk_spin_button_get_value(GTK_SPIN_BUTTON(op->paperstrip_window_spin));
	gtk_widget_queue_draw(op->paperstrip_drawing_area);
	if(!op->updating_paperstrip_settings && op->paperstrip_settings_changed)
		op->paperstrip_settings_changed(op->paperstrip_settings_data,
			op->paperstrip_tick_seconds, op->paperstrip_window_seconds);
}

static void handle_zoom_out(GtkButton *b, struct output_panel *op)
{
	UNUSED(b);
	zoom_trace(op, 0.5);
}

static void handle_zoom_in(GtkButton *b, struct output_panel *op)
{
	UNUSED(b);
	zoom_trace(op, 2);
}

static void handle_zoom_reset(GtkButton *b, struct output_panel *op)
{
	UNUSED(b);
	if(!op->snst) return;
	op->snst->trace_zoom = 1.0;
	gtk_widget_queue_draw(op->paperstrip_drawing_area);
}

static void handle_left(GtkButton *b, struct output_panel *op)
{
	UNUSED(b);
	shift_trace(op, -1);
}

static void handle_right(GtkButton *b, struct output_panel *op)
{
	UNUSED(b);
	shift_trace(op, 1);
}

/* While calibrating, the waveform panels are meaningless: show instructions instead */
/* TRANSLATORS: title of the paperstrip panel */
#define TITLE_PAPERSTRIP N_("Paperstrip: beat timing over time")
/* TRANSLATORS: title of the paperstrip panel while calibrating */
#define TITLE_PAPERSTRIP_CAL N_("Paperstrip: reference ticks")

/* ---- Trend page: long-term statistics recorded by trend.c ---- */

/* The height the Trend area asks for, set after the draw: resizing while
 * drawing is not allowed */
static gboolean apply_trend_min_height(gpointer data)
{
	GtkWidget *widget = data;
	if(!gtk_widget_in_destruction(widget))
		gtk_widget_set_size_request(widget, 300,
			GPOINTER_TO_INT(g_object_get_data(G_OBJECT(widget), "min-height")));
	g_object_unref(widget);
	return G_SOURCE_REMOVE;
}

/* The range chosen on the Trend still belongs to it: the Trend has not started over */
static int trend_selection_shown(struct output_panel *op)
{
	return op->trend_selection && op->trend && op->trend->start_us == op->trend_sel_origin;
}

/* What the Trend page is drawn with: the text size follows the window */
static void trend_options(GtkWidget *widget, struct output_panel *op, struct trend_render_options *o)
{
	int font = tg_window_width(widget) / 90;
	if(font < 12) font = 12;
	*o = (struct trend_render_options){
		.sections = TREND_RENDER_STATS | TREND_RENDER_GRAPHS,
		.compact = 1,
		.span_s = op->trend_span_s,
		.rate_range = op->trend_rate_range,
		.be_range = op->trend_be_range,
		.font = font,
		.calibrating = op->snst && op->snst->calibrate,
		.paused = op->paused,
		.now_tic_amp = op->snst ? op->snst->tic_amp : 0,
		.now_toc_amp = op->snst ? op->snst->toc_amp : 0,
		.selection = trend_selection_shown(op),
		.selection_t0 = op->trend_sel_from,
		.selection_t1 = op->trend_sel_to,
	};
}

static void trend_draw_event(GtkDrawingArea *drawing_area, cairo_t *c, int area_width, int area_height, void *data)
{
	GtkWidget *widget = GTK_WIDGET(drawing_area);
	UNUSED(area_width);
	UNUSED(area_height);
	struct output_panel *op = data;
	GtkAllocation a;
	gtk_widget_get_allocation(widget, &a);
	struct trend_render_options o;
	trend_options(widget, op, &o);
	// Room for the statistics and the graphs: the page scrolls if the window is smaller
	int min_height = (int)ceil(render_trend_min_height(op->trend, a.width, o.font));
	if(min_height != GPOINTER_TO_INT(g_object_get_data(G_OBJECT(widget), "min-height"))) {
		g_object_set_data(G_OBJECT(widget), "min-height", GINT_TO_POINTER(min_height));
		g_idle_add(apply_trend_min_height, g_object_ref(widget));
	}
	render_trend(c, a.width, a.height, op->trend, &o, render_theme_get(RENDER_SCREEN));
}

/* ---- Deleting a range of the Trend (TG-45) ----
 *
 * Dragging over the graphs, in either direction and whatever the height, chooses a
 * time range, shaded on the three graphs; a click or Escape forgets it. Nothing is
 * deleted until "Delete selected range", which asks first: there is no undo. */

/* The label under the graphs and the delete button, for the range chosen */
static void update_trend_selection_controls(struct output_panel *op)
{
	if(!op->trend_selection_label) return;
	struct trend *t = op->trend;
	if(op->trend_selection && !trend_selection_shown(op)) {
		op->trend_selection = 0; // the Trend started over: the range was another one's
		op->trend_dragging = 0;
	}
	char text[160] = "";
	int n = 0, deletable = 0;
	if(op->trend_selection) {
		deletable = trend_range_deletable(t, op->trend_sel_from, op->trend_sel_to);
		char a[32], b[32];
		format_duration(a, sizeof(a), fmin(op->trend_sel_from, op->trend_sel_to));
		format_duration(b, sizeof(b), fmax(op->trend_sel_from, op->trend_sel_to));
		n = trend_range_count(t, op->trend_sel_from, op->trend_sel_to);
		if(!n)
			/* TRANSLATORS: Trend page: the range chosen by dragging over the graphs, a time without readings (a silence); the %s are times since the start such as 1:05:30 */
			snprintf(text, sizeof(text), _("Selected %s to %s: no readings"), a, b);
		else if(n == 1)
			/* TRANSLATORS: Trend page: the range chosen by dragging over the graphs; the %s are times since the start such as 1:05:30 */
			snprintf(text, sizeof(text), _("Selected %s to %s: 1 reading"), a, b);
		else
			/* TRANSLATORS: Trend page: the range chosen by dragging over the graphs; the %s are times since the start such as 1:05:30, %d is 2 or more */
			snprintf(text, sizeof(text), _("Selected %s to %s: %d readings"), a, b, n);
	} else if(t && t->count)
		snprintf(text, sizeof(text), "%s", _("Drag across the graphs to select a range"));
	if(strcmp(gtk_label_get_text(GTK_LABEL(op->trend_selection_label)), text))
		gtk_label_set_text(GTK_LABEL(op->trend_selection_label), text);
	// A range without readings (a silence) can be cut out too
	gtk_widget_set_sensitive(op->trend_delete_button, deletable && op->trend_editing);
}

static void trend_selection_changed(struct output_panel *op)
{
	update_trend_selection_controls(op);
	gtk_widget_queue_draw(op->trend_drawing_area);
}

void op_clear_trend_selection(struct output_panel *op)
{
	op->trend_selection = 0;
	op->trend_dragging = 0;
	if(op->trend_drawing_area) trend_selection_changed(op);
}

void op_set_trend_editing(struct output_panel *op, int enabled)
{
	if(op->trend_editing == !!enabled) return;
	op->trend_editing = !!enabled;
	update_trend_selection_controls(op);
}

void op_set_trend_changed_callback(
	struct output_panel *op, void (*callback)(void *, struct output_panel *), void *data)
{
	op->trend_changed = callback;
	op->trend_changed_data = data;
}

/* The time under x, on the axis the graphs are drawn with now; 0 without readings */
static int trend_time_at(GtkWidget *widget, struct output_panel *op, double x, double *tm)
{
	GtkAllocation a;
	gtk_widget_get_allocation(widget, &a);
	struct trend_render_options o;
	trend_options(widget, op, &o);
	struct trend_time_axis axis;
	if(!render_trend_time_axis(op->trend, a.width, &o, &axis)) return 0;
	*tm = render_trend_time_at(&axis, x);
	return 1;
}

/* Choosing a range of the Trend with the mouse: press, drag, release with
 * the first button at x (pixels in the area), and Escape. Each returns 1 if
 * it used the event. A GtkGestureDrag and a GtkEventControllerKey (below)
 * pass the events on. */
static int trend_press(GtkWidget *area, struct output_panel *op, double x)
{
	double tm;
	if(!trend_time_at(area, op, x, &tm)) return 0;
	gtk_widget_grab_focus(area); // for Escape
	op->trend_dragging = 1;
	op->trend_press_x = x;
	op->trend_sel_from = op->trend_sel_to = tm;
	op->trend_sel_origin = op->trend->start_us;
	op->trend_selection = 0; // a click forgets the range; a drag chooses a new one
	trend_selection_changed(op);
	return 1;
}

static int trend_drag(GtkWidget *area, struct output_panel *op, double x)
{
	double tm;
	if(!op->trend_dragging || !trend_time_at(area, op, x, &tm)) return 0;
	op->trend_sel_to = tm;
	if(fabs(x - op->trend_press_x) >= 3) op->trend_selection = 1;
	trend_selection_changed(op);
	return 1;
}

static int trend_release(GtkWidget *area, struct output_panel *op, double x)
{
	if(!op->trend_dragging) return 0;
	double tm;
	if(trend_time_at(area, op, x, &tm) && fabs(x - op->trend_press_x) >= 3) {
		op->trend_sel_to = tm;
		op->trend_selection = 1;
	}
	op->trend_dragging = 0;
	trend_selection_changed(op);
	return 1;
}

static int trend_escape(struct output_panel *op)
{
	if(!(op->trend_selection || op->trend_dragging)) return 0;
	op_clear_trend_selection(op);
	return 1;
}

/* The drag gesture (first button) and the key controller of the Trend area
 * pass the position or the key on */
static GtkWidget *gesture_widget(GtkGestureDrag *g)
{
	return gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(g));
}

/* The gesture gives where it began, then offsets from there */
static void trend_drag_begin(GtkGestureDrag *g, double x, double y, struct output_panel *op)
{
	UNUSED(y);
	op->trend_drag_x0 = x;
	trend_press(gesture_widget(g), op, x);
}

static void trend_drag_update(GtkGestureDrag *g, double dx, double dy, struct output_panel *op)
{
	UNUSED(dy);
	trend_drag(gesture_widget(g), op, op->trend_drag_x0 + dx);
}

static void trend_drag_end(GtkGestureDrag *g, double dx, double dy, struct output_panel *op)
{
	UNUSED(dy);
	trend_release(gesture_widget(g), op, op->trend_drag_x0 + dx);
}

static gboolean trend_key_pressed(GtkEventControllerKey *k, guint keyval, guint keycode,
	GdkModifierType state, struct output_panel *op)
{
	UNUSED(k);
	UNUSED(keycode);
	UNUSED(state);
	return keyval == GDK_KEY_Escape && trend_escape(op);
}

/* The range of the Trend whose deletion is asked */
struct range_deletion {
	struct output_panel *op;
	GtkWidget *panel; // op->panel, held: op is freed when its tab is removed
	struct trend *t;
	double from, to;
	gint64 origin;
};

static void range_deletion_free(void *data)
{
	struct range_deletion *r = data;
	g_object_unref(r->panel);
	g_free(r);
}

static void range_deletion_answered(GtkWidget *dialog, int response, void *data)
{
	UNUSED(dialog);
	struct range_deletion *r = data;
	// Its tab removed meanwhile: op is gone
	if(response != GTK_RESPONSE_ACCEPT || !gtk_widget_get_parent(r->panel)) return;
	struct output_panel *op = r->op;
	/* The main loop ran meanwhile: the live Trend may have got readings (the range is
	 * in times, so it holds) or started over (another range: nothing is deleted) */
	if(op->trend != r->t || r->t->start_us != r->origin || !op->trend_editing) {
		update_trend_selection_controls(op);
		return;
	}
	trend_delete_range(r->t, r->from, r->to);
	op_clear_trend_selection(op);
	correlations_queue_draw(op);
	if(op->trend_changed) op->trend_changed(op->trend_changed_data, op);
}

/* "Delete selected range": after asking, the readings of the range go from the Trend */
static void handle_trend_delete(GtkButton *b, struct output_panel *op)
{
	UNUSED(b);
	struct trend *t = op->trend;
	if(!trend_selection_shown(op) || !op->trend_editing) return;
	double from = fmin(op->trend_sel_from, op->trend_sel_to);
	double to = fmax(op->trend_sel_from, op->trend_sel_to);
	gint64 origin = op->trend_sel_origin;
	if(!trend_range_deletable(t, from, to)) return;
	int n = trend_range_count(t, from, to);

	char a[32], c[32];
	format_duration(a, sizeof(a), fmax(0, from));
	format_duration(c, sizeof(c), fmin(to, fmax(trend_elapsed(t), from)));
	gchar *question = n == 0 ?
				 /* TRANSLATORS: question before deleting a range of the Trend without readings (a silence) */
		g_strdup(_("Delete this range of the Trend, which has no readings?"))
				 : n == 1 ?
					  /* TRANSLATORS: question before deleting readings of the Trend */
			g_strdup(_("Delete 1 reading of the Trend?"))
					  :
					  /* TRANSLATORS: question before deleting readings of the Trend; %d is 2 or more */
			g_strdup_printf(_("Delete %d readings of the Trend?"), n);
	/* TRANSLATORS: before deleting a range of the Trend; the %s are times since the start such as 1:05:30 */
	gchar *detail = g_strdup_printf(_("From %s to %s since the start. The range is cut "
					  "out: the readings after it move back so that the two "
					  "parts meet, the recording gets shorter by that time, "
					  "and the statistics are computed again. This cannot be "
					  "undone; the session file is not changed until it is "
					  "saved."),
		a, c);
	// The marks of events in the range go with it
	int marks = trend_range_mark_count(t, from, to);
	if(marks) {
		gchar *more = marks == 1 ?
					 /* TRANSLATORS: added to the question before deleting a range of the Trend */
			g_strdup(_("The mark of an event in the range is deleted too."))
					 :
					 /* TRANSLATORS: added to the question before deleting a range of the Trend; %d is 2 or more */
			g_strdup_printf(_("The %d marks of events in the range are deleted too."), marks);
		gchar *both = g_strdup_printf("%s %s", detail, more);
		g_free(detail);
		g_free(more);
		detail = both;
	}
	GtkWidget *d = gtk_message_dialog_new(tg_widget_window(op->panel),
		GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_QUESTION,
		GTK_BUTTONS_NONE, "%s", question);
	gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d), "%s", detail);
	gtk_dialog_add_button(GTK_DIALOG(d), _("_Cancel"), GTK_RESPONSE_CANCEL);
	/* TRANSLATORS: button of the question before deleting readings of the Trend */
	GtkWidget *yes = gtk_dialog_add_button(GTK_DIALOG(d), _("_Delete"), GTK_RESPONSE_ACCEPT);
	tg_add_class(yes, TG_CLASS_DESTRUCTIVE);
	gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_CANCEL);
	g_free(question);
	g_free(detail);
	struct range_deletion *r = g_new(struct range_deletion, 1);
	r->op = op;
	r->panel = g_object_ref(op->panel);
	r->t = t;
	r->from = from;
	r->to = to;
	r->origin = origin;
	tg_dialog_open(d, range_deletion_answered, r, range_deletion_free);
}

void op_reset_trend(struct output_panel *op)
{
	trend_reset(op->trend);
	op_clear_trend_selection(op);
	gtk_widget_queue_draw(op->trend_drawing_area);
	correlations_queue_draw(op);
}

void op_set_trend_reset_callback(
	struct output_panel *op, void (*request)(void *, struct output_panel *), void *data)
{
	op->trend_reset_request = request;
	op->trend_reset_data = data;
}

static void handle_trend_reset(GtkButton *b, struct output_panel *op)
{
	UNUSED(b);
	if(op->trend_reset_request)
		op->trend_reset_request(op->trend_reset_data, op);
	else
		op_reset_trend(op);
}

static void handle_settling_setting(GtkSpinButton *spin, struct output_panel *op)
{
	if(op->settling_setting_changed)
		op->settling_setting_changed(
			op->settling_setting_data, gtk_spin_button_get_value_as_int(spin));
}

void op_set_settling_setting(
	struct output_panel *op, int seconds, void (*callback)(void *, int), void *data)
{
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(op->settling_spin), seconds);
	op->settling_setting_changed = callback;
	op->settling_setting_data = data;
}

void op_update_settling_status(struct output_panel *op)
{
	if(!op || !op->settling_status || !op->trend) return;
	gint64 remaining = op->trend->settling_until_us - audio_clock_us();
	char text[80];
	if(remaining > 0)
		snprintf(text, sizeof(text), _("Settling: %d s remaining"),
			(int)((remaining + 999999) / 1000000));
	else
		text[0] = '\0';
	if(strcmp(gtk_label_get_text(GTK_LABEL(op->settling_status)), text))
		gtk_label_set_text(GTK_LABEL(op->settling_status), text);
}

static void handle_trend_rate_range(GtkComboBox *b, struct output_panel *op)
{
	const gchar *id = gtk_combo_box_get_active_id(b);
	op->trend_rate_range = id ? atoi(id) : 0;
	gtk_widget_queue_draw(op->trend_drawing_area);
	correlations_queue_draw(op);
}

static void handle_trend_be_range(GtkComboBox *b, struct output_panel *op)
{
	const gchar *id = gtk_combo_box_get_active_id(b);
	op->trend_be_range = id ? atoi(id) : 0;
	if(op->trend_be_combo &&
		g_strcmp0(gtk_combo_box_get_active_id(GTK_COMBO_BOX(op->trend_be_combo)), id))
		gtk_combo_box_set_active_id(GTK_COMBO_BOX(op->trend_be_combo), id);
	if(op->correlation_be_combo &&
		g_strcmp0(gtk_combo_box_get_active_id(GTK_COMBO_BOX(op->correlation_be_combo)), id))
		gtk_combo_box_set_active_id(GTK_COMBO_BOX(op->correlation_be_combo), id);
	gtk_widget_queue_draw(op->trend_drawing_area);
	correlations_queue_draw(op);
}

GtkWidget *op_create_trend_be_combo(struct output_panel *op)
{
	GtkWidget *combo = gtk_combo_box_text_new();
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(combo), "0", _("All"));
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(combo), "1", "< 1 ms");
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(combo), "2", "< 2 ms");
	char id[16];
	snprintf(id, sizeof(id), "%d", op->trend_be_range);
	gtk_combo_box_set_active_id(GTK_COMBO_BOX(combo), id);
	g_signal_connect(combo, "changed", G_CALLBACK(handle_trend_be_range), op);
	return combo;
}

static void handle_trend_span(GtkComboBox *b, struct output_panel *op)
{
	const gchar *id = gtk_combo_box_get_active_id(b);
	op->trend_span_s = id ? atoi(id) : 0;
	if(op->trend_span_combo &&
		g_strcmp0(gtk_combo_box_get_active_id(GTK_COMBO_BOX(op->trend_span_combo)), id))
		gtk_combo_box_set_active_id(GTK_COMBO_BOX(op->trend_span_combo), id);
	if(op->correlation_span_combo &&
		g_strcmp0(
			gtk_combo_box_get_active_id(GTK_COMBO_BOX(op->correlation_span_combo)), id))
		gtk_combo_box_set_active_id(GTK_COMBO_BOX(op->correlation_span_combo), id);
	gtk_widget_queue_draw(op->trend_drawing_area);
	correlations_queue_draw(op);
}

GtkWidget *op_create_trend_span_combo(struct output_panel *op)
{
	GtkWidget *combo = gtk_combo_box_text_new();
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(combo), "0", _("All"));
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(combo), "3600", _("Last 1 h"));
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(combo), "21600", _("Last 6 h"));
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(combo), "86400", _("Last 24 h"));
	char id[16];
	snprintf(id, sizeof(id), "%d", op->trend_span_s);
	gtk_combo_box_set_active_id(GTK_COMBO_BOX(combo), id);
	g_signal_connect(combo, "changed", G_CALLBACK(handle_trend_span), op);
	return combo;
}

/* Wrap a panel in a frame with a small title on top */
/* A panel with a dimmed title above it (DESIGN-GUIDE.md, 4.1). The child
 * goes in a box of the given style class: TG_CLASS_INSTRUMENT for drawings
 * on black, TG_CLASS_CARD for controls. The title stays a GtkFrame label, so
 * that set_frame_title() can change it. */
static GtkWidget *titled_panel(GtkWidget *child, const char *title, const char *style)
{
	GtkWidget *frame = tg_add_class(gtk_frame_new(title), TG_CLASS_PANEL);
	gtk_frame_set_label_align(GTK_FRAME(frame), 0);
	GtkWidget *label = gtk_frame_get_label_widget(GTK_FRAME(frame));
	if(label) tg_add_class(tg_add_class(label, TG_CLASS_DIM), TG_CLASS_CAPTION);
	GtkWidget *box = tg_add_class(gtk_box_new(GTK_ORIENTATION_VERTICAL, 0), style);
	tg_box_pack(GTK_BOX(box), child, TRUE, TRUE, 0);
	tg_container_add(frame, box);
	return frame;
}

/* A drawing on black with its title above it */
static GtkWidget *titled_frame(GtkWidget *child, const char *title)
{
	return titled_panel(child, title, TG_CLASS_INSTRUMENT);
}

/* A paperstrip button: a symbolic icon, or a short text when icon is NULL */
static GtkWidget *strip_button(const char *icon, const char *text, const char *tooltip)
{
	GtkWidget *button = icon ? gtk_button_new_from_icon_name(icon)
				 : gtk_button_new_with_label(text);
	gtk_widget_set_tooltip_text(button, tooltip);
	return button;
}

static void set_frame_title(GtkWidget *frame, const char *title)
{
	const gchar *current = gtk_frame_get_label(GTK_FRAME(frame));
	if(!current || strcmp(current, title)) gtk_frame_set_label(GTK_FRAME(frame), title);
}

void op_update_trend_pages(struct output_panel *op)
{
	if(!op->trend_page || !op->correlations_page) return;
	int show = op->computer || op->trend;
	gtk_widget_set_visible(op->trend_page, show);
	gtk_widget_set_visible(op->correlations_page, show);
	const gchar *current = gtk_stack_get_visible_child_name(GTK_STACK(op->right_stack));
	if(!show && current && (!strcmp(current, "trend") || !strcmp(current, "correlations")))
		gtk_stack_set_visible_child_name(GTK_STACK(op->right_stack), "panels");
	update_trend_selection_controls(op);
}

static void update_right_side(struct output_panel *op)
{
	int cal = op->snst && op->snst->calibrate;
	int diagnostic = op->algorithm_diagnostics && !cal;
	GtkWidget *calibration =
		gtk_stack_get_child_by_name(GTK_STACK(op->right_stack), "calibration");
	const gchar *current = gtk_stack_get_visible_child_name(GTK_STACK(op->right_stack));
	// Out of calibration, keep the page the user chose (waveforms or trend)
	const char *page = cal ? "calibration"
		: diagnostic   ? "algorithm-debug"
		: current && strcmp(current, "calibration") && strcmp(current, "algorithm-debug")
		? current
		: "panels";
	if(cal) gtk_widget_show(calibration);
	if(!current || strcmp(current, page))
		gtk_stack_set_visible_child_name(GTK_STACK(op->right_stack), page);
	if(!cal) gtk_widget_hide(calibration);
	gtk_widget_set_visible(op->right_switcher, !cal && !diagnostic);
	gtk_widget_set_sensitive(op->right_switcher, !cal && !diagnostic);

	set_frame_title(op->paperstrip_frame, cal ? _(TITLE_PAPERSTRIP_CAL) : _(TITLE_PAPERSTRIP));
}

void op_set_algorithm_diagnostics(struct output_panel *op, int enabled)
{
	if(!op || !op->computer || op->algorithm_diagnostics == !!enabled) return;
	GtkWidget *page =
		gtk_stack_get_child_by_name(GTK_STACK(op->right_stack), "algorithm-debug");
	if(enabled) {
		const char *current = gtk_stack_get_visible_child_name(GTK_STACK(op->right_stack));
		g_free(op->previous_right_page);
		op->previous_right_page = g_strdup(current);
		op->algorithm_diagnostics = 1;
		gtk_widget_show(page);
		algorithm_trace_enable(1);
	} else {
		algorithm_trace_enable(0);
		op->algorithm_diagnostics = 0;
		GtkWidget *previous = op->previous_right_page
			? gtk_stack_get_child_by_name(
				  GTK_STACK(op->right_stack), op->previous_right_page)
			: NULL;
		if(previous && gtk_widget_get_visible(previous))
			gtk_stack_set_visible_child(GTK_STACK(op->right_stack), previous);
		else
			gtk_stack_set_visible_child_name(GTK_STACK(op->right_stack), "panels");
		gtk_widget_hide(page);
		g_clear_pointer(&op->previous_right_page, g_free);
	}
	update_right_side(op);
}

static GtkWidget *make_calibration_instructions(struct output_panel *op)
{
	const char *markup =
		/* TRANSLATORS: keep cal (wait), cal (acq.), cal (done), cal (fail) in English, they are shown like that in the results bar.
		 * Also keep the word "done" in English where it is mentioned as a status, and keep the markup tags. */
		_("<span size='x-large' weight='bold'>Calibration in progress</span>\n"
		  "\n"
		  "Calibration measures how fast your sound card clock really runs, so that "
		  "rates are not skewed by the computer. With default settings it takes about 15 minutes (900 ticks).\n"
		  "\n"
		  "<b>1. Use a quartz reference</b>\n"
		  "Place a quartz watch or clock that ticks once per second (an analog one with "
		  "a seconds hand) very close to the microphone, ideally touching it. "
		  "Its accuracy becomes your calibration accuracy.\n"
		  "\n"
		  "<b>2. Keep it quiet</b>\n"
		  "Work in a quiet room, switch off nearby fans and speakers, and do not touch "
		  "the desk while calibrating. Raise the microphone gain only as far as needed to "
		  "hear the tick clearly without distortion.\n"
		  "\n"
		  "<b>3. Watch the status at the top</b>\n"
		  "<b>cal (wait)</b>: no steady 1 tick per second found yet, check the setup.\n"
		  "<b>cal (acq.) NN %</b>: collecting ticks, leave everything untouched.\n"
		  "<b>cal (done) \302\261X.X s/d</b>: finished. The value is copied to the "
		  "<b>cal</b> field and saved.\n"
		  "<b>cal (fail)</b>: the signal was too irregular. Improve the setup and start again.\n"
		  "\n"
		  "<b>4. Finish</b>\n"
		  "When it shows <b>done</b>, click the <b>Stop calibration</b> button above or "
		  "choose it in the menu to "
		  "return to normal measurement. Repeat once to confirm the result is consistent, "
		  "and calibrate again whenever you change the audio input or the sample rate.");

	GtkWidget *label = gtk_label_new(NULL);
	gtk_label_set_markup(GTK_LABEL(label), markup);
	gtk_label_set_wrap(GTK_LABEL(label), TRUE);
	gtk_label_set_max_width_chars(GTK_LABEL(label), 80);
	gtk_label_set_xalign(GTK_LABEL(label), 0);
	gtk_widget_set_halign(label, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(label, GTK_ALIGN_CENTER);
	gtk_widget_set_margin_start(label, 20);
	gtk_widget_set_margin_end(label, 20);
	gtk_widget_set_margin_top(label, 20);
	gtk_widget_set_margin_bottom(label, 20);

	// Scroll if the window is too small to show everything
	GtkWidget *scroll = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(
		GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	tg_container_add(scroll, label);

	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	op->calibration_estimate_label =
		gtk_label_new(_("Provisional estimate: insufficient data"));
	gtk_label_set_xalign(GTK_LABEL(op->calibration_estimate_label), 0);
	gtk_label_set_wrap(GTK_LABEL(op->calibration_estimate_label), TRUE);
	gtk_widget_set_margin_start(op->calibration_estimate_label, 20);
	gtk_widget_set_margin_end(op->calibration_estimate_label, 20);
	GtkWidget *notice =
		gtk_label_new(_("The estimate may change; completing calibration is recommended."));
	gtk_label_set_xalign(GTK_LABEL(notice), 0);
	gtk_label_set_wrap(GTK_LABEL(notice), TRUE);
	gtk_widget_set_margin_start(notice, 20);
	gtk_widget_set_margin_end(notice, 20);
	op->calibration_stop_button = gtk_button_new_with_label(_("Stop calibration"));
	gtk_widget_set_halign(op->calibration_stop_button, GTK_ALIGN_END);
	gtk_widget_set_margin_start(op->calibration_stop_button, 20);
	gtk_widget_set_margin_end(op->calibration_stop_button, 20);
	tg_box_pack(GTK_BOX(box), op->calibration_estimate_label, FALSE, FALSE, 0);
	tg_box_pack(GTK_BOX(box), notice, FALSE, FALSE, 0);
	tg_box_pack(GTK_BOX(box), op->calibration_stop_button, FALSE, FALSE, 0);
	tg_box_pack(GTK_BOX(box), scroll, TRUE, TRUE, 0);
	return box;
}

void op_set_snapshot(struct output_panel *op, struct snapshot *snst)
{
	op->snst = snst;
	if(snst->cal_state == 1)
		gtk_label_set_text(
			GTK_LABEL(op->calibration_estimate_label), _("Calibration complete"));
	else if(snst->cal_state == -1)
		gtk_label_set_text(GTK_LABEL(op->calibration_estimate_label),
			_("Calibration fit failed; improve the signal and try again."));
	else if(snst->cal_estimate_available) {
		char value[32];
		int e = snst->cal_estimate_result;
		// "≈ −1.7": a tilde before a minus sign reads as two tildes
		snprintf(value, sizeof(value), "\xE2\x89\x88 %s%d.%d", e < 0 ? "\xE2\x88\x92" : "+", abs(e) / 10, abs(e) % 10);
		/* TRANSLATORS: calibration; %s is an approximate value such as "≈ −1.7" */
		char *text = g_strdup_printf(_("Provisional estimate: %s s/d"), value);
		// The sign is that of the sound card: the ticks lean the other way
		const char *sign = e < 0 ? _("The sound card runs slow: on the paperstrip the reference ticks lean as a watch that gains.")
			: e > 0		 ? _("The sound card runs fast: on the paperstrip the reference ticks lean as a watch that loses.")
					 : NULL;
		char *all = sign ? g_strdup_printf("%s\n%s", text, sign) : g_strdup(text);
		gtk_label_set_text(GTK_LABEL(op->calibration_estimate_label), all);
		g_free(all);
		g_free(text);
	} else
		gtk_label_set_text(GTK_LABEL(op->calibration_estimate_label),
			_("Provisional estimate: insufficient data"));
	if(op->snst && op->snst->trace_zoom <= 0) op->snst->trace_zoom = 1.0;
	update_detection_status(op);
	gtk_widget_set_sensitive(op->clear_button, !snst->calibrate);
	gtk_widget_set_sensitive(op->paperstrip_tick_spin, !snst->calibrate);
	gtk_widget_set_sensitive(op->paperstrip_window_spin, !snst->calibrate);
	update_right_side(op);
	correlations_update(op);
	// New readings may fall in the range chosen on the Trend
	update_trend_selection_controls(op);
	if(op->algorithm_diagnostics) debug_redraw(op);
}

void op_set_paperstrip_settings(struct output_panel *op, double tick_seconds, double window_seconds)
{
	op->updating_paperstrip_settings = 1;
	op->paperstrip_tick_seconds = tick_seconds;
	op->paperstrip_window_seconds = window_seconds;
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(op->paperstrip_tick_spin), tick_seconds);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(op->paperstrip_window_spin), window_seconds);
	op->updating_paperstrip_settings = 0;
	gtk_widget_queue_draw(op->paperstrip_drawing_area);
}

void op_set_paperstrip_settings_callback(
	struct output_panel *op, void (*callback)(void *, double, double), void *data)
{
	op->paperstrip_settings_changed = callback;
	op->paperstrip_settings_data = data;
}

void op_set_border(struct output_panel *op, int i)
{
	tg_set_margin(op->panel, i);
}

void op_destroy(struct output_panel *op)
{
	if(op->computer) algorithm_trace_enable(0);
	g_free(op->previous_right_page);
	trend_free(op->trend);
	snapshot_destroy(op->snst);
	free(op);
}

/* A new panel: everything not named here starts as 0 or NULL */
static void init_panel_state(
	struct output_panel *op, struct computer *comp, struct snapshot *snst)
{
	*op = (struct output_panel){
		.computer = comp,
		.snst = snst,
		.audio_status = -1,
		.paperstrip_tick_seconds = 10.0,
		.paperstrip_window_seconds = 60.0,
		// Only the live panel records; a snapshot tab gets a frozen copy, if any
		.trend = comp ? trend_new() : NULL,
		.correlation_position = -1,
		.shown_detection_status = DETECTION_STATUS_OK,
		.trend_editing = 1,
	};
}

/* The readouts, in a black rounded panel */
static void add_readouts(struct output_panel *op)
{
	GtkWidget *readouts =
		tg_add_class(gtk_box_new(GTK_ORIENTATION_VERTICAL, 0), TG_CLASS_INSTRUMENT);
	tg_box_pack(GTK_BOX(op->panel), readouts, FALSE, TRUE, 0);
	op->output_drawing_area = gtk_drawing_area_new();
	gtk_widget_set_size_request(op->output_drawing_area, 0, OUTPUT_WINDOW_HEIGHT);
	tg_box_pack(GTK_BOX(readouts), op->output_drawing_area, TRUE, TRUE, 0);
	tg_set_draw_func(op->output_drawing_area, output_draw_event, op);
}

/* A group of linked buttons of the paperstrip */
static GtkWidget *strip_button_group(void)
{
	return tg_add_class(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0), TG_CLASS_LINKED);
}

static void add_strip_move_buttons(struct output_panel *op, GtkWidget *row)
{
	GtkWidget *move_box = strip_button_group();
	tg_box_pack(GTK_BOX(row), move_box, FALSE, FALSE, 0);

	GtkWidget *left_button = strip_button("pan-start-symbolic", NULL,
		/* TRANSLATORS: tooltip of the paperstrip button with a left arrow */
		_("Move the trace to the left"));
	tg_box_pack(GTK_BOX(move_box), left_button, FALSE, FALSE, 0);
	g_signal_connect(left_button, "clicked", G_CALLBACK(handle_left), op);

	GtkWidget *right_button = strip_button("pan-end-symbolic", NULL,
		/* TRANSLATORS: tooltip of the paperstrip button with a right arrow */
		_("Move the trace to the right"));
	tg_box_pack(GTK_BOX(move_box), right_button, FALSE, FALSE, 0);
	g_signal_connect(right_button, "clicked", G_CALLBACK(handle_right), op);
}

static void add_strip_zoom_buttons(struct output_panel *op, GtkWidget *row)
{
	GtkWidget *zoom_box = strip_button_group();
	tg_box_pack_end(GTK_BOX(row), zoom_box, FALSE, FALSE, 0);

	GtkWidget *zoom_out_button = strip_button("value-decrease-symbolic", NULL,
		/* TRANSLATORS: tooltip of the paperstrip zoom button with a minus sign */
		_("Zoom out"));
	tg_box_pack(GTK_BOX(zoom_box), zoom_out_button, FALSE, FALSE, 0);
	g_signal_connect(zoom_out_button, "clicked", G_CALLBACK(handle_zoom_out), op);

	GtkWidget *zoom_reset_button = strip_button(NULL, "1x",
		/* TRANSLATORS: tooltip of the paperstrip zoom button "1x" */
		_("Zoom to the original size"));
	tg_box_pack(GTK_BOX(zoom_box), zoom_reset_button, FALSE, FALSE, 0);
	g_signal_connect(zoom_reset_button, "clicked", G_CALLBACK(handle_zoom_reset), op);

	GtkWidget *zoom_in_button = strip_button("value-increase-symbolic", NULL,
		/* TRANSLATORS: tooltip of the paperstrip zoom button with a plus sign */
		_("Zoom in"));
	tg_box_pack(GTK_BOX(zoom_box), zoom_in_button, FALSE, FALSE, 0);
	g_signal_connect(zoom_in_button, "clicked", G_CALLBACK(handle_zoom_in), op);
}

/* Move the trace, center and clear it, and zoom, in three groups */
static void add_strip_buttons(struct output_panel *op, GtkWidget *column)
{
	GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, TG_SPACE_MD);
	tg_box_pack(GTK_BOX(column), row, FALSE, TRUE, 0);
	add_strip_move_buttons(op, row);

	/* TRANSLATORS: paperstrip button: center the trace. Short, shown in a narrow button */
	GtkWidget *center_button = gtk_button_new_with_label(_("Center"));
	tg_box_pack(GTK_BOX(row), center_button, TRUE, TRUE, 0);
	g_signal_connect(center_button, "clicked", G_CALLBACK(handle_center_trace), op);

	if(op->computer) {
		/* TRANSLATORS: paperstrip button: erase the trace. Short, shown in a narrow button */
		op->clear_button = gtk_button_new_with_label(_("Clear"));
		tg_box_pack(GTK_BOX(row), op->clear_button, TRUE, TRUE, 0);
		g_signal_connect(op->clear_button, "clicked", G_CALLBACK(handle_clear_trace), op);
		gtk_widget_set_sensitive(op->clear_button, !op->snst->calibrate);
	}

	add_strip_zoom_buttons(op, row);
}

/* The time marks and the time span of the paperstrip */
static void add_strip_settings(struct output_panel *op, GtkWidget *column)
{
	GtkWidget *settings_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, TG_SPACE_SM);
	tg_box_pack(GTK_BOX(column), settings_box, FALSE, TRUE, 0);
	/* TRANSLATORS: paperstrip setting: time between marks on the vertical (Y) axis. Short */
	GtkWidget *tick_label = tg_add_class(gtk_label_new(_("Y mark (s)")), TG_CLASS_DIM);
	tg_box_pack(GTK_BOX(settings_box), tick_label, FALSE, FALSE, 0);
	op->paperstrip_tick_spin = gtk_spin_button_new_with_range(0.01, 3600, 1);
	gtk_spin_button_set_digits(GTK_SPIN_BUTTON(op->paperstrip_tick_spin), 2);
	// + and - change the mark by 1 s (page keys by 10 s); finer values can be typed
	gtk_spin_button_set_increments(GTK_SPIN_BUTTON(op->paperstrip_tick_spin), 1, 10);
	gtk_editable_set_width_chars(GTK_EDITABLE(op->paperstrip_tick_spin), 6);
	gtk_widget_set_tooltip_text(op->paperstrip_tick_spin,
		_("Time between marks on the vertical axis, in seconds."));
	tg_box_pack(GTK_BOX(settings_box), op->paperstrip_tick_spin, FALSE, FALSE, 0);
	g_signal_connect(op->paperstrip_tick_spin, "value_changed",
		G_CALLBACK(handle_paperstrip_setting_change), op);

	/* TRANSLATORS: paperstrip setting: time span shown on the vertical (Y) axis. Short */
	GtkWidget *window_label = tg_add_class(gtk_label_new(_("Y window (s)")), TG_CLASS_DIM);
	gtk_widget_set_margin_start(window_label, TG_SPACE_SM);
	tg_box_pack(GTK_BOX(settings_box), window_label, FALSE, FALSE, 0);
	op->paperstrip_window_spin = gtk_spin_button_new_with_range(10, 86400, 10);
	gtk_spin_button_set_digits(GTK_SPIN_BUTTON(op->paperstrip_window_spin), 0);
	gtk_editable_set_width_chars(GTK_EDITABLE(op->paperstrip_window_spin), 6);
	gtk_widget_set_tooltip_text(op->paperstrip_window_spin,
		_("Fixed time span shown vertically. It does not change automatically."));
	tg_box_pack(GTK_BOX(settings_box), op->paperstrip_window_spin, FALSE, FALSE, 0);
	g_signal_connect(op->paperstrip_window_spin, "value_changed",
		G_CALLBACK(handle_paperstrip_setting_change), op);
}

/* Left side: the paperstrip with its controls */
static void add_paperstrip(struct output_panel *op, GtkWidget *row)
{
	GtkWidget *column = gtk_box_new(GTK_ORIENTATION_VERTICAL, TG_SPACE_SM);
	tg_box_pack(GTK_BOX(row), column, FALSE, TRUE, 0);
	op->paperstrip_drawing_area = gtk_drawing_area_new();
	gtk_widget_set_size_request(op->paperstrip_drawing_area, 300, 0);
	op->paperstrip_frame = titled_frame(op->paperstrip_drawing_area, _(TITLE_PAPERSTRIP));
	tg_box_pack(GTK_BOX(column), op->paperstrip_frame, TRUE, TRUE, 0);
	tg_set_draw_func(op->paperstrip_drawing_area, paperstrip_draw_event, op);
	add_strip_buttons(op, column);
	add_strip_settings(op, column);
}

/* Right side: waveform panels or the long-term trend, chosen with the
 * switcher above them; calibration instructions while calibrating */
static void add_right_stack(struct output_panel *op, GtkWidget *row)
{
	GtkWidget *right_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, TG_SPACE_SM);
	tg_box_pack(GTK_BOX(row), right_box, TRUE, TRUE, 0);
	op->right_stack = gtk_stack_new();
	op->right_switcher = gtk_stack_switcher_new();
	tg_keep_hidden(op->right_switcher);
	gtk_stack_switcher_set_stack(
		GTK_STACK_SWITCHER(op->right_switcher), GTK_STACK(op->right_stack));
	gtk_widget_set_halign(op->right_switcher, GTK_ALIGN_START);
	tg_box_pack(GTK_BOX(right_box), op->right_switcher, FALSE, FALSE, 0);
	tg_box_pack(GTK_BOX(right_box), op->right_stack, TRUE, TRUE, 0);
}

/* The statistics and the graphs, where a range can be chosen */
static void add_trend_graphs(struct output_panel *op, GtkWidget *trend_page)
{
	op->trend_drawing_area = gtk_drawing_area_new();
	gtk_widget_set_size_request(op->trend_drawing_area, 300, 0);
	/* When the statistics and the graphs do not fit (many positions, a small
	 * window), the page scrolls instead of leaving the graphs out: the area
	 * asks for the height it needs (trend_draw_event) */
	GtkWidget *trend_scroll = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(
		GTK_SCROLLED_WINDOW(trend_scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	tg_container_add(trend_scroll, op->trend_drawing_area);
	tg_box_pack(GTK_BOX(trend_page),
		titled_frame(trend_scroll, _("Trend: rate, amplitude, and B.E. over time")), TRUE,
		TRUE, 0);
	tg_set_draw_func(op->trend_drawing_area, trend_draw_event, op);
	// Dragging over the graphs chooses a range to delete (TG-45); Escape forgets it
	gtk_widget_set_focusable(op->trend_drawing_area, TRUE);
	GtkGesture *drag = gtk_gesture_drag_new(); // the first button
	g_signal_connect(drag, "drag-begin", G_CALLBACK(trend_drag_begin), op);
	g_signal_connect(drag, "drag-update", G_CALLBACK(trend_drag_update), op);
	g_signal_connect(drag, "drag-end", G_CALLBACK(trend_drag_end), op);
	gtk_widget_add_controller(op->trend_drawing_area, GTK_EVENT_CONTROLLER(drag));
	GtkEventController *keys = gtk_event_controller_key_new();
	g_signal_connect(keys, "key-pressed", G_CALLBACK(trend_key_pressed), op);
	gtk_widget_add_controller(op->trend_drawing_area, keys);
}

/* The range chosen on the graphs, and the button that deletes it */
static void add_trend_selection(struct output_panel *op, GtkWidget *trend_page)
{
	GtkWidget *select_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	tg_box_pack(GTK_BOX(trend_page), select_box, FALSE, TRUE, 0);
	op->trend_selection_label = gtk_label_new("");
	gtk_label_set_xalign(GTK_LABEL(op->trend_selection_label), 0);
	gtk_label_set_ellipsize(GTK_LABEL(op->trend_selection_label), PANGO_ELLIPSIZE_END);
	gtk_widget_set_tooltip_text(op->trend_selection_label,
		_("Drag over the graphs, in either direction, to select a time range.\n"
		  "A click or Esc cancels the selection."));
	tg_box_pack(GTK_BOX(select_box), op->trend_selection_label, TRUE, TRUE, 0);
	/* TRANSLATORS: Trend page button: delete the readings of the range chosen on the graphs */
	op->trend_delete_button = gtk_button_new_with_label(_("Delete selected range"));
	gtk_widget_set_tooltip_text(op->trend_delete_button,
		_("Cut the selected range out of the session, after asking: its readings,\n"
		  "or a time without signal. The readings after it move back so that\n"
		  "the two parts meet, and the statistics are computed again."));
	gtk_widget_set_sensitive(op->trend_delete_button, FALSE);
	tg_box_pack_end(GTK_BOX(select_box), op->trend_delete_button, FALSE, FALSE, 0);
	g_signal_connect(
		op->trend_delete_button, "clicked", G_CALLBACK(handle_trend_delete), op);
}

static GtkWidget *create_trend_rate_combo(struct output_panel *op)
{
	GtkWidget *range_combo = gtk_combo_box_text_new();
	/* TRANSLATORS: Trend page rate range: chosen automatically. Short, shown in a narrow combo box */
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(range_combo), "0", _("Auto"));
	/* TRANSLATORS: Trend page rate range; translate the unit s/d as in the other Trend page texts */
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(range_combo), "10",
		_("\xC2\xB1"
		  "10 s/d"));
	/* TRANSLATORS: Trend page rate range; translate the unit s/d as in the other Trend page texts */
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(range_combo), "50",
		_("\xC2\xB1"
		  "50 s/d"));
	gtk_combo_box_set_active_id(GTK_COMBO_BOX(range_combo), "0");
	g_signal_connect(range_combo, "changed", G_CALLBACK(handle_trend_rate_range), op);
	return range_combo;
}

static void add_settling_controls(struct output_panel *op, GtkWidget *trend_box)
{
	tg_box_pack(
		GTK_BOX(trend_box), gtk_label_new(_("Settling time (s)")), FALSE, FALSE, 0);
	op->settling_spin = gtk_spin_button_new_with_range(0, TREND_MAX_SETTLING_S, 1);
	gtk_widget_set_tooltip_text(op->settling_spin,
		_("Seconds to wait at startup and after a position change; 0 disables settling."));
	tg_box_pack(GTK_BOX(trend_box), op->settling_spin, FALSE, FALSE, 0);
	g_signal_connect(op->settling_spin, "value_changed",
		G_CALLBACK(handle_settling_setting), op);
	op->settling_status = gtk_label_new("");
	tg_box_pack(GTK_BOX(trend_box), op->settling_status, FALSE, FALSE, 0);
}

/* The controls of the Trend page, below it */
static void add_trend_controls(struct output_panel *op, GtkWidget *trend_page)
{
	GtkWidget *trend_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	tg_box_pack(GTK_BOX(trend_page), trend_box, FALSE, TRUE, 0);
	if(op->computer) {
		/* TRANSLATORS: Trend page button: start the statistics over. Short, shown in a narrow button */
		GtkWidget *reset = gtk_button_new_with_label(_("Reset"));
		gtk_widget_set_tooltip_text(reset,
			_("Start the statistics over.\n"
			  "They also start over when bph, lift angle,\n"
			  "cal or the audio input change."));
		tg_box_pack(GTK_BOX(trend_box), reset, FALSE, FALSE, 0);
		g_signal_connect(reset, "clicked", G_CALLBACK(handle_trend_reset), op);
	}
	/* TRANSLATORS: Trend page: label of the rate range selector (Auto, +-10 s/d, +-50 s/d). Short */
	tg_box_pack(GTK_BOX(trend_box), gtk_label_new(_("Rate")), FALSE, FALSE, 0);
	tg_box_pack(GTK_BOX(trend_box), create_trend_rate_combo(op), FALSE, FALSE, 0);
	tg_box_pack(GTK_BOX(trend_box), gtk_label_new(_("B.E.")), FALSE, FALSE, 0);
	op->trend_be_combo = op_create_trend_be_combo(op);
	tg_box_pack(GTK_BOX(trend_box), op->trend_be_combo, FALSE, FALSE, 0);
	/* TRANSLATORS: Trend page: label of the time span selector (All, Last 1 h, ...). Short */
	tg_box_pack(GTK_BOX(trend_box), gtk_label_new(_("Show")), FALSE, FALSE, 0);
	op->trend_span_combo = op_create_trend_span_combo(op);
	tg_box_pack(GTK_BOX(trend_box), op->trend_span_combo, FALSE, FALSE, 0);

	if(op->computer) add_settling_controls(op, trend_box);
}

/* Trend page: statistics and graphs since the start, controls below */
static void add_trend_page(struct output_panel *op)
{
	op->trend_page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
	gtk_stack_add_titled(GTK_STACK(op->right_stack), op->trend_page, "trend", _("Trend"));
	add_trend_graphs(op, op->trend_page);
	add_trend_selection(op, op->trend_page);
	add_trend_controls(op, op->trend_page);
}

/* The waveforms of the tic, the toc and the period, and why there are none */
static GtkWidget *add_waveforms_page(struct output_panel *op)
{
	GtkWidget *waveforms = gtk_box_new(GTK_ORIENTATION_VERTICAL, TG_SPACE_SM);
	gtk_stack_add_titled(GTK_STACK(op->right_stack), waveforms, "panels", _("Waveforms"));

	// Tic waveform area
	op->tic_drawing_area = gtk_drawing_area_new();
	tg_box_pack(GTK_BOX(waveforms),
		titled_frame(op->tic_drawing_area, _("Tic: averaged sound of the first beat")),
		TRUE, TRUE, 0);
	tg_set_draw_func(op->tic_drawing_area, tic_draw_event, op);

	// Toc waveform area
	op->toc_drawing_area = gtk_drawing_area_new();
	tg_box_pack(GTK_BOX(waveforms),
		titled_frame(op->toc_drawing_area, _("Toc: averaged sound of the second beat")),
		TRUE, TRUE, 0);
	tg_set_draw_func(op->toc_drawing_area, toc_draw_event, op);

	// Period waveform area
	op->period_drawing_area = gtk_drawing_area_new();
	tg_box_pack(GTK_BOX(waveforms),
		titled_frame(op->period_drawing_area, _("Full period: tic and toc (highlighted)")),
		TRUE, TRUE, 0);
	tg_set_draw_func(op->period_drawing_area, period_draw_event, op);

	op->detection_status_label = gtk_label_new(" ");
	gtk_label_set_xalign(GTK_LABEL(op->detection_status_label), 0);
	gtk_label_set_single_line_mode(GTK_LABEL(op->detection_status_label), TRUE);
	gtk_label_set_ellipsize(GTK_LABEL(op->detection_status_label), PANGO_ELLIPSIZE_END);
	tg_box_pack(GTK_BOX(waveforms), op->detection_status_label, FALSE, FALSE, 0);
	return waveforms;
}

/* The layers that the diagnostic graphs can show */
static void add_debug_layers(struct output_panel *op, GtkWidget *options_box)
{
	static const char *layer_names[] = {N_("Raw audio"), N_("High-pass"),
		N_("Noise suppression"), N_("Rectified"), N_("Envelope low-pass"), N_("DC removed"),
		N_("FFT taper"), N_("Folded waveform"), N_("Amplitude smoothing"),
		N_("Detection threshold"), N_("Lift interval"), N_("Autocorrelation")};
	GtkWidget *grid = gtk_grid_new();
	gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
	tg_box_pack(GTK_BOX(options_box), grid, FALSE, FALSE, 0);
	for(int i = 0; i < TRACE_STAGE_COUNT + 5; i++) {
		GtkWidget *check = gtk_check_button_new();
		GtkWidget *item = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
		GtkWidget *swatch = gtk_drawing_area_new();
		gtk_widget_set_size_request(swatch, 16, 16);
		tg_set_draw_func(swatch, debug_swatch_draw, GINT_TO_POINTER(i));
		tg_box_pack(GTK_BOX(item), swatch, FALSE, FALSE, 0);
		tg_box_pack(
			GTK_BOX(item), gtk_label_new(_(layer_names[i])), FALSE, FALSE, 0);
		tg_container_add(check, item);
		op->debug_layers[i] = check;
		tg_toggle_set(GTK_WIDGET(check),
			i == TRACE_RAW || i == TRACE_ENVELOPE || i >= TRACE_STAGE_COUNT);
		gtk_grid_attach(GTK_GRID(grid), check, i % 2, i / 2, 1, 1);
		g_signal_connect(check, "toggled", G_CALLBACK(debug_layer_changed), op);
	}
	gtk_widget_set_tooltip_text(op->debug_layers[TRACE_STAGE_COUNT + 2],
		_("The last tested threshold is shown, even if the amplitude was rejected."));
}

/* The layers, and the part of the capture shown */
static void add_debug_navigation(struct output_panel *op, GtkWidget *debug_box)
{
	GtkWidget *navigation = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	tg_box_pack(GTK_BOX(debug_box), navigation, FALSE, FALSE, 0);
	GtkWidget *options = gtk_menu_button_new();
	gtk_menu_button_set_label(GTK_MENU_BUTTON(options), _("Display options"));
	tg_box_pack(GTK_BOX(navigation), options, FALSE, FALSE, 0);
	GtkWidget *popover = gtk_popover_new();
	GtkWidget *options_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	tg_set_margin(options_box, 8);
	tg_container_add(popover, options_box);
	gtk_menu_button_set_popover(GTK_MENU_BUTTON(options), popover);
	add_debug_layers(op, options_box);
	tg_show_all(options_box);
	tg_box_pack(GTK_BOX(navigation), gtk_label_new(_("Time window")), FALSE, FALSE, 0);
	op->debug_span = gtk_combo_box_text_new();
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(op->debug_span), "50", "50 ms");
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(op->debug_span), "200", "200 ms");
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(op->debug_span), "1000", "1000 ms");
	gtk_combo_box_set_active_id(GTK_COMBO_BOX(op->debug_span), "200");
	tg_box_pack(GTK_BOX(navigation), op->debug_span, FALSE, FALSE, 0);
	op->debug_position = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 100, 1);
	gtk_scale_set_draw_value(GTK_SCALE(op->debug_position), FALSE);
	gtk_range_set_value(GTK_RANGE(op->debug_position), 50);
	gtk_widget_set_hexpand(op->debug_position, TRUE);
	gtk_widget_set_tooltip_text(
		op->debug_position, _("Move the time window relative to the reference."));
	tg_box_pack(GTK_BOX(navigation), op->debug_position, TRUE, TRUE, 0);
	g_signal_connect(op->debug_span, "changed", G_CALLBACK(debug_layer_changed), op);
	g_signal_connect(op->debug_position, "value-changed", G_CALLBACK(debug_layer_changed), op);
}

static void add_debug_graphs(struct output_panel *op, GtkWidget *debug_box)
{
	op->debug_signal_area = gtk_drawing_area_new();
	gtk_widget_set_size_request(op->debug_signal_area, 300, 180);
	tg_box_pack(GTK_BOX(debug_box),
		titled_frame(op->debug_signal_area, _("Time-domain stages (shared scale)")), FALSE,
		TRUE, 0);
	tg_set_draw_func(op->debug_signal_area, debug_signal_draw, op);
	for(int i = 0; i < 2; i++) {
		op->debug_fold_area[i] = gtk_drawing_area_new();
		gtk_widget_set_size_request(op->debug_fold_area[i], 300, 150);
		tg_box_pack(GTK_BOX(debug_box),
			titled_frame(op->debug_fold_area[i],
				i ? _("Toc detection (independent scales)")
				  : _("Tic detection (independent scales)")),
			FALSE, TRUE, 0);
		tg_set_draw_func(op->debug_fold_area[i], debug_fold_draw, op);
	}
	op->debug_drawing_area = gtk_drawing_area_new();
	gtk_widget_set_size_request(op->debug_drawing_area, 300, 100);
	tg_box_pack(GTK_BOX(debug_box),
		titled_frame(op->debug_drawing_area, _("Autocorrelation (lag)")), FALSE, TRUE, 0);
	tg_set_draw_func(op->debug_drawing_area, debug_draw_event, op);
}

/* The signal at each stage of the algorithm, for the algorithm dialog */
static void add_debug_page(struct output_panel *op)
{
	GtkWidget *debug_scroll = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(
		GTK_SCROLLED_WINDOW(debug_scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
	GtkWidget *debug_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	tg_set_margin(debug_box, 6);
	tg_container_add(debug_scroll, debug_box);
	gtk_stack_add_named(GTK_STACK(op->right_stack), debug_scroll, "algorithm-debug");
	add_debug_navigation(op, debug_box);
	add_debug_graphs(op, debug_box);
	tg_show_all(debug_scroll);
	gtk_widget_hide(debug_scroll);
	tg_keep_hidden(debug_scroll);
}

struct output_panel *init_output_panel(struct computer *comp, struct snapshot *snst, int border)
{
	struct output_panel *op = tg_malloc(sizeof(struct output_panel));
	init_panel_state(op, comp, snst);

	op->panel = gtk_box_new(GTK_ORIENTATION_VERTICAL, TG_SPACE_MD);
	tg_set_margin(op->panel, border);
	add_readouts(op);

	GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, TG_SPACE_MD);
	tg_box_pack(GTK_BOX(op->panel), row, TRUE, TRUE, 0);
	add_paperstrip(op, row);
	add_right_stack(op, row);

	GtkWidget *waveforms = add_waveforms_page(op);
	add_trend_page(op);
	op->correlations_page = correlations_create_page(op);
	gtk_stack_add_titled(GTK_STACK(op->right_stack), op->correlations_page, "correlations",
		_("Correlations"));
	GtkWidget *cal_info = titled_panel(
		make_calibration_instructions(op), _("Calibration instructions"), TG_CLASS_CARD);
	gtk_stack_add_named(GTK_STACK(op->right_stack), cal_info, "calibration");
	add_debug_page(op);

	// GtkStack only switches to visible children
	tg_show_all(waveforms);
	tg_show_all(op->trend_page);
	tg_show_all(op->correlations_page);
	tg_show_all(cal_info);
	tg_keep_hidden(cal_info);
	update_right_side(op);
	update_detection_status(op);
	update_trend_selection_controls(op);

	return op;
}
