/*
    tg-expert
    Copyright (C) 2026 jefebus

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 2 as
    published by the Free Software Foundation.
*/

/* beat_zero.c: the 0 ms of the tic and toc graphs, the mean of the falls
 * detected so far. It is only for drawing: no measurement uses it. */

#ifndef TG_EXPERT_BEAT_ZERO_H_INCLUDED
#define TG_EXPERT_BEAT_ZERO_H_INCLUDED

#include "algo.h"

#define BEAT_ZERO_BIN_MS 0.05 // resolution of the sounds compared
#define BEAT_ZERO_RADIUS 800  // bins compared on each side of a beat, at most
#define BEAT_ZERO_LAG 400     // bins the reference of a beat may have moved, at most

/* The mean sound of the tic or of the toc. Its times are in ms from the
 * reference that the beat had in the first analysis. */
struct beat_mean {
	int sounds;	// averaged in sound
	double falls;	// averaged in fall_ms
	double fall_ms; // the mean fall
	float sound[2 * BEAT_ZERO_RADIUS + 1];
};

/* All zero: nothing averaged yet */
struct beat_zero {
	struct beat_mean tic, toc;
	double period, la;  // of the beats averaged
	uint64_t timestamp; // of the latest analysis averaged
	int sample_rate;
	int radius;	// bins compared on each side
	int mismatches; // analyses in a row whose sound is another
};

/**
 * @brief Forget the beats averaged so far.
 * @param z State to clear.
 */
void beat_zero_reset(struct beat_zero *z);
/**
 * @brief Add an analysis to the mean falls and set its zeros.
 *
 * Each beat is placed on the mean sound of the ones before by its whole shape, so that its
 * zero does not follow the reference of the analysis, which is the loudest point and may
 * jump between similar peaks. The zeros are left unset until a fall has been detected.
 * The mean starts over with another beat rate, lift angle or sound, and after some seconds
 * without a beat: the watch may be another one.
 * @param z Mean of the analyses before.
 * @param p Results with tic and toc; receives zero_set, tic_zero and toc_zero.
 * @param la Lift angle in degrees.
 */
void beat_zero_update(struct beat_zero *z, struct processing_buffers *p, double la);

#endif
