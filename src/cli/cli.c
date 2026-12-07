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

/* tg-expert-cli (TG-38): analyse a WAV or FLAC recording without the window
 * and print a summary of the whole recording.
 *
 * It goes the way of a recording played at maximum speed in the program
 * (audio_file.c): the same decoder, analysis cycles of one second of the
 * recording, and, after each cycle, what refresh() does in interface.c: the
 * results with the chosen bph, lift angle and cal (compute_results), a
 * Trend reading (trend_update) and the last good state. The summary is the
 * statistics of that Trend, as the Trend page shows them. The settings of
 * tg-expert.ini are used as by the program: algorithm parameters, light
 * algorithm, settling time and saved watches; the file is never written.
 *
 * GTK is linked but never initialized, no audio device is opened, and the
 * text is in English only, with '.' as the decimal separator (the C locale
 * is kept). */

#include "tg.h"
#include <errno.h>
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#else
#include <unistd.h>
#endif

#define CLI_NAME "tg-expert-cli"

/* Exit status */
enum {
	EXIT_OK = 0, // analysed, also without readings
	EXIT_INTERNAL = 1,
	EXIT_USAGE = 2, // invalid options
	EXIT_INPUT = 3, // the recording cannot be read or is not supported
	EXIT_OUTPUT = 4 // an output file could not be written
};

/* What the core's error() does here: a line on stderr (see main) */
static void print_error(const char *message)
{
	fprintf(stderr, CLI_NAME ": %s\n", message);
}

/* ---- Options ---- */

struct options {
	const char *input; // as given (for messages)
	gchar *input_utf8; // the recording, UTF-8
	const char *watch; // a saved watch, or NULL
	int bph;	   // 0 = auto, -1 = not given
	double la;	   // < 0 = not given
	int cal;	   // 0.1 s/d
	int channel;	   // AUDIO_FILE_MIX or from 0
	const char *tgj;   // session file to write, or NULL
	int force;
	int progress; // 1 shown, 0 not, -1 when stderr is a terminal
	int settling; // s, or -1 for the one of tg-expert.ini
	int diagnose; // --diagnose
};

static void usage(FILE *f)
{
	fprintf(f,
		"Usage: " CLI_NAME " [OPTIONS] RECORDING\n"
		"\n"
		"Analyse a WAV or FLAC recording of a watch with the engine of tg-expert and\n"
		"print a summary of the whole recording: the mean, standard deviation, minimum\n"
		"and maximum of the rate, amplitude and beat error.\n"
		"\n"
		"The watch: either a saved watch, or its beat rate and lift angle\n"
		"  -w, --watch NAME          a watch saved in tg-expert (its bph and lift angle)\n"
		"  -b, --bph BPH             beats per hour (%d to %d), or \"auto\"\n"
		"  -l, --lift-angle DEG      lift angle in degrees (%d to %d)\n"
		"\n"
		"Calibration\n"
		"  -c, --cal S_PER_DAY       calibration of the sound card the recording was\n"
		"                            made with, in s/d (%.1f to %+.1f, step 0.1;\n"
		"                            default 0)\n"
		"\n"
		"Other options\n"
		"      --channel N|mix       the channel analysed, from 1, or all mixed (default)\n"
		"  -s, --settling SECONDS    seconds left out from the start, 0 to %d s,\n"
		"                            instead of the settling time of tg-expert.ini\n"
		"      --tgj FILE            also save the run as a tg-expert session\n"
		"      --force               replace FILE if it exists\n"
		"      --progress            show the progress on the error output, also\n"
		"                            when it is not a terminal\n"
		"  -q, --no-progress         do not show the progress\n"
		"      --diagnose            also print, on the error output, the detection\n"
		"                            status of the analysis cycles: why some had no\n"
		"                            rate or no amplitude\n"
		"  -h, --help                show this help and exit\n"
		"      --version             show the version and exit\n"
		"\n"
		"The algorithm settings, the light algorithm, the settling time (unless\n"
		"--settling is given) and the saved watches are those of tg-expert.ini, as in\n"
		"tg-expert.\n"
		"\n"
		"Exit status: 0 analysed (also when there is no data), 2 invalid\n"
		"options, 3 the recording cannot be read, 4 an output file could not be\n"
		"written, 1 internal error.\n",
		MIN_BPH, MAX_BPH, MIN_LA, MAX_LA, MIN_CAL / 10.0, MAX_CAL / 10.0,
		TREND_MAX_SETTLING_S);
}

static int usage_error(const char *format, ...)
{
	va_list args;
	va_start(args, format);
	fprintf(stderr, CLI_NAME ": ");
	vfprintf(stderr, format, args);
	va_end(args);
	fprintf(stderr, "\nTry '" CLI_NAME " --help' for more information.\n");
	return EXIT_USAGE;
}

/* A whole number in [min, max] */
static int parse_int(const char *s, int min, int max, int *value)
{
	char *end;
	errno = 0;
	long v = strtol(s, &end, 10);
	if(errno || end == s || *end || v < min || v > max) return 1;
	*value = (int)v;
	return 0;
}

static int parse_double(const char *s, double *value)
{
	char *end;
	errno = 0;
	double v = strtod(s, &end);
	if(errno || end == s || *end || !isfinite(v)) return 1;
	*value = v;
	return 0;
}

/* "--name value" or "--name=value": the value of option `name` at argv[*i],
 * or NULL (with *missing set) if argv[*i] is that option without a value */
static const char *option_value(int argc, char **argv, int *i, const char *shrt, const char *lng,
	int *matched, int *missing)
{
	const char *a = argv[*i];
	size_t n = strlen(lng);
	*matched = 0;
	*missing = 0;
	if(!strncmp(a, lng, n) && a[n] == '=') {
		*matched = 1;
		return a + n + 1;
	}
	if(!strcmp(a, lng) || (shrt && !strcmp(a, shrt))) {
		*matched = 1;
		if(*i + 1 >= argc) {
			*missing = 1;
			return NULL;
		}
		return argv[++*i];
	}
	return NULL;
}

/* argv: UTF-8 on Windows, the file name encoding elsewhere. Returns an exit
 * status, or -1 to go on. */
static int parse_options(int argc, char **argv, struct options *o)
{
	memset(o, 0, sizeof(*o));
	o->bph = -1;
	o->la = -1;
	o->channel = AUDIO_FILE_MIX;
	o->progress = -1;
	o->settling = -1;
	const char *bph = NULL, *la = NULL, *cal = NULL, *channel = NULL, *settling = NULL;
	int only_files = 0;
	for(int i = 1; i < argc; i++) {
		const char *a = argv[i];
		if(only_files || a[0] != '-' || !a[1]) {
			if(o->input)
				return usage_error("only one recording can be analysed at a time");
			o->input = a;
			continue;
		}
		if(!strcmp(a, "--")) {
			only_files = 1;
			continue;
		}
		if(!strcmp(a, "-h") || !strcmp(a, "--help")) {
			usage(stdout);
			return EXIT_OK;
		}
		if(!strcmp(a, "--version")) {
			printf(CLI_NAME " " VERSION "\n");
			return EXIT_OK;
		}
		if(!strcmp(a, "--progress")) {
			o->progress = 1;
			continue;
		}
		if(!strcmp(a, "-q") || !strcmp(a, "--no-progress")) {
			o->progress = 0;
			continue;
		}
		if(!strcmp(a, "--diagnose")) {
			o->diagnose = 1;
			continue;
		}
		if(!strcmp(a, "--force")) {
			o->force = 1;
			continue;
		}
		static const struct {
			const char *shrt, *lng;
		} named[] = {{"-w", "--watch"}, {"-b", "--bph"}, {"-l", "--lift-angle"},
			{"-c", "--cal"}, {NULL, "--channel"}, {NULL, "--tgj"},
			{"-s", "--settling"}};
		const char **slot[] = {&o->watch, &bph, &la, &cal, &channel, &o->tgj, &settling};
		int k, matched = 0, missing = 0;
		const char *value = NULL;
		for(k = 0; k < (int)G_N_ELEMENTS(named); k++) {
			value = option_value(
				argc, argv, &i, named[k].shrt, named[k].lng, &matched, &missing);
			if(matched) break;
		}
		if(!matched) return usage_error("unknown option '%s'", a);
		if(missing) return usage_error("option '%s' needs a value", named[k].lng);
		if(*slot[k])
			return usage_error("option '%s' is given more than once", named[k].lng);
		*slot[k] = value;
	}

	if(!o->input) return usage_error("no recording given");
	if(o->watch && (bph || la))
		return usage_error("give either --watch or --bph and --lift-angle, not both");
	if(!o->watch && (!bph || !la))
		return usage_error("the watch is needed: --watch NAME, or --bph and --lift-angle");
	if(bph) {
		// "guess" is its name in earlier versions
		if(!g_ascii_strcasecmp(bph, "auto") || !g_ascii_strcasecmp(bph, "guess"))
			o->bph = 0;
		else if(parse_int(bph, MIN_BPH, MAX_BPH, &o->bph))
			return usage_error(
				"invalid --bph '%s': a whole number from %d to %d, or \"auto\"",
				bph, MIN_BPH, MAX_BPH);
	}
	if(la && (parse_double(la, &o->la) || o->la < MIN_LA || o->la > MAX_LA))
		return usage_error(
			"invalid --lift-angle '%s': degrees from %d to %d", la, MIN_LA, MAX_LA);
	double c = 0; // without --cal: 0 s/d
	if((cal && (parse_double(cal, &c) || fabs(c * 10 - round(c * 10)) > 1e-6)) ||
		round(c * 10) < MIN_CAL || round(c * 10) > MAX_CAL)
		return usage_error("invalid --cal '%s': s/d from %.1f to %+.1f, in steps of 0.1",
			cal, MIN_CAL / 10.0, MAX_CAL / 10.0);
	o->cal = (int)round(c * 10);
	if(channel && g_ascii_strcasecmp(channel, "mix")) {
		int n;
		if(parse_int(channel, 1, 64, &n))
			return usage_error(
				"invalid --channel '%s': a channel from 1, or \"mix\"", channel);
		o->channel = n - 1;
	}
	if(o->tgj && !*o->tgj) return usage_error("--tgj needs a file name");
	if(settling && parse_int(settling, 0, TREND_MAX_SETTLING_S, &o->settling))
		return usage_error("invalid --settling '%s': whole seconds from 0 to %d", settling,
			TREND_MAX_SETTLING_S);
	return -1;
}

/* ---- The analysis ---- */

struct analysis {
	struct computer *computer;
	int bph, cal;
	double la;
	struct trend *trend;
	struct snapshot *active;    // the latest state of the analysis
	struct snapshot *last_live; // the last one with a waveform, every 2 s
	gint64 last_live_us;
	uint64_t cycles;
	/* --diagnose: the detection status of each analysis cycle, and of the
	 * cycles with a rate but no amplitude */
	uint64_t status_count[DETECTION_STATUS_AMPLITUDE_INCONSISTENT + 1];
	uint64_t amp_missing[DETECTION_STATUS_AMPLITUDE_INCONSISTENT + 1];
};

/* What refresh() does in the program with each analysis cycle */
static void cycle_results(struct analysis *a)
{
	struct computer *c = a->computer;
	lock_computer(c);
	struct snapshot *s = c->curr;
	c->curr = NULL;
	unlock_computer(c);
	if(!s) return;
	if(a->active) snapshot_destroy(a->active);
	a->active = s;
	s->bph = a->bph;
	s->la = a->la;
	s->cal = a->cal;
	compute_results(s);
	unsigned st = (unsigned)s->detection_status;
	if(st < G_N_ELEMENTS(a->status_count)) {
		a->status_count[st]++;
		// A rate, but no amplitude: why the amplitude was not accepted
		if(s->pb && !s->is_old && !s->rate_only && s->amp <= 0) a->amp_missing[st]++;
	}
	/* The Trend readings of the cycle, the same as the program records with the
	 * recording played in real time or at maximum speed */
	struct snapshot *reading;
	for(;;) {
		lock_computer(c);
		reading = computer_take_reading(c);
		unlock_computer(c);
		if(!reading) break;
		reading->bph = a->bph;
		reading->la = a->la;
		reading->cal = a->cal;
		compute_results(reading);
		trend_update(a->trend, reading, POS_NONE);
		snapshot_destroy(reading);
	}
	gint64 now = audio_clock_us();
	if(s->pb && !s->calibrate && !s->is_old &&
		now - a->last_live_us >= TREND_INTERVAL_S * G_USEC_PER_SEC) {
		if(a->last_live) snapshot_destroy(a->last_live);
		a->last_live = snapshot_clone(s);
		a->last_live_us = now;
	}
}

/* Called by the feeder of the recording (audio_file.c) after each Trend interval
 * of it: one analysis cycle, a Trend reading, done before the next frames are given */
static uint64_t cycle_trigger(void *data, int show)
{
	UNUSED(show);
	struct analysis *a = data;
	struct computer *c = a->computer;
	lock_computer(c);
	if(c->recompute < 0) {
		unlock_computer(c);
		return 0;
	}
	c->bph = a->bph;
	c->la = a->la;
	c->calibrate = 0;
	c->recompute = 1;
	uint64_t cycle = ++c->cycles_requested;
	unlock_computer(c);
	while(!computer_wait_cycle(c, cycle, 1000)) {
		lock_computer(c);
		int terminating = c->recompute < 0;
		unlock_computer(c);
		if(terminating) return 0;
	}
	cycle_results(a);
	a->cycles = cycle;
	// The feeder waits for the results to be shown when it asks for them
	audio_file_cycle_done(cycle);
	return cycle;
}

static void stop_computer(struct computer *c)
{
	lock_computer(c);
	c->recompute = -1;
	unlock_computer(c);
	computer_destroy(c);
}

/* ---- Output ---- */

/* How much of the time since the Trend started had a good signal, as the
 * Trend page shows it (render_trend in trend_render.c) */
static double signal_share(const struct trend *t)
{
	if(!t || !t->count) return 0;
	double elapsed = trend_elapsed(t);
	return elapsed > 0 ? fmin(100, t->count * TREND_INTERVAL_S * 100.0 / elapsed) : 100;
}

static void print_stat_row(const char *name, const struct trend_stats *st, int digits, int sign)
{
	if(!st->n) {
		printf("%-17s %9s\n", name, "no data");
		return;
	}
	const char *f = sign ? "%+*.*f" : "%*.*f";
	printf("%-17s ", name);
	printf(f, 9, digits, trend_stats_mean(st));
	printf(" %8.*f ", digits + 1, trend_stats_sd(st));
	printf(f, 8, digits, st->min);
	printf(" ");
	printf(f, 8, digits, st->max);
	printf("\n");
}

static void print_summary(const struct options *o, const struct audio_file_info *info,
	const struct analysis *a, int is_light, int settling_s, gint64 clock0, double wall_s)
{
	const struct trend *t = a->trend;
	gchar *base = g_path_get_basename(info->path);
	printf("Recording:    %s\n", base);
	g_free(base);
	printf("              %d Hz, %d channel%s", info->sample_rate, info->channels,
		info->channels > 1 ? "s" : "");
	if(info->channels > 1) {
		if(info->channel == AUDIO_FILE_MIX)
			printf(", all mixed");
		else
			printf(", channel %d", info->channel + 1);
	}
	printf(", %.1f s\n", info->duration);
	if(o->watch) printf("Watch:        %s (saved watch)\n", o->watch);
	if(a->bph)
		printf("Beat rate:    %d bph\n", a->bph);
	else if(t->count)
		printf("Beat rate:    auto (%d bph detected)\n", t->bph);
	else
		printf("Beat rate:    auto (not detected)\n");
	printf("Lift angle:   %g deg\n", a->la);
	printf("Calibration:  %+.1f s/d\n", a->cal / 10.0);
	printf("Algorithm:    %s, %s settings\n", is_light ? "light" : "full",
		algorithm_settings_custom(is_light) ? "custom" : "default");

	const char *source = o->settling >= 0 ? "--settling" : "tg-expert.ini";
	if(settling_s > 0)
		printf("Settling:     %d s from the start (%s)\n", settling_s, source);
	else
		printf("Settling:     none (%s)\n", source);

	if(t->count) {
		double first = (t->start_us - clock0) / 1e6;
		double last = (t->last_us - clock0) / 1e6;
		printf("Summarised:   %.1f s to %.1f s of the recording, %.0f%% with signal%s\n",
			first, last, signal_share(t), t->full ? " (100 h limit reached)" : "");
	} else
		printf("Summarised:   no data (no steady signal was found)\n");

	printf("\n%-17s %9s %8s %8s %8s\n", "", "mean", "sd", "min", "max");
	print_stat_row("Rate (s/d)", &t->rate, 1, 1);
	print_stat_row("Amplitude (deg)", &t->amp, 0, 0);
	if(t->tic_amp.n || t->toc_amp.n) {
		print_stat_row("  tic (deg)", &t->tic_amp, 0, 0);
		print_stat_row("  toc (deg)", &t->toc_amp, 0, 0);
	}
	print_stat_row("Beat error (ms)", &t->be, 2, 0);

	printf("\nAnalysed in %.1f s", wall_s);
	if(wall_s > 0 && info->duration > 0) printf(" (%.1fx real time)", info->duration / wall_s);
	printf("\n");
}

/* --diagnose, on stderr: how the analysis cycles ended (one cycle per
 * second of the recording), as the detection status of the program */
static void print_diagnosis(const struct analysis *a)
{
	static const char *names[] = {
		[DETECTION_STATUS_OK] = "ok",
		[DETECTION_STATUS_NO_WAVEFORM] = "no waveform",
		[DETECTION_STATUS_PERIOD_TOO_LONG] = "period too long",
		[DETECTION_STATUS_NO_BEAT] = "no beat (tic/toc not separated)",
		[DETECTION_STATUS_UNSTABLE] = "unstable period",
		[DETECTION_STATUS_RATE_ONLY] = "rate only",
		[DETECTION_STATUS_AMPLITUDE_NOT_FOUND] = "amplitude: pulses not found",
		[DETECTION_STATUS_AMPLITUDE_TOO_LOW] = "amplitude: too low",
		[DETECTION_STATUS_AMPLITUDE_TOO_HIGH] = "amplitude: too high (>= 360)",
		[DETECTION_STATUS_AMPLITUDE_INCONSISTENT] = "amplitude: tic/toc differ too much",
	};
	uint64_t total = 0, missing = 0;
	for(size_t i = 0; i < G_N_ELEMENTS(a->status_count); i++) {
		total += a->status_count[i];
		missing += a->amp_missing[i];
	}
	fprintf(stderr, "\nDiagnosis: %llu analysis cycles\n", (unsigned long long)total);
	for(size_t i = 0; i < G_N_ELEMENTS(a->status_count); i++)
		if(a->status_count[i])
			fprintf(stderr, "  %-36s %8llu  %5.1f%%\n", names[i],
				(unsigned long long)a->status_count[i],
				100.0 * a->status_count[i] / total);
	fprintf(stderr, "Cycles with a rate but no amplitude: %llu\n", (unsigned long long)missing);
	for(size_t i = 0; i < G_N_ELEMENTS(a->amp_missing); i++)
		if(a->amp_missing[i])
			fprintf(stderr, "  %-36s %8llu\n", names[i],
				(unsigned long long)a->amp_missing[i]);
}

static int tgj_writer(FILE *f, void *data)
{
	void **d = data;
	struct snapshot **s = d[0];
	char **names = d[1];
	struct trend **trends = d[2];
	const struct project_metadata *meta = d[3];
	return write_file(f, s, names, trends, 1, meta);
}

/* The recording as one run, as the program saves the run being recorded
 * (session_current_run in interface.c) */
static int write_tgj(const struct options *o, const struct analysis *a,
	const struct audio_file_info *info, int64_t run_start)
{
	const struct snapshot *act = a->active;
	const struct snapshot *base =
		act && act->pb && !act->calibrate && !act->is_old ? act : a->last_live;
	if(!base && act && act->pb && !act->calibrate) base = act;
	if(!base) {
		error("nothing to save in %s: no waveform was found in the recording", o->tgj);
		return EXIT_OUTPUT;
	}
	struct snapshot *s = snapshot_clone((struct snapshot *)base);
	if(!s->timestamp) s->timestamp = get_timestamp(s->is_light);
	s->wall_time = g_get_real_time() / G_USEC_PER_SEC;
	s->position = POS_NONE;
	s->saved_state = 1;
	s->run = 1;
	s->run_start = run_start;
	free(s->notes);
	gchar *note = session_recording_note(info->path);
	s->notes = strdup(note);
	g_free(note);
	char *name = session_recording_run_name(info->path);
	struct trend *trend = trend_clone(a->trend);
	struct project_metadata meta;
	project_metadata_init(&meta);
	if(o->watch) meta.watch_label = strdup(o->watch);

	struct snapshot *snaps[1] = {s};
	char *names[1] = {name};
	struct trend *trends[1] = {trend};
	void *data[4] = {snaps, names, trends, &meta};
	int failed = session_write_file_safely(o->tgj, tgj_writer, data);
	if(failed) error("%s could not be written", o->tgj);
	project_metadata_free(&meta);
	trend_free(trend);
	free(name);
	snapshot_destroy(s);
	return failed ? EXIT_OUTPUT : EXIT_OK;
}

/* ---- Progress, on the error output ---- */

#define PROGRESS_INTERVAL_US (G_USEC_PER_SEC / 4)
#define PROGRESS_WIDTH 72 // characters cleared at the end

/* By default only on a terminal, so that logs and pipes get no progress
 * lines. The terminals of MSYS2 and Cygwin (mintty) are pipes for Windows
 * programs, but they set TERM. */
static int progress_wanted(int option)
{
	if(option >= 0) return option;
#ifdef _WIN32
	if(_isatty(_fileno(stderr))) return 1;
	const char *term = g_getenv("TERM");
	return term && *term && strcmp(term, "dumb");
#else
	return isatty(fileno(stderr));
#endif
}

/* One line, written over itself: " 45%  540 / 1200 s  52.3x  98% with signal" */
static void show_progress(
	const struct audio_file_info *info, const struct analysis *a, double wall_s)
{
	double position = audio_file_position();
	double duration = info->duration;
	int percent = duration > 0 ? (int)(100 * position / duration) : 0;
	if(percent > 100) percent = 100;
	// The Trend is read while the analysis goes on: only for display
	char line[PROGRESS_WIDTH + 1];
	snprintf(line, sizeof(line), "%3d%%  %.0f / %.0f s  %.1fx  %.0f%% with signal", percent,
		position, duration, wall_s > 0 ? position / wall_s : 0, signal_share(a->trend));
	fprintf(stderr, "\r%-*s", PROGRESS_WIDTH - 1, line);
	fflush(stderr);
}

/* ---- main ---- */

/**
 * @brief Analyze a recording from the command line.
 *
 * Parses the requested options, loads the saved measurement settings, and
 * processes the input recording through the same analysis engine used by the
 * graphical application. It writes the summary and any requested TGJ output,
 * then releases the resources acquired for the run.
 * @param argc Number of command-line arguments.
 * @param argv Command-line arguments.
 * @return Command-line exit status.
 */
static int run(int argc, char **argv)
{
	struct options o;
	int status = parse_options(argc, argv, &o);
	if(status >= 0) return status;

#ifdef _WIN32
	o.input_utf8 = g_strdup(o.input); // argv is UTF-8 here
#else
	o.input_utf8 = g_filename_to_utf8(o.input, -1, NULL, NULL, NULL);
	if(!o.input_utf8) {
		error("%s: the file name cannot be read", o.input);
		return EXIT_INPUT;
	}
#endif
	if(o.tgj && !o.force && g_file_test(o.tgj, G_FILE_TEST_EXISTS)) {
		error("%s already exists; use --force to replace it", o.tgj);
		g_free(o.input_utf8);
		return EXIT_OUTPUT;
	}

	// The settings, as the program loads them (interface.c, init)
	struct main_window *w = calloc(1, sizeof(*w));
	if(!w) return EXIT_INTERNAL;
	w->la = DEFAULT_LA;
	load_config(w);
	algorithm_settings_load(w);
	if(w->settling_seconds < 0 || w->settling_seconds > TREND_MAX_SETTLING_S)
		w->settling_seconds = 0;
	if(o.settling >= 0) w->settling_seconds = o.settling; // --settling: instead of the ini
	int is_light = w->is_light != 0;

	struct analysis a = {0};
	a.cal = o.cal;
	if(o.watch) {
		if(get_watch(w, o.watch, &a.bph, &a.la)) {
			error("the watch \"%s\" is not among the saved watches of %s", o.watch,
				w->config_file_name);
			status = EXIT_USAGE;
			goto end_config;
		}
	} else {
		a.bph = o.bph;
		a.la = o.la;
	}

	struct audio_file_info probe = {0};
	char *message = NULL;
	if(audio_file_probe(o.input_utf8, &probe, &message)) {
		error("%s: %s", o.input, message ? message : "the recording cannot be read");
		g_free(message);
		status = EXIT_INPUT;
		goto end_config;
	}
	if(o.channel != AUDIO_FILE_MIX && o.channel >= probe.channels) {
		error("%s has %d channel%s: there is no channel %d", o.input, probe.channels,
			probe.channels == 1 ? "" : "s", o.channel + 1);
		audio_file_info_clear(&probe);
		status = EXIT_USAGE;
		goto end_config;
	}
	audio_file_info_clear(&probe);

	audio_set_console_mode();
	audio_file_set_max_speed(1);
	if(audio_file_open(o.input_utf8, o.channel, &message)) {
		error("%s: %s", o.input, message ? message : "the recording cannot be read");
		g_free(message);
		status = EXIT_INPUT;
		goto end_config;
	}
	const struct audio_file_info *info = audio_file_get_info();
	gint64 clock0 = audio_clock_us(); // the start of the recording
	int64_t run_start = g_get_real_time() / G_USEC_PER_SEC;
	gint64 wall0 = g_get_monotonic_time();

	a.computer = start_computer(info->sample_rate, a.bph, a.la, a.cal, is_light);
	a.trend = trend_new();
	if(!a.computer || !a.trend) {
		error("the analysis could not be started");
		status = EXIT_INTERNAL;
		goto end_file;
	}
	// A run from the start of the recording, as in the program
	trend_start_settling(a.trend, w->settling_seconds);
	audio_file_set_cycle_trigger(cycle_trigger, &a);
	audio_file_play();
	int show = progress_wanted(o.progress);
	gint64 shown_us = 0;
	while(audio_file_get_state() == AUDIO_FILE_PLAYING) {
		g_usleep(10000);
		gint64 now = g_get_monotonic_time();
		if(show && now - shown_us >= PROGRESS_INTERVAL_US) {
			show_progress(info, &a, (now - wall0) / 1e6);
			shown_us = now;
		}
	}
	if(show) fprintf(stderr, "\r%*s\r", PROGRESS_WIDTH, ""); // the summary follows on stdout
	audio_file_set_cycle_trigger(NULL, NULL);
	double wall_s = (g_get_monotonic_time() - wall0) / 1e6;

	print_summary(&o, info, &a, is_light, w->settling_seconds, clock0, wall_s);
	if(o.diagnose) print_diagnosis(&a);
	fflush(stdout);
	status = ferror(stdout) ? EXIT_OUTPUT : EXIT_OK;
	if(status == EXIT_OK && o.tgj) status = write_tgj(&o, &a, info, run_start);

end_file:
	audio_file_set_cycle_trigger(NULL, NULL);
	if(a.computer) stop_computer(a.computer);
	audio_file_close();
	trend_free(a.trend);
	if(a.active) snapshot_destroy(a.active);
	if(a.last_live) snapshot_destroy(a.last_live);
end_config:
	close_config(w);
	g_free(w->audio_device_name);
	g_free(w->audio_output_device_name);
	free(w);
	g_free(o.input_utf8);
	return status;
}

/**
 * @brief Run the command-line application.
 *
 * Installs the command-line error handler and passes the arguments to the
 * analysis workflow. On Windows, it obtains the process arguments in UTF-8
 * and configures the console output encoding before running the analysis.
 * @param argc Number of command-line arguments.
 * @param argv Command-line arguments.
 * @return Command-line exit status.
 */
int main(int argc, char **argv)
{
	error_set_handler(print_error);
#ifdef _WIN32
	/* The command line in UTF-8, the file name encoding of GLib on Windows,
	 * and UTF-8 on the console */
	UNUSED(argc);
	UNUSED(argv);
	gchar **args = g_win32_get_command_line();
	int n = g_strv_length(args);
	if(_isatty(_fileno(stdout))) SetConsoleOutputCP(CP_UTF8);
	int status = run(n, args);
	g_strfreev(args);
	return status;
#else
	return run(argc, argv);
#endif
}
