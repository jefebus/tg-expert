/*
    tg-expert
    Copyright (C) 2026 jefebus

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 2 as
    published by the Free Software Foundation.
*/

/* Guided positional measurement (TG-11): the sequence of a preset, measured
 * position after position in one run. No GTK here, so that it can be tested
 * on its own; guided_dialog.c shows it and drives the program.
 *
 * Each position: PLACE (the run on hold, the position set, waiting for the
 * user), then SETTLING (the Trend's settling time after the user starts it),
 * then MEASURING, until the Trend has the chosen time of settled readings in
 * that position, the same time the positional evaluation counts. Without a
 * signal there are no readings and the time does not advance. A pause of the
 * run (PAUSED) stops it too, and keeps what was measured; going on starts the
 * settling again, as the watch may have been touched. After the last position
 * the run stays on hold with the result (DONE). */

#include "tg.h"

static const int seq_2[] = {POS_DU, POS_CD};
static const int seq_3[] = {POS_DU, POS_CD, POS_CL};
static const int seq_5[] = {POS_DU, POS_DD, POS_CU, POS_CD, POS_CL};
static const int seq_6[] = {POS_DU, POS_DD, POS_CU, POS_CD, POS_CL, POS_CR};

/* Saved in the ini by index (guided_preset): keep the order */
static const struct {
	const int *positions;
	int count;
} presets[GUIDED_PRESETS] = {
	[GUIDED_PRESET_2] = {seq_2, G_N_ELEMENTS(seq_2)},
	[GUIDED_PRESET_3] = {seq_3, G_N_ELEMENTS(seq_3)},
	[GUIDED_PRESET_5] = {seq_5, G_N_ELEMENTS(seq_5)},
	[GUIDED_PRESET_6] = {seq_6, G_N_ELEMENTS(seq_6)},
};

int guided_preset_positions(int preset, const int **positions)
{
	if(preset < 0 || preset >= GUIDED_PRESETS) {
		if(positions) *positions = NULL;
		return 0;
	}
	if(positions) *positions = presets[preset].positions;
	return presets[preset].count;
}

const char *guided_preset_name(int preset)
{
	switch(preset) {
	/* TRANSLATORS: guided measurement: preset of two positions (dial up, crown down) */
	case GUIDED_PRESET_2: return _("2 positions");
	/* TRANSLATORS: guided measurement: preset of three positions, as usual in a workshop */
	case GUIDED_PRESET_3: return _("3 positions (workshop)");
	/* TRANSLATORS: guided measurement: the five positions of the COSC chronometer test */
	case GUIDED_PRESET_5: return _("5 positions (COSC, ISO 3159)");
	/* TRANSLATORS: guided measurement: all six positions */
	case GUIDED_PRESET_6: return _("6 positions");
	}
	return "";
}

int guided_run_is_empty(int trend_count, int snapshots, const char *notes)
{
	if(trend_count > 0 || snapshots > 0) return 0;
	for(const char *p = notes; p && *p; p++)
		if(!g_ascii_isspace(*p)) return 0;
	return 1;
}

void guided_init(struct guided *g, int preset, int minutes, int settling_s)
{
	memset(g, 0, sizeof(*g));
	g->state = GUIDED_CONFIG;
	g->preset = preset >= 0 && preset < GUIDED_PRESETS ? preset : GUIDED_PRESET_5;
	g->minutes = CLAMP(minutes, GUIDED_MIN_MINUTES, GUIDED_MAX_MINUTES);
	g->settling_s = CLAMP(settling_s, 0, TREND_MAX_SETTLING_S);
}

int guided_steps(const struct guided *g)
{
	return guided_preset_positions(g->preset, NULL);
}

int guided_position(const struct guided *g)
{
	const int *positions;
	int n = guided_preset_positions(g->preset, &positions);
	return g->step >= 0 && g->step < n ? positions[g->step] : POS_NONE;
}

int guided_active(const struct guided *g)
{
	return g->state == GUIDED_PLACE || g->state == GUIDED_SETTLING ||
		g->state == GUIDED_MEASURING || g->state == GUIDED_PAUSED ||
		g->state == GUIDED_DONE;
}

int guided_hold(const struct guided *g)
{
	return g->state == GUIDED_PLACE || g->state == GUIDED_PAUSED || g->state == GUIDED_DONE;
}

static void remember(struct guided *g, const struct trend *t)
{
	g->seen_count = t ? t->count : 0;
	g->seen_start_us = t ? t->start_us : 0;
}

void guided_begin(struct guided *g, int run_number, const struct trend *t)
{
	g->state = GUIDED_PLACE;
	g->cancel = GUIDED_CANCEL_NONE;
	g->step = 0;
	g->run_number = run_number;
	remember(g, t);
}

void guided_start_position(struct guided *g, const struct trend *t, gint64 now_us)
{
	if(g->state != GUIDED_PLACE) return;
	g->state = g->settling_s > 0 ? GUIDED_SETTLING : GUIDED_MEASURING;
	g->last_reading_us = now_us;
	remember(g, t);
}

int guided_pause(struct guided *g)
{
	if(g->state != GUIDED_SETTLING && g->state != GUIDED_MEASURING) return 0;
	g->state = GUIDED_PAUSED;
	return 1;
}

int guided_resume(struct guided *g, const struct trend *t, gint64 now_us)
{
	if(g->state != GUIDED_PAUSED) return 0;
	g->state = g->settling_s > 0 ? GUIDED_SETTLING : GUIDED_MEASURING;
	g->last_reading_us = now_us;
	remember(g, t);
	return 1;
}

double guided_measured_s(const struct guided *g, const struct trend *t)
{
	int pos = guided_position(g);
	return t && pos != POS_NONE ? (double)t->pos_rate[pos].n * TREND_INTERVAL_S : 0;
}

double guided_target_s(const struct guided *g)
{
	return g->minutes * 60.0;
}

int guided_waiting_signal(const struct guided *g, gint64 now_us)
{
	return (g->state == GUIDED_SETTLING || g->state == GUIDED_MEASURING) &&
		now_us - g->last_reading_us > (gint64)GUIDED_NO_SIGNAL_S * G_USEC_PER_SEC;
}

void guided_stop(struct guided *g, enum guided_cancel reason)
{
	g->state = GUIDED_CANCELLED;
	g->cancel = reason;
}

int guided_update(
	struct guided *g, const struct trend *t, gint64 now_us, int recording, int run_number)
{
	if(!guided_active(g)) return 0;
	if(!recording || run_number != g->run_number || !t) {
		guided_stop(g, GUIDED_CANCEL_RUN);
		return 1;
	}
	/* The Trend only grows during the measurement: fewer readings, or another
	 * start, mean that it started over and the positions measured are gone */
	if(t->count < g->seen_count || (g->seen_count && t->start_us != g->seen_start_us)) {
		guided_stop(g, GUIDED_CANCEL_RESET);
		return 1;
	}
	if(t->count > g->seen_count) g->last_reading_us = now_us;
	remember(g, t);

	int changed = 0;
	switch(g->state) {
	case GUIDED_SETTLING:
		if(now_us < t->settling_until_us) return 0;
		g->state = GUIDED_MEASURING;
		changed = 1;
		/* fall through - the readings may already be enough */
	case GUIDED_MEASURING:
		if(guided_measured_s(g, t) < guided_target_s(g)) return changed;
		g->step++;
		g->state = g->step < guided_steps(g) ? GUIDED_PLACE : GUIDED_DONE;
		return 1;
	default: return 0;
	}
}

gchar *guided_note(const struct guided *g)
{
	/* TRANSLATORS: first line of the notes of a run made with the guided
	 * measurement; the first %s is the preset ("5 positions (COSC, ISO 3159)"),
	 * %d the minutes measured in each position, the last %s the settling time */
	char settling[32];
	format_duration(settling, sizeof(settling), g->settling_s);
	return g_strdup_printf(_("Guided measurement: %s, %d min per position, settling %s"),
		guided_preset_name(g->preset), g->minutes, settling);
}

gchar *guided_run_name(const struct guided *g)
{
	/* TRANSLATORS: name of the run of a guided measurement, short (tab title);
	 * %d is the number of positions, "pos" the abbreviation of positions */
	return g_strdup_printf(_("Measurement %d pos"), guided_steps(g));
}
