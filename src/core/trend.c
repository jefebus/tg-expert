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

/* Long-term statistics of the live measurement (the "Trend" page).
 *
 * Every TREND_INTERVAL_S seconds the current rate, amplitude and beat error
 * are recorded, if the signal is good, together with the watch position.
 * Periods without signal are left out. The recording starts over when a
 * setting that changes the results changes (bph, lift angle, cal, sample
 * rate, light algorithm), and it stops after TREND_MAX_HOURS hours. With
 * the bph guessed, a short-lived different guess is left out instead.
 * Times are those of the signal (audio_clock_us()), so a recording gives its
 * own times however fast it is analysed.
 * Runs in the GUI thread only. */

#include "tg.h"

struct trend *trend_new(void)
{
	return calloc(1, sizeof(struct trend));
}

void trend_free(struct trend *t)
{
	if(!t) return;
	free(t->samples);
	free(t->marks);
	free(t);
}

/* A frozen copy, for a snapshot tab */
struct trend *trend_clone(const struct trend *t)
{
	if(!t) return NULL;
	struct trend *c = malloc(sizeof(*c));
	if(!c) return NULL;
	*c = *t;
	c->samples = NULL;
	c->capacity = 0;
	c->marks = NULL;
	c->mark_capacity = 0;
	if(t->count) {
		c->samples = malloc(t->count * sizeof(*c->samples));
		if(!c->samples) {
			free(c);
			return NULL;
		}
		memcpy(c->samples, t->samples, t->count * sizeof(*c->samples));
		c->capacity = t->count;
	}
	if(t->mark_count) {
		c->marks = malloc(t->mark_count * sizeof(*c->marks));
		if(!c->marks) {
			free(c->samples);
			free(c);
			return NULL;
		}
		memcpy(c->marks, t->marks, t->mark_count * sizeof(*c->marks));
		c->mark_capacity = t->mark_count;
	}
	c->frozen = 1;
	c->end_us = t->frozen ? t->end_us : audio_clock_us();
	return c;
}

void trend_reset(struct trend *t)
{
	if(!t) return;
	struct trend_sample *samples = t->samples;
	int capacity = t->capacity;
	struct trend_mark *marks = t->marks;
	int mark_capacity = t->mark_capacity;
	gint64 settling_until_us = t->settling_until_us;
	memset(t, 0, sizeof(*t));
	t->samples = samples; // keep the buffers for the next recording
	t->capacity = capacity;
	t->marks = marks;
	t->mark_capacity = mark_capacity;
	t->settling_until_us = settling_until_us;
}

void trend_start_settling(struct trend *t, int seconds)
{
	if(t && !t->frozen)
		t->settling_until_us =
			seconds > 0 ? audio_clock_us() + (gint64)seconds * 1000000 : 0;
}

/* The recording has a start and settings: it has readings, or had them and they were
 * all deleted (TG-45) */
static int trend_started(const struct trend *t)
{
	return t->count || t->emptied;
}

static void stats_add(struct trend_stats *s, double v)
{
	if(!s->n || v < s->min) s->min = v;
	if(!s->n || v > s->max) s->max = v;
	s->sum += v;
	s->sumsq += v * v;
	s->n++;
}

void trend_stats_add(struct trend_stats *s, double v)
{
	stats_add(s, v);
}

double trend_stats_mean(const struct trend_stats *s)
{
	return s->n ? s->sum / s->n : 0;
}

double trend_stats_shown_mean(const struct trend_stats *s, int digits)
{
	const double steps = pow(10, digits);
	return round(trend_stats_mean(s) * steps) / steps + 0.0; // -0 + 0 is 0
}

double trend_stats_sd(const struct trend_stats *s)
{
	if(s->n < 2) return 0;
	double mean = s->sum / s->n;
	double var = s->sumsq / s->n - mean * mean;
	return var > 0 ? sqrt(var) : 0;
}

void trend_get_plot_ranges(const struct trend *t, double t0, double t1, double fixed_rate,
	double fixed_be, struct trend_plot_ranges *ranges)
{
	double max_rate = 0, max_be = 0;
	ranges->amp_min = 120;
	ranges->amp_max = 360;
	ranges->be_min = 0;
	for(int i = 0; t && i < t->count; i++) {
		const struct trend_sample *sample = &t->samples[i];
		if(sample->amp > 0 && sample->amp < 120) ranges->amp_min = 60;
		if(sample->t < t0 || sample->t > t1) continue;
		max_rate = fmax(max_rate, fabs(sample->rate));
		max_be = fmax(max_be, sample->be);
	}

	double rate_range = fixed_rate;
	if(rate_range <= 0) {
		static const double rate_ranges[] = {2, 5, 10, 20, 50, 100, 200, 500, 1000, 0};
		rate_range = 1000;
		for(int i = 0; rate_ranges[i]; i++)
			if(max_rate <= rate_ranges[i]) {
				rate_range = rate_ranges[i];
				break;
			}
	}
	ranges->rate_min = -rate_range;
	ranges->rate_max = rate_range;

	ranges->be_max = fixed_be;
	if(ranges->be_max <= 0) {
		static const double be_ranges[] = {1, 2, 5, 10, 20, 50, 100, 0};
		ranges->be_max = 100;
		for(int i = 0; be_ranges[i]; i++)
			if(max_be <= be_ranges[i]) {
				ranges->be_max = be_ranges[i];
				break;
			}
	}
}

/* Seconds since the recording started (until the snapshot, for a frozen copy) */
double trend_elapsed(const struct trend *t)
{
	if(!t || !t->count) return 0;
	gint64 end = t->frozen ? t->end_us : audio_clock_us();
	return (end - t->start_us) / 1e6;
}

/* What the statistics take from a reading */
struct reading {
	double rate, be;
	double amp, tic_amp, toc_amp; // 0 = not available
	int position;
};

/* A settled reading in the statistics, of the recording and of its
 * position; amplitudes only where available */
static void stats_add_reading(struct trend *t, const struct reading *r)
{
	stats_add(&t->rate, r->rate);
	stats_add(&t->be, r->be);
	stats_add(&t->pos_rate[r->position], r->rate);
	stats_add(&t->pos_be[r->position], r->be);
	if(!(r->amp > 0)) return;
	stats_add(&t->amp, r->amp);
	stats_add(&t->pos_amp[r->position], r->amp);
	if(r->tic_amp > 0) {
		stats_add(&t->tic_amp, r->tic_amp);
		stats_add(&t->pos_tic_amp[r->position], r->tic_amp);
	}
	if(r->toc_amp > 0) {
		stats_add(&t->toc_amp, r->toc_amp);
		stats_add(&t->pos_toc_amp[r->position], r->toc_amp);
	}
}

/* The statistics again from the readings */
static void rebuild_stats(struct trend *t)
{
	memset(&t->rate, 0, sizeof(t->rate));
	memset(&t->amp, 0, sizeof(t->amp));
	memset(&t->be, 0, sizeof(t->be));
	memset(&t->tic_amp, 0, sizeof(t->tic_amp));
	memset(&t->toc_amp, 0, sizeof(t->toc_amp));
	memset(t->pos_rate, 0, sizeof(t->pos_rate));
	memset(t->pos_amp, 0, sizeof(t->pos_amp));
	memset(t->pos_be, 0, sizeof(t->pos_be));
	memset(t->pos_tic_amp, 0, sizeof(t->pos_tic_amp));
	memset(t->pos_toc_amp, 0, sizeof(t->pos_toc_amp));
	for(int i = 0; i < t->count; i++) {
		const struct trend_sample *x = &t->samples[i];
		if(x->settling) continue;
		const struct reading r = {
			x->rate, x->be, x->amp, x->tic_amp, x->toc_amp, x->position};
		stats_add_reading(t, &r);
	}
}

static int in_range(double v, double min, double max)
{
	return isfinite(v) && v >= min && v <= max;
}

/* The settings that the readings of a file were taken with */
static int trend_settings_valid(const struct trend *t)
{
	return t->bph >= MIN_BPH && t->bph <= MAX_BPH && !(t->la < MIN_LA || t->la > MAX_LA) &&
		t->cal >= MIN_CAL && t->cal <= MAX_CAL && t->nominal_sr > 0 &&
		(t->algorithm_custom == 0 || t->algorithm_custom == 1);
}

static int trend_reading_valid(const struct trend_readings *r, int i)
{
	if(!in_range(r->t[i], i ? r->t[i - 1] : 0, INFINITY)) return 0;
	if(!in_range(r->rate[i], -9999, 9999) || !in_range(r->be[i], 0, 99.9)) return 0;
	if(r->amp && !in_range(r->amp[i], 0, 360)) return 0;
	if(r->position && (r->position[i] < POS_NONE || r->position[i] >= POS_COUNT)) return 0;
	return !r->settling || r->settling[i] == 0 || r->settling[i] == 1;
}

/* The readings are usable and t has the settings they were taken with */
static int trend_readings_valid(const struct trend *t, const struct trend_readings *r)
{
	if(r->count < 0 || r->count > TREND_MAX_SAMPLES) return 0;
	if(r->count && !trend_settings_valid(t)) return 0;
	for(int i = 0; i < r->count; i++)
		if(!trend_reading_valid(r, i)) return 0;
	return 1;
}

/* Fill t, a new trend, with readings from a file and freeze it. The settings
 * (bph, la, cal, nominal_sr, is_light, algorithm_custom, full) must already be set. Returns 1,
 * leaving t empty, if the data is not usable. Missing positions and amplitudes
 * are recorded as unknown and unavailable respectively. */
int trend_set_samples(struct trend *t, const struct trend_readings *r, double elapsed)
{
	const int count = r->count;
	if(!isfinite(elapsed) || elapsed < 0 || !trend_readings_valid(t, r)) return 1;

	struct trend_sample *samples = NULL;
	if(count) {
		samples = malloc(count * sizeof(*samples));
		if(!samples) return 1;
	}
	free(t->samples);
	t->samples = samples;
	t->capacity = t->count = count;
	for(int i = 0; i < count; i++) {
		struct trend_sample *x = &samples[i];
		x->t = r->t[i];
		x->rate = r->rate[i];
		x->amp = r->amp ? r->amp[i] : 0;
		x->be = r->be[i];
		x->position = r->position ? r->position[i] : POS_NONE;
		x->settling = r->settling ? r->settling[i] : 0;
		x->tic_amp = x->toc_amp = 0; // trend_set_tic_toc()
	}
	rebuild_stats(t);
	// The recording lasted at least until its last reading
	if(count && elapsed < samples[count - 1].t) elapsed = samples[count - 1].t;
	t->frozen = 1;
	t->start_us = 0;
	t->end_us = (gint64)(elapsed * 1e6);
	t->last_us = count ? (gint64)(samples[count - 1].t * 1e6) : 0;
	return 0;
}

/* The readings were taken with the wrong lift angle (another watch chosen): the
 * amplitude is proportional to the lift angle, so it is scaled exactly to the
 * new one. As in compute_results(), an amplitude that falls outside the
 * accepted range becomes unavailable. Rates and beat errors do not depend on
 * the lift angle. Returns 1 if t has no usable lift angle or la is invalid. */
int trend_rescale_lift_angle(struct trend *t, double la)
{
	if(!t || t->la <= 0 || la < MIN_LA || la > MAX_LA) return 1;
	double factor = la / t->la;
	double min = algorithm_parameters[ALG_AMP_MIN];
	for(int i = 0; i < t->count; i++) {
		struct trend_sample *x = &t->samples[i];
		x->amp *= factor;
		x->tic_amp *= factor;
		x->toc_amp *= factor;
		if(x->amp > 0 && (x->amp < min || x->amp > 360)) x->amp = 0;
		if(x->amp <= 0 || x->tic_amp < min || x->tic_amp > 360 || x->toc_amp < min ||
			x->toc_amp > 360)
			x->tic_amp = x->toc_amp = 0;
	}
	t->la = la;
	rebuild_stats(t);
	return 0;
}

/* Room in a for its readings and marks and those of c; 1 if memory is short */
static int append_reserve(struct trend *a, const struct trend *c)
{
	int count = a->count + c->count;
	if(count > a->capacity) {
		struct trend_sample *samples = realloc(a->samples, count * sizeof(*samples));
		if(!samples) return 1;
		a->samples = samples;
		a->capacity = count;
	}
	int marks = a->mark_count + c->mark_count;
	if(marks > a->mark_capacity) {
		struct trend_mark *m = realloc(a->marks, marks * sizeof(*m));
		if(!m) return 1;
		a->marks = m;
		a->mark_capacity = marks;
	}
	return 0;
}

/* Where the readings of c start in a: right after the end of a, one interval after
 * its last reading at the soonest, so that the two never share a time. With nothing
 * in a, c as it is, from the start, with its settings. */
static double append_join(struct trend *a, const struct trend *c)
{
	if(!a->count) {
		a->bph = c->bph;
		a->la = c->la;
		a->cal = c->cal;
		a->nominal_sr = c->nominal_sr;
		a->is_light = c->is_light;
		a->algorithm_custom = c->algorithm_custom;
		return 0;
	}
	double join = trend_elapsed(a);
	double after_last = a->samples[a->count - 1].t + TREND_INTERVAL_S;
	return join < after_last ? after_last : join;
}

/* The readings and marks of c after those of a, from join on */
static void append_copy(struct trend *a, const struct trend *c, double join)
{
	for(int i = 0; i < c->count; i++) {
		struct trend_sample x = c->samples[i];
		x.t += join;
		a->samples[a->count++] = x;
	}
	for(int i = 0; i < c->mark_count; i++) {
		struct trend_mark m = c->marks[i];
		m.t += join;
		a->marks[a->mark_count++] = m;
	}
	if(c->count) {
		a->frozen = 1;
		a->end_us = a->start_us + (gint64)((join + trend_elapsed(c)) * 1e6);
	}
	a->full = a->full || c->full || a->count >= TREND_MAX_SAMPLES;
}

int trend_append(struct trend *a, const struct trend *b, double *join_s)
{
	if(a->count && b->count && a->bph != b->bph) return TREND_APPEND_BPH;
	if(a->count + b->count > TREND_MAX_SAMPLES ||
		a->mark_count + b->mark_count > TREND_MAX_MARKS)
		return TREND_APPEND_FULL;
	// b as it would be measured with the lift angle of a
	struct trend *c = trend_clone(b);
	if(!c) return TREND_APPEND_MEMORY;
	if(a->count && c->count && c->la > 0 && c->la != a->la) trend_rescale_lift_angle(c, a->la);
	if(append_reserve(a, c)) {
		trend_free(c);
		return TREND_APPEND_MEMORY;
	}
	double join = append_join(a, c);
	append_copy(a, c, join);
	trend_free(c);
	rebuild_stats(a);
	if(join_s) *join_s = join;
	return TREND_APPEND_OK;
}

/* The range in order and kept within the recording: from its start to now (or to its
 * end, for a frozen copy) */
static int clip_range(const struct trend *t, double *t0, double *t1)
{
	if(!t || !isfinite(*t0) || !isfinite(*t1)) return 0;
	if(*t0 > *t1) {
		double swap = *t0;
		*t0 = *t1;
		*t1 = swap;
	}
	double end = trend_elapsed(t);
	if(t->count && end < t->samples[t->count - 1].t) end = t->samples[t->count - 1].t;
	if(*t0 < 0) *t0 = 0;
	if(*t1 > end) *t1 = end;
	return *t1 >= *t0;
}

int trend_range_deletable(const struct trend *t, double t0, double t1)
{
	if(!clip_range(t, &t0, &t1)) return 0;
	// One reading at least, or a time without readings as long as one interval
	return trend_range_count(t, t0, t1) > 0 || t1 - t0 >= TREND_INTERVAL_S;
}

int trend_range_count(const struct trend *t, double t0, double t1)
{
	if(!t || !isfinite(t0) || !isfinite(t1)) return 0;
	if(t0 > t1) {
		double swap = t0;
		t0 = t1;
		t1 = swap;
	}
	int n = 0;
	for(int i = 0; i < t->count; i++)
		if(t->samples[i].t >= t0 && t->samples[i].t <= t1) n++;
	return n;
}

static void trend_range_sample_indexes(const struct trend *t, double t0, double t1,
	int *first, int *last)
{
	*first = -1;
	*last = -1;
	for(int i = 0; i < t->count; i++) {
		if(t->samples[i].t < t0 || t->samples[i].t > t1) continue;
		if(*first < 0) *first = i;
		*last = i;
	}
}

static double trend_range_cut(const struct trend *t, double t0, double t1, int first, int last)
{
	double cut = t1 - t0;
	if(first >= 0) {
		double before = first > 0 ? t->samples[first - 1].t : -1;
		double after = last + 1 < t->count ? t->samples[last + 1].t : -1;
		if(before >= 0 && after >= 0)
			cut = after - before - TREND_INTERVAL_S;
		else if(after >= 0)
			cut = after - t0; // the first readings: the next one moves to t0
		if(cut < 0) cut = 0;
	}
	return cut;
}

int trend_delete_range(struct trend *t, double t0, double t1)
{
	if(!trend_range_deletable(t, t0, t1)) return -1;
	clip_range(t, &t0, &t1);
	/* The time from t0 to t1 goes: what came after it comes that much earlier. With a
	 * reading on each edge, the cut takes one interval more, so that the readings either
	 * side are one interval apart, as two readings in a row */
	int first, last;
	trend_range_sample_indexes(t, t0, t1, &first, &last);
	double cut = trend_range_cut(t, t0, t1, first, last);
	int had = t->count, kept = 0;
	for(int i = 0; i < t->count; i++) {
		struct trend_sample x = t->samples[i];
		if(x.t >= t0 && x.t <= t1) continue;
		if(x.t > t1) x.t -= cut;
		t->samples[kept++] = x;
	}
	t->count = kept;
	int marks = 0;
	for(int i = 0; i < t->mark_count; i++) {
		struct trend_mark m = t->marks[i];
		if(m.t >= t0 && m.t <= t1) continue;
		if(m.t > t1) m.t -= cut;
		t->marks[marks++] = m;
	}
	t->mark_count = marks;
	/* The recording is shorter: its start moves later, so a live Trend gives its next
	 * readings right after the join, and a frozen one ends earlier */
	t->start_us += (gint64)llround(cut * 1e6);
	if(had && !kept) t->emptied = 1;
	if(kept < had) t->full = 0; // fewer than TREND_MAX_SAMPLES now: recording can go on
	rebuild_stats(t);
	return had - kept;
}

double trend_now_s(const struct trend *t)
{
	if(!t || !trend_started(t)) return 0;
	if(t->frozen) return trend_elapsed(t);
	double s = (audio_clock_us() - t->start_us) / 1e6;
	return s > 0 ? s : 0;
}

/* The text cut to at most max bytes without splitting a character */
static void copy_text(char *dst, const char *src, size_t max)
{
	size_t n = 0;
	if(src) {
		const char *end = src;
		while(*end) {
			const char *next = g_utf8_next_char(end);
			if((size_t)(next - src) > max) break;
			end = next;
		}
		n = end - src;
		memcpy(dst, src, n);
	}
	dst[n] = 0;
}

int trend_add_mark(struct trend *t, double time_s, int kind, const char *text)
{
	if(!t || !isfinite(time_s) || time_s < 0 || kind < 0 || kind >= TREND_MARK_KINDS ||
		(text && !g_utf8_validate(text, -1, NULL)) || t->mark_count >= TREND_MAX_MARKS)
		return 1;
	if(t->mark_count == t->mark_capacity) {
		int capacity = t->mark_capacity ? 2 * t->mark_capacity : 16;
		if(capacity > TREND_MAX_MARKS) capacity = TREND_MAX_MARKS;
		struct trend_mark *marks = realloc(t->marks, capacity * sizeof(*marks));
		if(!marks) return 1;
		t->marks = marks;
		t->mark_capacity = capacity;
	}
	// In order of time; marks at the same time keep the order they were given
	int i = t->mark_count;
	while(i > 0 && t->marks[i - 1].t > time_s)
		i--;
	memmove(&t->marks[i + 1], &t->marks[i], (t->mark_count - i) * sizeof(*t->marks));
	struct trend_mark *m = &t->marks[i];
	m->t = time_s;
	m->kind = kind;
	copy_text(m->text, text, TREND_MARK_TEXT_MAX);
	t->mark_count++;
	return 0;
}

const char *trend_mark_kind_name(int kind)
{
	switch(kind) {
	/* TRANSLATORS: kind of mark on the Trend: a note about any other event. Short */
	case TREND_MARK_NOTE: return _("Note");
	/* TRANSLATORS: kind of mark on the Trend: the rate or beat error adjusted
	 * (regulator, stud). Short */
	case TREND_MARK_ADJUST: return _("Adjustment");
	/* TRANSLATORS: kind of mark on the Trend: the watch wound. Short */
	case TREND_MARK_WIND: return _("Winding");
	}
	return "";
}

const char *trend_mark_label(const struct trend_mark *m)
{
	return m->text[0] ? m->text : trend_mark_kind_name(m->kind);
}

int trend_range_mark_count(const struct trend *t, double t0, double t1)
{
	if(!t || !isfinite(t0) || !isfinite(t1)) return 0;
	if(t0 > t1) {
		double swap = t0;
		t0 = t1;
		t1 = swap;
	}
	int n = 0;
	for(int i = 0; i < t->mark_count; i++)
		if(t->marks[i].t >= t0 && t->marks[i].t <= t1) n++;
	return n;
}

const struct trend_mark *trend_last_mark(const struct trend *t)
{
	return t && t->mark_count ? &t->marks[t->mark_count - 1] : NULL;
}

void trend_stats_since(const struct trend *t, double from_s, struct trend_stats *rate,
	struct trend_stats *amp, struct trend_stats *be)
{
	memset(rate, 0, sizeof(*rate));
	memset(amp, 0, sizeof(*amp));
	memset(be, 0, sizeof(*be));
	if(!t) return;
	// The readings are in order of time: from the end back to from_s
	int i = t->count;
	while(i > 0 && t->samples[i - 1].t >= from_s)
		i--;
	for(; i < t->count; i++) {
		const struct trend_sample *x = &t->samples[i];
		if(x->settling) continue;
		stats_add(rate, x->rate);
		stats_add(be, x->be);
		if(x->amp > 0) stats_add(amp, x->amp);
	}
}

/* A reading at the end of a zone, the first one if it is empty */
static void zone_add(struct trend_zone *z, const struct trend_sample *x, int first)
{
	if(first) {
		memset(z, 0, sizeof(*z));
		z->t0 = x->t;
		z->position = x->position;
	}
	z->t1 = x->t;
	if(x->settling) return;
	stats_add(&z->rate, x->rate);
	stats_add(&z->be, x->be);
	if(x->amp > 0) stats_add(&z->amp, x->amp);
}

int trend_zones(const struct trend *t, struct trend_zone **zones)
{
	*zones = NULL;
	struct trend_zone *z = NULL;
	int n = 0, capacity = 0, mark = 0;
	for(int i = 0; t && i < t->count; i++) {
		const struct trend_sample *x = &t->samples[i];
		int first = !n || x->position != z[n - 1].position;
		for(; mark < t->mark_count && t->marks[mark].t <= x->t; mark++)
			first = 1;
		if(first && n == capacity) {
			capacity = capacity ? 2 * capacity : 16;
			struct trend_zone *more = realloc(z, capacity * sizeof(*z));
			if(!more) {
				free(z);
				return 0;
			}
			z = more;
		}
		if(first) n++;
		zone_add(&z[n - 1], x, first);
	}
	*zones = z;
	return n;
}

int trend_mark_effect(const struct trend *t, struct trend_zone *before, struct trend_zone *after)
{
	memset(before, 0, sizeof(*before));
	memset(after, 0, sizeof(*after));
	if(!t || !t->count || !t->mark_count) return 0;
	const double at = t->marks[t->mark_count - 1].t;
	const double from = t->mark_count > 1 ? t->marks[t->mark_count - 2].t : 0;
	const int position = t->samples[t->count - 1].position;
	int nb = 0, na = 0;
	for(int i = 0; i < t->count; i++) {
		const struct trend_sample *x = &t->samples[i];
		if(x->t < from || x->position != position) continue;
		if(x->t < at)
			zone_add(before, x, !nb++);
		else
			zone_add(after, x, !na++);
	}
	return before->rate.n && after->rate.n;
}

int trend_set_tic_toc(struct trend *t, const float *tic, const float *toc, int count)
{
	if(!t || !tic || !toc || count != t->count) return 1;
	for(int i = 0; i < count; i++)
		if(!in_range(tic[i], 0, 360) || !in_range(toc[i], 0, 360)) return 1;
	for(int i = 0; i < count; i++) {
		t->samples[i].tic_amp = tic[i];
		t->samples[i].toc_amp = toc[i];
	}
	rebuild_stats(t);
	return 0;
}

/* A snapshot with a good signal, whose rate and beat error can be recorded */
static int has_good_signal(const struct snapshot *s)
{
	return s->pb && !s->is_old && !s->rate_only && s->guessed_bph > 0 && isfinite(s->rate) &&
		isfinite(s->be);
}

/* The recording starts over when the readings stop being comparable. Returns
 * 0 if the reading at now has to be left out instead. */
static int trend_follow_settings(struct trend *t, const struct snapshot *s, gint64 now)
{
	/* Readings taken with other settings are not comparable: the recording
	 * starts over when the user changes lift angle, cal, sample rate or the
	 * light algorithm. Checked only with a good signal: without one,
	 * guessed_bph falls back to DEFAULT_BPH, which is not a change of setting.
	 * A recording whose readings were all deleted keeps its start and settings
	 * (TG-45), so it is checked as well. */
	if(trend_started(t) &&
		(s->la != t->la || s->cal != t->cal || s->nominal_sr != t->nominal_sr ||
			s->is_light != t->is_light))
		trend_reset(t);

	if(!trend_started(t) || s->guessed_bph == t->bph) {
		t->guess_mismatch_us = 0;
		return 1;
	}
	if(!s->bph) {
		/* bph is guessed from each period. While the watch is turned
		 * or the signal is poor, the guess can jump to another rate for
		 * a while: those readings are wrong (the rate is computed for
		 * the wrong bph), so they are left out, like a gap. Only a guess
		 * that stays different for TREND_GUESS_CHANGE_S seconds, such as
		 * a wrong first guess, starts the recording over. */
		if(!t->guess_mismatch_us) t->guess_mismatch_us = now;
		if(now - t->guess_mismatch_us < (gint64)TREND_GUESS_CHANGE_S * 1000000) return 0;
	}
	trend_reset(t); // the user chose another bph, or the guess settled on it
	return 1;
}

/* The computer gives one reading per interval; other snapshots are thinned to it */
static int reading_is_early(const struct trend *t, const struct snapshot *s, gint64 now)
{
	if(!trend_started(t)) return 0;
	if(s->reading_us) return now <= t->last_us;
	return now - t->last_us < (gint64)TREND_INTERVAL_S * 1000000;
}

/* Room for one more reading. Returns 0 if there is none: the recording is
 * full or memory is short. */
static int reserve_reading(struct trend *t)
{
	if(t->count >= TREND_MAX_SAMPLES) {
		t->full = 1;
		return 0;
	}
	if(t->count < t->capacity) return 1;
	int capacity = t->capacity ? 2 * t->capacity : 1024;
	if(capacity > TREND_MAX_SAMPLES) capacity = TREND_MAX_SAMPLES;
	struct trend_sample *samples = realloc(t->samples, capacity * sizeof(*samples));
	if(!samples) return 0;
	t->samples = samples;
	t->capacity = capacity;
	return 1;
}

/* The recording starts at now with the settings of s */
static void trend_begin(struct trend *t, const struct snapshot *s, gint64 now)
{
	t->start_us = now;
	t->bph = s->guessed_bph;
	t->la = s->la;
	t->cal = s->cal;
	t->nominal_sr = s->nominal_sr;
	t->is_light = s->is_light;
	t->algorithm_custom = algorithm_settings_custom(s->is_light);
}

/* The reading goes to the end of the recording, and to its statistics if settled */
static void append_reading(struct trend *t, const struct snapshot *s, gint64 now, int position)
{
	struct trend_sample *x = &t->samples[t->count++];
	x->t = (now - t->start_us) / 1e6;
	x->rate = s->rate;
	x->amp = s->amp; // 0 = not available
	x->tic_amp = s->amp > 0 ? s->tic_amp : 0;
	x->toc_amp = s->amp > 0 ? s->toc_amp : 0;
	x->be = s->be;
	x->position = position;
	x->settling = now < t->settling_until_us;
	t->emptied = 0;
	t->last_us = now;

	if(x->settling) return;
	// From the snapshot, which has more precision than the sample kept
	const struct reading r = {s->rate, s->be, s->amp, s->tic_amp, s->toc_amp, position};
	stats_add_reading(t, &r);
}

void trend_update(struct trend *t, const struct snapshot *s, int position)
{
	if(!t || !s || t->frozen || s->calibrate) return;
	if(position < POS_NONE || position >= POS_COUNT) position = POS_NONE;
	if(!has_good_signal(s)) return; // a gap

	/* A reading of the computer (computer_take_reading) has the time at which its
	 * audio ends; any other snapshot is taken as of now */
	gint64 now = s->reading_us ? s->reading_us : audio_clock_us();
	if(!trend_follow_settings(t, s, now) || reading_is_early(t, s, now) || !reserve_reading(t))
		return;
	if(!trend_started(t)) trend_begin(t, s, now);

	append_reading(t, s, now, position);
}
