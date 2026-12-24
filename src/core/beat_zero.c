/*
    tg-expert
    Copyright (C) 2026 jefebus

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 2 as
    published by the Free Software Foundation.
*/

/* Where the tic and toc graphs have their 0 ms. The analysis takes the loudest point
 * of the beat as its reference, and chooses it again every time: with several peaks of
 * a similar height it jumps from one to another, though the watch is regular. Here the
 * whole sound of each beat is placed on the mean of the ones before, and the zero is
 * the mean of all the falls detected, in the time of that mean sound. */

#include "tg.h"
#include "beat_zero.h"

#define MATCH_MIN 0.7	   // correlation of two sounds of the same beat
#define MISMATCHES_MAX 5   // analyses in a row (about 2 s, live) before starting over
#define PERIOD_CHANGE 0.01 // relative, another watch or beat rate
#define LOST_S 5	   // without a beat; more than the 2 s between Trend readings

void beat_zero_reset(struct beat_zero *z)
{
	memset(z, 0, sizeof(*z));
}

/* The sound of count bins from the position from (samples, circular) */
static void take_sound(
	const struct processing_buffers *p, double from, float *out, int count)
{
	const int size = (int)ceil(p->period);
	const double step = BEAT_ZERO_BIN_MS * p->sample_rate / 1000;
	for(int i = 0; i < count; i++) {
		double x = fmod(from + i * step, p->period);
		if(x < 0) x += p->period;
		int j = MIN((int)x, size - 1);
		double f = x - j;
		out[i] = (float)((1 - f) * p->waveform[j] + f * p->waveform[(j + 1) % size]);
	}
}

#define MATCH_LANES 8 // places compared at once

/* The correlations, from -1 to 1, of a sound with the ones of b that start at each of
 * its first places values. Several are added up side by side, which lets the compiler
 * use vector instructions: one after another they took a fifth of a whole analysis. */
static void match_places(const float *a, const float *b, int count, double *matches, int places)
{
	double aa = 0;
	for(int i = 0; i < count; i++)
		aa += (double)a[i] * a[i];
	for(int first = 0; first < places; first += MATCH_LANES) {
		const int lanes = MIN(MATCH_LANES, places - first);
		double ab[MATCH_LANES] = {0}, bb[MATCH_LANES] = {0};
		const float *from = b + first;
		if(lanes == MATCH_LANES) {
			for(int i = 0; i < count; i++)
				for(int lane = 0; lane < MATCH_LANES; lane++) {
					const double x = from[i + lane];
					ab[lane] += a[i] * x;
					bb[lane] += x * x;
				}
		} else {
			for(int i = 0; i < count; i++)
				for(int lane = 0; lane < lanes; lane++) {
					const double x = from[i + lane];
					ab[lane] += a[i] * x;
					bb[lane] += x * x;
				}
		}
		for(int lane = 0; lane < lanes; lane++)
			matches[first + lane] = aa > 0 && bb[lane] > 0
				? ab[lane] / sqrt(aa * bb[lane])
				: 0;
	}
}

/* How much later than in the mean the sound is, in bins from the reference of the
 * analysis; best receives their correlation */
static double find_lag(const struct beat_mean *m, const struct processing_buffers *p, int reference,
	int radius, double *best)
{
	const int lags = MIN(BEAT_ZERO_LAG, radius / 2);
	const int count = 2 * radius + 1;
	const double step = BEAT_ZERO_BIN_MS * p->sample_rate / 1000;
	float sound[2 * (BEAT_ZERO_RADIUS + BEAT_ZERO_LAG) + 1];
	double matches[2 * BEAT_ZERO_LAG + 1] = {0};
	take_sound(p, reference - (radius + lags) * step, sound, count + 2 * lags);
	int at = 0;
	match_places(m->sound, sound, count, matches, 2 * lags + 1);
	for(int i = 0; i <= 2 * lags; i++) {
		if(matches[i] > matches[at]) at = i;
	}
	*best = matches[at];
	double between = 0; // the top of the parabola through the best and its neighbours
	if(at > 0 && at < 2 * lags) {
		double curve = matches[at - 1] - 2 * matches[at] + matches[at + 1];
		if(curve < 0) between = (matches[at - 1] - matches[at + 1]) / (2 * curve);
	}
	return at - lags + between;
}

/* Add the sound that is lag bins late to the mean, all with the same weight whatever
 * their loudness */
static void add_sound(struct beat_mean *m, const struct processing_buffers *p, int reference,
	int radius, double lag)
{
	const int count = 2 * radius + 1;
	const double step = BEAT_ZERO_BIN_MS * p->sample_rate / 1000;
	float sound[2 * BEAT_ZERO_RADIUS + 1];
	take_sound(p, reference + (lag - radius) * step, sound, count);
	double power = 0;
	for(int i = 0; i < count; i++)
		power += (double)sound[i] * sound[i];
	if(!(power > 0)) return;
	m->sounds++;
	for(int i = 0; i < count; i++)
		m->sound[i] += (float)((sound[i] / sqrt(power) - m->sound[i]) / m->sounds);
}

/* One beat: its lag in ms; *same is cleared if its sound is not that of the mean */
static double add_beat(struct beat_mean *m, const struct processing_buffers *p, int reference,
	double fall_offset, int radius, int *same)
{
	double lag = 0, best = 1;
	if(m->sounds) lag = find_lag(m, p, reference, radius, &best);
	double lag_ms = lag * BEAT_ZERO_BIN_MS;
	if(best < MATCH_MIN) {
		*same = 0;
		return lag_ms;
	}
	add_sound(m, p, reference, radius, lag);
	if(p->tic_pulse > 0 && p->toc_pulse > 0) {
		double fall_ms = -1000 * fall_offset / p->sample_rate - lag_ms;
		m->falls++;
		m->fall_ms += (fall_ms - m->fall_ms) / m->falls;
	}
	return lag_ms;
}

static int starts_over(const struct beat_zero *z, const struct processing_buffers *p, double la)
{
	return z->sample_rate != p->sample_rate || z->la != la ||
		fabs(p->period - z->period) > PERIOD_CHANGE * z->period ||
		p->timestamp > z->timestamp + (uint64_t)LOST_S * p->sample_rate ||
		z->mismatches >= MISMATCHES_MAX;
}

void beat_zero_update(struct beat_zero *z, struct processing_buffers *p, double la)
{
	p->zero_set = 0;
	p->tic_zero = p->toc_zero = 0;
	if(starts_over(z, p, la)) {
		beat_zero_reset(z);
		z->sample_rate = p->sample_rate;
		z->period = p->period;
		z->la = la;
		// The eighth of a period on each side where the amplitude is looked for
		double radius = 1000 * p->period / p->sample_rate / 8 / BEAT_ZERO_BIN_MS;
		z->radius = (int)MIN(radius, BEAT_ZERO_RADIUS);
	}
	// A Trend reading may end a little before the analysis shown last
	z->timestamp = MAX(z->timestamp, p->timestamp);
	int same = 1;
	double tic_lag = add_beat(&z->tic, p, p->tic, p->tic_fall_offset, z->radius, &same);
	double toc_lag = add_beat(&z->toc, p, p->toc, p->toc_fall_offset, z->radius, &same);
	z->mismatches = same ? 0 : z->mismatches + 1;
	if(!z->tic.falls || !z->toc.falls) return;
	p->zero_set = 1;
	p->tic_zero = -(z->tic.fall_ms + tic_lag) * p->sample_rate / 1000;
	p->toc_zero = -(z->toc.fall_ms + toc_lag) * p->sample_rate / 1000;
}
