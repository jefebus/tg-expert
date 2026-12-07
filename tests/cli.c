/* TG-38: tg-expert-cli, the analysis of a recording from the command line.
 *
 * It includes src/cli/cli.c (its main() renamed) and runs it on WAV files it
 * writes itself: options, a missing and an invalid file, a silent
 * recording (no data), a synthetic watch (results, with the rate it was
 * made with), a saved watch and the TGJ export. The settings come from an
 * empty settings folder of its own (XDG_CONFIG_HOME), not from the user's.
 * The regression against a corpus of real recordings is a separate test. */
#include <assert.h>
#include <glib/gstdio.h>

#define main cli_main
#include "../src/cli/cli.c"
#undef main

#define CHECK(X)                                                        \
	do {                                                            \
		if(!(X)) {                                              \
			fprintf(stderr, "line %d: %s\n", __LINE__, #X); \
			abort();                                        \
		}                                                       \
	} while(0)

#define RATE 44100

static char *dir;      // everything the test writes
static char *ini_path; // its tg-expert.ini
/* The settings of the test: one saved watch */
#define INI_WATCH "[watch:Test watch]\nbph=21600\nlift_angle=52\n"

static char *path_in(const char *name)
{
	return g_build_filename(dir, name, NULL);
}

static void put16(FILE *f, unsigned v)
{
	fputc(v & 0xff, f);
	fputc((v >> 8) & 0xff, f);
}
static void put32(FILE *f, unsigned long v)
{
	put16(f, v & 0xffff);
	put16(f, (v >> 16) & 0xffff);
}

/* A 16-bit WAV file with the same signal in every one of its channels */
static void write_wav_channels(const char *path, const float *x, long n, int channels)
{
	FILE *f = g_fopen(path, "wb");
	CHECK(f);
	fwrite("RIFF", 1, 4, f);
	put32(f, 36 + 2 * n * channels);
	fwrite("WAVEfmt ", 1, 8, f);
	put32(f, 16);
	put16(f, 1); // PCM
	put16(f, channels);
	put32(f, RATE);
	put32(f, RATE * 2 * channels);
	put16(f, 2 * channels);
	put16(f, 16);
	fwrite("data", 1, 4, f);
	put32(f, 2 * n * channels);
	for(long i = 0; i < n; i++) {
		double v = x[i] < -1 ? -1 : x[i] > 1 ? 1
						     : x[i];
		int s = (int)lrint(v * 32767);
		for(int c = 0; c < channels; c++)
			put16(f, (unsigned)(s & 0xffff));
	}
	CHECK(!fclose(f));
}

/* A mono 16-bit WAV file */
static void write_wav(const char *path, const float *x, long n)
{
	write_wav_channels(path, x, n, 1);
}

/* A watch at bph: every beat, three short decaying bursts (the unlocking,
 * the impulse and the drop), with a little noise. Exact beat period, so the
 * rate is 0 s/d with cal 0. */
static float *watch_signal(long n, int bph)
{
	float *x = calloc(n, sizeof(*x));
	CHECK(x);
	unsigned seed = 12345;
	for(long i = 0; i < n; i++) {
		seed = seed * 1103515245u + 12345u;
		x[i] = 0.002f * (((seed >> 16) & 0x7fff) / 16384.0f - 1);
	}
	const double beat = 3600.0 * RATE / bph;
	static const double offsets_ms[3] = {0, 4, 9}, levels[3] = {0.25, 0.6, 1.0};
	for(long b = 0; b * beat < n; b++) {
		for(int p = 0; p < 3; p++) {
			long start = (long)lrint(b * beat + offsets_ms[p] * RATE / 1000);
			for(long k = 0; k < RATE / 500 && start + k < n; k++)
				x[start + k] += levels[p] * 0.5 * exp(-k / (RATE / 4000.0)) *
					sin(2 * M_PI * 4000.0 * k / RATE);
		}
	}
	return x;
}

static int quiet = 1;	   // run_cli adds -q: no progress lines in the test log
static char **capture_err; // if set, run_cli keeps the standard error of the run here (g_free)

/* Run the program with args (NULL-terminated, without the program name);
 * its standard output is kept in *out (g_free) */
static int run_cli(char **out, ...)
{
	char *argv[32] = {CLI_NAME};
	int argc = 1;
	va_list ap;
	va_start(ap, out);
	for(char *a; (a = va_arg(ap, char *)) && argc < 30;)
		argv[argc++] = a;
	va_end(ap);
	char *path = path_in("stdout.txt");
	fflush(stdout);
	CHECK(freopen(path, "w", stdout));
	if(quiet) argv[argc++] = "-q";
	int saved_err = -1;
	char *err_path = NULL;
	if(capture_err) {
		/* Only for the run that asks for it: the stream goes back to where it was */
		err_path = path_in("stderr.txt");
		fflush(stderr);
		saved_err = dup(fileno(stderr));
		CHECK(saved_err >= 0);
		CHECK(freopen(err_path, "w", stderr));
	}
	int status = run(argc, argv);
	fflush(stdout);
	if(capture_err) {
		fflush(stderr);
		CHECK(dup2(saved_err, fileno(stderr)) >= 0);
		close(saved_err);
		clearerr(stderr);
		CHECK(g_file_get_contents(err_path, capture_err, NULL, NULL));
		g_remove(err_path);
		g_free(err_path);
	}
	char *text = NULL;
	CHECK(g_file_get_contents(path, &text, NULL, NULL));
	g_free(path);
	if(out)
		*out = text;
	else
		g_free(text);
	return status;
}

/* The value in column `col` (0 = mean) of a row of the summary table */
static int row_value(const char *text, const char *row, int col, double *value)
{
	const char *p = strstr(text, row);
	if(!p) return 0;
	p += strlen(row);
	for(int i = 0; i <= col; i++) {
		char *end;
		while(*p == ' ')
			p++;
		if(!strncmp(p, "no data", 7)) return 0;
		*value = strtod(p, &end);
		if(end == p) return 0;
		p = end;
	}
	return 1;
}

/* A row of the summary table, to compare (g_free) */
static char *row_text(const char *text, const char *row)
{
	const char *p = strstr(text, row);
	if(!p) return g_strdup("");
	const char *eol = strchr(p, '\n');
	return eol ? g_strndup(p, eol - p) : g_strdup(p);
}

static void test_options(const char *wav)
{
	CHECK(run_cli(NULL, "--help", NULL) == EXIT_OK);
	CHECK(run_cli(NULL, "--version", NULL) == EXIT_OK);
	CHECK(run_cli(NULL, NULL) == EXIT_USAGE);		     // no recording
	CHECK(run_cli(NULL, "--cal", "0", wav, NULL) == EXIT_USAGE); // no watch
	CHECK(run_cli(NULL, "--bph", "21600", "--cal", "0", wav, NULL) ==
		EXIT_USAGE); // no lift angle
	/* Without --cal: 0 s/d */
	char *out;
	CHECK(run_cli(&out, "--bph", "21600", "--lift-angle", "52", wav, NULL) == EXIT_OK);
	CHECK(strstr(out, "Calibration:  +0.0 s/d"));
	g_free(out);
	CHECK(run_cli(NULL, "--watch", "W", "--bph", "21600", "--cal", "0", wav, NULL) ==
		EXIT_USAGE);
	CHECK(run_cli(NULL, "--bph", "1000", "-l", "52", "-c", "0", wav, NULL) == EXIT_USAGE);
	CHECK(run_cli(NULL, "--bph", "fast", "-l", "52", "-c", "0", wav, NULL) == EXIT_USAGE);
	CHECK(run_cli(NULL, "--bph", "21600", "-l", "5", "-c", "0", wav, NULL) == EXIT_USAGE);
	CHECK(run_cli(NULL, "--bph", "21600", "-l", "52", "-c", "200", wav, NULL) == EXIT_USAGE);
	CHECK(run_cli(NULL, "--bph", "21600", "-l", "52", "-c", "1.25", wav, NULL) == EXIT_USAGE);
	CHECK(run_cli(NULL, "--bph", "21600", "-l", "52", "-c", "0", "--channel", "2", wav, NULL) ==
		EXIT_USAGE);
	CHECK(run_cli(NULL, "--bph", "21600", "-l", "52", "-c", "0", "--frobnicate", wav, NULL) ==
		EXIT_USAGE);
	CHECK(run_cli(NULL, "--bph", "21600", "-l", "52", "-c", "0", wav, wav, NULL) == EXIT_USAGE);
	CHECK(run_cli(NULL, "--bph", "21600", "-b", "18000", "-l", "52", "-c", "0", wav, NULL) ==
		EXIT_USAGE);
	CHECK(run_cli(NULL, "--watch", "Not saved", "-c", "0", wav, NULL) == EXIT_USAGE);
}

/* Other ways of giving the options, and the values that are refused */
static void test_option_forms(const char *wav)
{
	char *out;
	/* --name=value */
	CHECK(run_cli(&out, "--bph=21600", "--lift-angle=52", "--cal=0", wav, NULL) == EXIT_OK);
	CHECK(strstr(out, "Beat rate:    21600 bph") && strstr(out, "Lift angle:   52 deg"));
	g_free(out);
	CHECK(run_cli(NULL, "-h", NULL) == EXIT_OK);

	/* From here on no "-q" is added after the options */
	quiet = 0;
	/* What follows "--" is the recording, also if it starts with a dash */
	CHECK(run_cli(NULL, "-q", "-b", "21600", "-l", "52", "--", wav, NULL) == EXIT_OK);
	/* An option at the end, without its value */
	CHECK(run_cli(NULL, "-b", "21600", "-l", NULL) == EXIT_USAGE);
	CHECK(run_cli(NULL, "-b", "21600", "-l", "52", "--cal", NULL) == EXIT_USAGE);
	/* --progress writes the progress on the error output; without it, only on a terminal */
	CHECK(run_cli(NULL, "--progress", "-b", "21600", "-l", "52", wav, NULL) == EXIT_OK);
	CHECK(run_cli(NULL, "-b", "21600", "-l", "52", wav, NULL) == EXIT_OK);
	quiet = 1;

	CHECK(run_cli(NULL, "-b", "21600", "-l", "52", "--channel", "x", wav, NULL) == EXIT_USAGE);
	CHECK(run_cli(NULL, "-b", "21600", "-l", "52", "--channel", "0", wav, NULL) == EXIT_USAGE);
	CHECK(run_cli(NULL, "-b", "21600", "-l", "52", "--tgj", "", wav, NULL) == EXIT_USAGE);
	CHECK(run_cli(NULL, "-b", "21600", "-l", "52", "-s", "abc", wav, NULL) == EXIT_USAGE);
	CHECK(run_cli(NULL, "-b", "21600", "-l", "52", "-s", "-1", wav, NULL) == EXIT_USAGE);
	CHECK(run_cli(NULL, "-b", "21600", "-l", "52", "-c", "nan", wav, NULL) == EXIT_USAGE);
	CHECK(run_cli(NULL, "-b", "21600", "-l", "abc", wav, NULL) == EXIT_USAGE);
	CHECK(run_cli(&out, "-b", "21600", "-l", "52", "--channel", "mix", wav, NULL) == EXIT_OK);
	g_free(out);
}

/* The settling time of tg-expert.ini: out of range counts as none, a valid one is used.
 * The file is read at each run, so it is rewritten between them */
static void test_ini_settling(const char *wav)
{
	char *out;
	CHECK(g_file_set_contents(ini_path, "[tg]\nsettling_seconds=-5\n" INI_WATCH, -1, NULL));
	CHECK(run_cli(&out, "-b", "21600", "-l", "52", "-c", "0", wav, NULL) == EXIT_OK);
	CHECK(strstr(out, "Settling:     none (tg-expert.ini)"));
	g_free(out);

	CHECK(g_file_set_contents(ini_path, "[tg]\nsettling_seconds=5\n" INI_WATCH, -1, NULL));
	CHECK(run_cli(&out, "-b", "21600", "-l", "52", "-c", "0", wav, NULL) == EXIT_OK);
	CHECK(strstr(out, "Settling:     5 s from the start (tg-expert.ini)"));
	g_free(out);

	CHECK(g_file_set_contents(ini_path, INI_WATCH, -1, NULL));
}

/* The light algorithm of tg-expert.ini: the recording goes in every other frame */
static void test_ini_light(const char *wav)
{
	char *out;
	CHECK(g_file_set_contents(ini_path, "[tg]\nlight_algorithm=1\n" INI_WATCH, -1, NULL));
	CHECK(run_cli(&out, "-b", "21600", "-l", "52", "-c", "0", wav, NULL) == EXIT_OK);
	CHECK(strstr(out, "Algorithm:    light, "));
	g_free(out);
	CHECK(g_file_set_contents(ini_path, INI_WATCH, -1, NULL));
}

/* --diagnose: how the analysis cycles ended, on the error output */
static void test_diagnose(void)
{
	long n = 20L * RATE;
	float *x = watch_signal(n, 21600);
	char *wav = path_in("diagnose.wav");
	write_wav(wav, x, n);
	free(x);

	char *out, *err = NULL;
	capture_err = &err;
	CHECK(run_cli(&out, "-b", "21600", "-l", "52", "-c", "0", "--diagnose", wav, NULL) ==
		EXIT_OK);
	capture_err = NULL;
	CHECK(err);
	unsigned long long cycles = 0;
	const char *at = strstr(err, "Diagnosis: ");
	CHECK(at && sscanf(at, "Diagnosis: %llu analysis cycles", &cycles) == 1);
	CHECK(cycles >= 5); // one per Trend interval (2 s) of the 20 s recording
	CHECK(strstr(err, "Cycles with a rate but no amplitude:"));
	CHECK(strstr(out, "Rate (s/d)")); // the summary is still on the standard output
	g_free(err);
	g_free(out);
	g_remove(wav);
	g_free(wav);
}

/* A recording with more than one channel: all mixed, or one of them */
static void test_channels(void)
{
	long n = 20L * RATE;
	float *x = watch_signal(n, 21600);
	char *wav = path_in("stereo.wav");
	write_wav_channels(wav, x, n, 2);
	free(x);

	char *out;
	CHECK(run_cli(&out, "-b", "21600", "-l", "52", "-c", "0", wav, NULL) == EXIT_OK);
	CHECK(strstr(out, "44100 Hz, 2 channels, all mixed"));
	g_free(out);
	CHECK(run_cli(&out, "-b", "21600", "-l", "52", "-c", "0", "--channel", "2", wav, NULL) ==
		EXIT_OK);
	CHECK(strstr(out, "44100 Hz, 2 channels, channel 2"));
	g_free(out);
	CHECK(run_cli(NULL, "-b", "21600", "-l", "52", "-c", "0", "--channel", "3", wav, NULL) ==
		EXIT_USAGE);
	g_remove(wav);
	g_free(wav);
}

static void test_bad_input(void)
{
	char *missing = path_in("missing.wav");
	CHECK(run_cli(NULL, "-b", "21600", "-l", "52", "-c", "0", missing, NULL) == EXIT_INPUT);
	char *bad = path_in("not-audio.wav");
	CHECK(g_file_set_contents(bad, "this is not a recording", -1, NULL));
	CHECK(run_cli(NULL, "-b", "21600", "-l", "52", "-c", "0", bad, NULL) == EXIT_INPUT);
	g_free(missing);
	g_free(bad);
}

static void test_silence(void)
{
	long n = 20L * RATE;
	float *x = calloc(n, sizeof(*x));
	char *wav = path_in("silence.wav");
	write_wav(wav, x, n);
	char *out;
	CHECK(run_cli(&out, "-b", "21600", "-l", "52", "-c", "0", wav, NULL) == EXIT_OK);
	CHECK(strstr(out, "Summarised:   no data"));
	double v;
	CHECK(!row_value(out, "Rate (s/d)", 0, &v));
	CHECK(strstr(out, "no data"));
	g_free(out);
	/* With the beat rate to guess and no signal, nothing is detected */
	CHECK(run_cli(&out, "-b", "auto", "-l", "52", "-c", "0", wav, NULL) == EXIT_OK);
	CHECK(strstr(out, "Beat rate:    auto (not detected)"));
	g_free(out);
	/* Nothing to save */
	char *tgj = path_in("silence.tgj");
	CHECK(run_cli(NULL, "-b", "21600", "-l", "52", "-c", "0", "--tgj", tgj, wav, NULL) ==
		EXIT_OUTPUT);
	CHECK(!g_file_test(tgj, G_FILE_TEST_EXISTS));
	g_free(tgj);
	g_free(wav);
	free(x);
}

static void test_watch(void)
{
	long n = 60L * RATE;
	float *x = watch_signal(n, 21600);
	char *wav = path_in("watch 21600.wav");
	write_wav(wav, x, n);
	free(x);

	char *out;
	CHECK(run_cli(&out, "--bph", "21600", "--lift-angle", "52", "--cal", "0", wav, NULL) ==
		EXIT_OK);
	fprintf(stderr, "%s", out); // for the record
	CHECK(strstr(out, "Recording:    watch 21600.wav"));
	CHECK(strstr(out, "Beat rate:    21600 bph"));
	CHECK(strstr(out, "Calibration:  +0.0 s/d"));
	char *rate_row = row_text(out, "Rate (s/d)");
	double rate;
	CHECK(row_value(out, "Rate (s/d)", 0, &rate));
	CHECK(fabs(rate) < 2);
	g_free(out);

	/* The cal moves the rate by its value, as in the program (compute_results) */
	CHECK(run_cli(&out, "-b", "21600", "-l", "52", "-c", "+10", wav, NULL) == EXIT_OK);
	CHECK(strstr(out, "Calibration:  +10.0 s/d"));
	double corrected;
	CHECK(row_value(out, "Rate (s/d)", 0, &corrected));
	CHECK(fabs(corrected - rate - 10) < 0.5);
	g_free(out);

	/* --settling instead of the ini (which has none): the first 30 s are left out */
	CHECK(run_cli(&out, "-b", "21600", "-l", "52", "--settling", "30", wav, NULL) == EXIT_OK);
	CHECK(strstr(out, "Settling:     30 s from the start (--settling)"));
	double settled;
	CHECK(row_value(out, "Rate (s/d)", 0, &settled));
	g_free(out);
	CHECK(run_cli(NULL, "-b", "21600", "-l", "52", "-s", "4000", wav, NULL) == EXIT_USAGE);

	/* The same watch, saved */
	CHECK(run_cli(&out, "--watch", "Test watch", "-c", "0", wav, NULL) == EXIT_OK);
	CHECK(strstr(out, "Watch:        Test watch (saved watch)"));
	char *saved_row = row_text(out, "Rate (s/d)");
	CHECK(!strcmp(saved_row, rate_row)); // the same analysis
	g_free(saved_row);
	g_free(out);

	/* auto finds the beat rate; guess, its earlier name, too */
	CHECK(run_cli(&out, "-b", "auto", "-l", "52", "-c", "0", wav, NULL) == EXIT_OK);
	CHECK(strstr(out, "auto (21600 bph detected)"));
	g_free(out);
	CHECK(run_cli(&out, "-b", "guess", "-l", "52", "-c", "0", wav, NULL) == EXIT_OK);
	CHECK(strstr(out, "auto (21600 bph detected)"));
	g_free(out);

	/* The TGJ: one run, named after the recording, which opens again */
	char *tgj = path_in("watch.tgj");
	CHECK(run_cli(NULL, "-b", "21600", "-l", "52", "-c", "0", "--tgj", tgj, wav, NULL) ==
		EXIT_OK);
	FILE *f = g_fopen(tgj, "rb");
	CHECK(f);
	struct snapshot **s;
	char **names;
	struct trend **trends;
	uint64_t count;
	struct project_metadata meta;
	CHECK(read_file(f, &s, &names, &trends, &count, &meta) == 0);
	fclose(f);
	CHECK(count == 1 && s[0]->saved_state && s[0]->run == 1);
	CHECK(names[0] && !strcmp(names[0], "watch 21600"));
	CHECK(s[0]->notes && strstr(s[0]->notes, "Created from recording: watch 21600.wav"));
	CHECK(trends[0] && trends[0]->count > 10 && trends[0]->rate.n > 10);
	CHECK(fabs(trend_stats_mean(&trends[0]->rate) - rate) < 0.05);
	CHECK(s[0]->bph == 21600 && s[0]->la == 52 && s[0]->cal == 0);
	snapshot_destroy(s[0]);
	free(names[0]);
	trend_free(trends[0]);
	free(s);
	free(names);
	free(trends);
	project_metadata_free(&meta);

	/* It is not replaced without --force */
	CHECK(run_cli(NULL, "-b", "21600", "-l", "52", "-c", "0", "--tgj", tgj, wav, NULL) ==
		EXIT_OUTPUT);
	CHECK(run_cli(NULL, "-b", "21600", "-l", "52", "-c", "0", "--tgj", tgj, "--force", wav,
		      NULL) == EXIT_OK);
	/* A folder that does not exist */
	char *nowhere = g_build_filename(dir, "no-such-folder", "x.tgj", NULL);
	CHECK(run_cli(NULL, "-b", "21600", "-l", "52", "-c", "0", "--tgj", nowhere, wav, NULL) ==
		EXIT_OUTPUT);
	g_free(nowhere);
	g_remove(tgj);
	g_free(tgj);
	g_free(rate_row);
	g_free(wav);
}

int main(void)
{
	dir = g_dir_make_tmp("tg-cli-XXXXXX", NULL);
	CHECK(dir);
	// Settings of its own, with one saved watch; read once, before anything else
	g_setenv("XDG_CONFIG_HOME", dir, TRUE);
	char *ini = path_in(CONFIG_FILE_NAME);
	ini_path = ini;
	CHECK(g_file_set_contents(ini, INI_WATCH, -1, NULL));

	long n = 10L * RATE;
	float *x = watch_signal(n, 21600);
	char *wav = path_in("short.wav");
	write_wav(wav, x, n);
	free(x);

	test_options(wav);
	test_option_forms(wav);
	test_ini_settling(wav);
	test_ini_light(wav);
	test_bad_input();
	test_silence();
	test_diagnose();
	test_channels();
	test_watch();

	g_remove(wav);
	g_free(wav);
	g_remove(ini);
	g_free(ini);
	char *so = path_in("stdout.txt");
	g_remove(so);
	g_free(so);
	char *bad = path_in("not-audio.wav");
	g_remove(bad);
	g_free(bad);
	char *sil = path_in("silence.wav");
	g_remove(sil);
	g_free(sil);
	char *w = path_in("watch 21600.wav");
	g_remove(w);
	g_free(w);
	g_rmdir(dir);
	g_free(dir);
	return 0;
}
