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
	m->peak_db = m->hold_db = LEVEL_FLOOR_DB;
	m->clip_until = -1;
	for(int i = 0; i < LEVEL_RECENT_S; i++) {
		m->recent_db[i] = LEVEL_FLOOR_DB;
		m->recent_second[i] = -1;
	}
}

/* The slot of this second, emptied if it held an older one */
static int recent_slot(struct level_meter *m, double now)
{
	long second = (long)floor(now);
	int i = (int)(second % LEVEL_RECENT_S);
	if(m->recent_second[i] != second) {
		m->recent_second[i] = second;
		m->recent_db[i] = LEVEL_FLOOR_DB;
		m->recent_clips[i] = 0;
	}
	return i;
}

void level_meter_update(struct level_meter *m, float peak, unsigned clips, double now, double dt)
{
	double db = level_db(peak);
	// The bar jumps up at once and falls back quickly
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
	int i = recent_slot(m, now);
	if(db > m->recent_db[i]) m->recent_db[i] = db;
	m->recent_clips[i] += clips;
	if(clips) m->clip_until = now + LEVEL_CLIP_S;
}

double level_meter_recent(const struct level_meter *m, double now, unsigned *clips)
{
	long second = (long)floor(now);
	double db = LEVEL_FLOOR_DB;
	unsigned n = 0;
	for(int i = 0; i < LEVEL_RECENT_S; i++) {
		if(m->recent_second[i] < 0 || second - m->recent_second[i] >= LEVEL_RECENT_S) continue;
		if(m->recent_db[i] > db) db = m->recent_db[i];
		n += m->recent_clips[i];
	}
	if(clips) *clips = n;
	return db;
}

int level_meter_clipping(const struct level_meter *m, double now)
{
	return now < m->clip_until;
}

double level_adjust_start(struct level_adjust *a)
{
	a->steps = 0;
	a->floor = VOLUME_FLOOR;
	a->under = a->over = -1;
	a->under_db = LEVEL_FLOOR_DB;
	return LEVEL_ADJUST_START;
}

/* The middle of what is left; an end itself once close to it, which says whether
 * the target can be reached at all */
static double next_level(const struct level_adjust *a)
{
	double lo = a->under >= 0 ? a->under : a->floor;
	double hi = a->over >= 0 ? a->over : 1;
	double mid = (lo + hi) / 2;
	if(a->over < 0 && 1 - mid < LEVEL_ADJUST_RESOLUTION) return 1;
	if(a->under < 0 && mid - a->floor < LEVEL_ADJUST_RESOLUTION) return a->floor;
	return mid;
}

/* The end, at the highest level under the target */
static int keep_under(const struct level_adjust *a, double *volume)
{
	*volume = a->under;
	// Under it by more than the amber zone: the peaks jump over the target between
	// two levels this close, and cannot be put on it
	return a->under_db >= LEVEL_LOW_DB ? LEVEL_ADJUST_DONE : LEVEL_ADJUST_GAVE_UP;
}

int level_adjust_step(struct level_adjust *a, double peak_db, unsigned clips, double *volume)
{
	double v = *volume;
	a->steps++;
	if(clips || peak_db > LEVEL_TARGET_DB) {
		if(v <= a->floor) return LEVEL_ADJUST_TOO_HIGH;
		if(a->over < 0 || v < a->over) a->over = v;
	} else {
		if(v > a->under) {
			a->under = v;
			a->under_db = peak_db;
		}
		if(v >= 1) {
			if(peak_db < LEVEL_SILENT_DB) return LEVEL_ADJUST_SILENT;
			return peak_db < LEVEL_LOW_DB ? LEVEL_ADJUST_TOO_LOW : LEVEL_ADJUST_DONE;
		}
	}
	if(a->under >= 0 && a->over >= 0 && a->over - a->under <= LEVEL_ADJUST_RESOLUTION)
		return keep_under(a, volume);
	if(a->steps >= LEVEL_ADJUST_MAX_STEPS) {
		if(a->under >= 0) return keep_under(a, volume);
		return LEVEL_ADJUST_GAVE_UP;
	}
	*volume = next_level(a);
	return LEVEL_ADJUST_RUNNING;
}
