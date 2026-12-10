/*
    tg-expert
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

/* The input level meter and its automatic adjustment (see input_level.h) */

#include <math.h>
#include <string.h>

#include "input_level.h"

#define VOLUME_FLOOR 0.02 // below this most inputs are mute
#define MAX_RAISE_DB 12.0 // the most a step raises: the peak of a window may miss a tick

double level_db(double x)
{
	double db = x > 0 ? 20 * log10(x) : LEVEL_FLOOR_DB;
	return db < LEVEL_FLOOR_DB ? LEVEL_FLOOR_DB : db;
}

void level_meter_reset(struct level_meter *m)
{
	memset(m, 0, sizeof(*m));
	m->peak_db = m->hold_db = m->max_db = LEVEL_FLOOR_DB;
	m->clip_until = -1;
}

void level_meter_update(struct level_meter *m, float peak, unsigned clips, double now, double dt)
{
	double db = level_db(peak);
	// The bar jumps up at once and falls back slowly
	double fallen = m->peak_db - LEVEL_FALL_DB_S * dt;
	m->peak_db = db > fallen ? db : fallen;
	if(m->peak_db < LEVEL_FLOOR_DB) m->peak_db = LEVEL_FLOOR_DB;
	// The highest peak stays a while, then falls as the bar
	if(db >= m->hold_db) {
		m->hold_db = db;
		m->hold_until = now + LEVEL_HOLD_S;
	} else if(now > m->hold_until) {
		m->hold_db -= LEVEL_FALL_DB_S * dt;
		if(m->hold_db < m->peak_db) m->hold_db = m->peak_db;
	}
	if(db > m->max_db) m->max_db = db;
	if(clips) {
		m->clips += clips;
		m->clip_until = now + LEVEL_CLIP_S;
	}
}

int level_meter_clipping(const struct level_meter *m, double now)
{
	return now < m->clip_until;
}

void level_adjust_start(struct level_adjust *a)
{
	a->steps = 0;
	a->floor = VOLUME_FLOOR;
}

/* A level times a change in dB, within what the input takes */
static double scaled(double volume, double change_db, double floor)
{
	double v = volume * pow(10, change_db / 20);
	return v > 1 ? 1 : v < floor ? floor
				     : v;
}

int level_adjust_step(struct level_adjust *a, double peak_db, unsigned clips, double *volume)
{
	double v = *volume;
	if(!clips && peak_db >= LEVEL_LOW_DB && peak_db <= LEVEL_HIGH_DB) return LEVEL_ADJUST_DONE;
	if(++a->steps > LEVEL_ADJUST_MAX_STEPS) return LEVEL_ADJUST_GAVE_UP;
	if(clips || peak_db > LEVEL_HIGH_DB) {
		if(v <= a->floor) return LEVEL_ADJUST_TOO_HIGH;
		// A clipped peak says nothing of how much too loud it is: halve it
		*volume = scaled(v, clips ? -6 : LEVEL_TARGET_DB - peak_db, a->floor);
		return LEVEL_ADJUST_RUNNING;
	}
	if(v >= 1) return peak_db < LEVEL_SILENT_DB ? LEVEL_ADJUST_SILENT : LEVEL_ADJUST_TOO_LOW;
	double raise = LEVEL_TARGET_DB - peak_db;
	*volume = scaled(v, raise > MAX_RAISE_DB ? MAX_RAISE_DB : raise, a->floor);
	return LEVEL_ADJUST_RUNNING;
}
