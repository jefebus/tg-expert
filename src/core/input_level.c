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
	// The highest peak stays a while, then falls slowly, never under the bar
	if(db >= m->hold_db) {
		m->hold_db = db;
		m->hold_until = now + LEVEL_HOLD_S;
	} else if(now > m->hold_until) {
		m->hold_db -= LEVEL_HOLD_FALL_DB_S * dt;
	}
	if(m->hold_db < m->peak_db) m->hold_db = m->peak_db;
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
	a->weak = a->loud = -1;
	a->weak_db = a->loud_db = NAN;
}

/* The next level to try, between what is known */
static double next_level(const struct level_adjust *a)
{
	double lo = a->weak >= 0 ? a->weak : a->floor;
	double hi = a->loud >= 0 ? a->loud : 1;
	// Both measured, neither clipped: where the line between them meets the target,
	// kept off the ends, so that a bent curve still closes in
	if(a->weak >= 0 && a->loud >= 0 && isfinite(a->weak_db) && isfinite(a->loud_db) &&
		a->loud_db > a->weak_db) {
		double f = (LEVEL_TARGET_DB - a->weak_db) / (a->loud_db - a->weak_db);
		f = f < 0.15 ? 0.15 : f > 0.85 ? 0.85
					       : f;
		return lo + f * (hi - lo);
	}
	double mid = (lo + hi) / 2;
	// Weak so far and close to the top: the top itself, which says whether it can be done
	return a->loud < 0 && mid >= 0.9 ? 1 : mid;
}

/* What is left when it stops short: the highest level that did not clip */
static int stop(const struct level_adjust *a, double *volume, int state)
{
	if(a->weak >= 0) *volume = a->weak;
	return state;
}

int level_adjust_step(struct level_adjust *a, double peak_db, unsigned clips, double *volume)
{
	double v = *volume;
	if(!clips && peak_db >= LEVEL_LOW_DB && peak_db <= LEVEL_HIGH_DB) return LEVEL_ADJUST_DONE;
	if(clips || peak_db > LEVEL_HIGH_DB) {
		if(v <= a->floor) return LEVEL_ADJUST_TOO_HIGH;
		if(a->loud < 0 || v < a->loud) {
			a->loud = v;
			a->loud_db = clips ? NAN : peak_db;
		}
	} else {
		if(v >= 1) return peak_db < LEVEL_SILENT_DB ? LEVEL_ADJUST_SILENT : LEVEL_ADJUST_TOO_LOW;
		if(v > a->weak) {
			a->weak = v;
			a->weak_db = peak_db;
		}
	}
	if(++a->steps >= LEVEL_ADJUST_MAX_STEPS) return stop(a, volume, LEVEL_ADJUST_GAVE_UP);
	double next = next_level(a);
	// Too little left between the two: the range falls between two steps of the system
	if(fabs(next - v) < 0.001) return stop(a, volume, LEVEL_ADJUST_GAVE_UP);
	*volume = next;
	return LEVEL_ADJUST_RUNNING;
}
