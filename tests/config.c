/* The settings file (src/core/config.c): the saved watches, the remembered watch, and what
 * is written when the settings change. It never reads or writes the user's own
 * settings: the file is in a temporary folder, and load_config(), which looks for
 * the user's folder, is not used. */
#include <assert.h>
#include <glib/gstdio.h>

#include "../src/tg.h"

#define CHECK(X)                                                        \
	do {                                                            \
		if(!(X)) {                                              \
			fprintf(stderr, "line %d: %s\n", __LINE__, #X); \
			abort();                                        \
		}                                                       \
	} while(0)

/* What config.c and algorithm_settings.c ask of the rest of the program */
static int errors;
static int recording_open;

void error(char *format, ...)
{
	UNUSED(format);
	errors++;
}

int audio_file_is_open(void)
{
	return recording_open;
}

static int count(gchar **list)
{
	int n = 0;
	while(list[n])
		n++;
	return n;
}

static void test_names(void)
{
	CHECK(watch_name_valid("Omega 2500") && watch_name_valid("ñandú — reloj"));
	CHECK(!watch_name_valid(NULL) && !watch_name_valid(""));
	CHECK(!watch_name_valid(" lead") && !watch_name_valid("trail "));
	CHECK(!watch_name_valid("a[b") && !watch_name_valid("a]b") && !watch_name_valid("a\tb"));
	CHECK(!watch_name_valid("\xff\xfe"));
	char name[100];
	memset(name, 'x', sizeof(name));
	name[WATCH_NAME_MAX] = 0;
	CHECK(watch_name_valid(name));
	name[WATCH_NAME_MAX] = 'x';
	name[WATCH_NAME_MAX + 1] = 0;
	CHECK(!watch_name_valid(name));
}

static void test_watches(struct main_window *w)
{
	int bph;
	double la;
	gchar **list = list_watches(w);
	CHECK(count(list) == 0);
	g_strfreev(list);

	set_watch(w, "Omega 2500", 25200, 47);
	set_watch(w, "Guess", 0, 52);
	set_watch(w, "Seiko", 21600, 53.5);
	CHECK(g_file_test(w->config_file_name, G_FILE_TEST_EXISTS)); // set_watch saves

	CHECK(get_watch(w, "Omega 2500", &bph, &la) == 0 && bph == 25200 && la == 47);
	CHECK(get_watch(w, "Guess", &bph, &la) == 0 && bph == 0 && la == 52); // 0 is "guess"
	CHECK(get_watch(w, "Seiko", &bph, &la) == 0 && bph == 21600 && la == 53.5);
	CHECK(get_watch(w, "Not saved", &bph, &la) == 1);
	CHECK(get_watch(w, "a[b", &bph, &la) == 1);
	CHECK(get_watch(w, NULL, &bph, &la) == 1);
	CHECK(watch_exists(w, "Seiko") && !watch_exists(w, "Not saved") && !watch_exists(w, "[x]"));

	/* The order of the file is the order of the list */
	list = list_watches(w);
	CHECK(count(list) == 3);
	CHECK(!strcmp(list[0], "Omega 2500") && !strcmp(list[1], "Guess") &&
		!strcmp(list[2], "Seiko"));
	g_strfreev(list);

	/* Values out of range are not a watch: not read, not listed */
	set_watch(w, "Too slow", MIN_BPH - 1, 47);
	set_watch(w, "Too fast", MAX_BPH + 1, 47);
	set_watch(w, "Low lift", 21600, MIN_LA - 1);
	set_watch(w, "High lift", 21600, MAX_LA + 1);
	set_watch(w, "bad[name", 21600, 47); // not written at all
	CHECK(get_watch(w, "Too slow", &bph, &la) == 1);
	CHECK(get_watch(w, "Too fast", &bph, &la) == 1);
	CHECK(get_watch(w, "Low lift", &bph, &la) == 1);
	CHECK(get_watch(w, "High lift", &bph, &la) == 1);
	CHECK(watch_exists(w, "Too slow")); // it is in the file, but not valid
	list = list_watches(w);
	CHECK(count(list) == 3);
	g_strfreev(list);
	/* A damaged entry: no lift angle */
	g_key_file_set_integer(w->config_file, "watch:Damaged", "bph", 21600);
	CHECK(get_watch(w, "Damaged", &bph, &la) == 1);

	/* Does a watch match the settings? */
	CHECK(watch_matches(w, "Omega 2500", 25200, 47));
	CHECK(watch_matches(w, "Omega 2500", 25200, 47.04));
	CHECK(!watch_matches(w, "Omega 2500", 25200, 47.1));
	CHECK(!watch_matches(w, "Omega 2500", 21600, 47));
	CHECK(!watch_matches(w, "Not saved", 25200, 47));
	CHECK(!watch_matches(w, NULL, 25200, 47));

	/* The remembered watch survives, and can be forgotten */
	CHECK(watch_remembered(w) == NULL);
	watch_remember(w, "Seiko");
	gchar *name = watch_remembered(w);
	CHECK(name && !strcmp(name, "Seiko"));
	g_free(name);
	watch_remember(w, NULL);
	CHECK(watch_remembered(w) == NULL);

	delete_watch(w, "Guess");
	delete_watch(w, "Not saved"); // nothing happens
	delete_watch(w, "bad[name");
	CHECK(!watch_exists(w, "Guess") && watch_exists(w, "Seiko"));
	list = list_watches(w);
	CHECK(count(list) == 2 && !strcmp(list[0], "Omega 2500") && !strcmp(list[1], "Seiko"));
	g_strfreev(list);
}

/* The value of a key of [tg] in the file as it is on disk, NULL if it is not there */
static gchar *saved_value(const char *file, const char *key)
{
	GKeyFile *kf = g_key_file_new();
	gchar *value = NULL;
	if(g_key_file_load_from_file(kf, file, G_KEY_FILE_NONE, NULL))
		value = g_key_file_get_string(kf, "tg", key, NULL);
	g_key_file_free(kf);
	return value;
}

static int saved_is(const char *file, const char *key, const char *expected)
{
	gchar *value = saved_value(file, key);
	int same = value && !strcmp(value, expected);
	g_free(value);
	return same;
}

static void test_saving(struct main_window *w)
{
	GError *err = NULL;
	w->bph = 21600;
	w->la = 47.5;
	w->cal = -20;
	w->nominal_sr = 48000;
	w->pending_audio_rate = 44100;
	w->device_cal = 7;
	CHECK(save_config_checked(w, &err) && !err);
	CHECK(saved_is(w->config_file_name, "bph", "21600"));
	CHECK(saved_is(w->config_file_name, "lift_angle", "47.5"));
	CHECK(saved_is(w->config_file_name, "calibration", "-20"));
	CHECK(saved_is(w->config_file_name, "audio_rate", "48000"));
	CHECK(saved_is(w->config_file_name, "version", VERSION));
	CHECK(saved_value(w->config_file_name, AUDIO_DEVICE_NAME_KEY) == NULL);
	CHECK(w->conf_data->bph == 21600 && w->conf_data->cal == -20);

	/* A recording as the input has its own rate and calibration: those of the device
	 * are saved, and the window keeps its own */
	recording_open = 1;
	CHECK(save_config_checked(w, &err) && !err);
	recording_open = 0;
	CHECK(saved_is(w->config_file_name, "audio_rate", "44100"));
	CHECK(saved_is(w->config_file_name, "calibration", "7"));
	CHECK(w->nominal_sr == 48000 && w->cal == -20);

	/* The devices are saved by name */
	w->audio_device_name = g_strdup("Fake mic");
	w->audio_output_device_name = g_strdup("ALSA | Speakers");
	CHECK(save_config_checked(w, &err) && !err);
	CHECK(saved_is(w->config_file_name, AUDIO_DEVICE_NAME_KEY, "Fake mic"));
	CHECK(saved_is(w->config_file_name, AUDIO_OUTPUT_DEVICE_NAME_KEY, "ALSA | Speakers"));

	/* Unknown keys and the watches of the file are kept */
	set_watch(w, "Omega 2500", 25200, 47);
	g_key_file_set_string(w->config_file, "future", "setting", "keep");
	CHECK(save_config_checked(w, &err) && !err);
	GKeyFile *kf = g_key_file_new();
	CHECK(g_key_file_load_from_file(kf, w->config_file_name, G_KEY_FILE_NONE, NULL));
	CHECK(g_key_file_has_group(kf, "watch:Omega 2500") && g_key_file_has_group(kf, "future"));
	g_key_file_free(kf);

	/* Only what changed is written again */
	g_remove(w->config_file_name);
	save_on_change(w);
	CHECK(!g_file_test(w->config_file_name, G_FILE_TEST_EXISTS));
	w->bph = 18000;
	save_on_change(w);
	CHECK(saved_is(w->config_file_name, "bph", "18000"));
	g_remove(w->config_file_name);
	g_free(w->audio_device_name);
	w->audio_device_name = g_strdup("Other mic");
	save_on_change(w);
	CHECK(saved_is(w->config_file_name, AUDIO_DEVICE_NAME_KEY, "Other mic"));
	g_remove(w->config_file_name);
	g_free(w->audio_output_device_name);
	w->audio_output_device_name = g_strdup("ALSA | Other");
	save_on_change(w);
	CHECK(saved_is(w->config_file_name, AUDIO_OUTPUT_DEVICE_NAME_KEY, "ALSA | Other"));

	/* A file that cannot be written: reported, and the settings stay as they were */
	gchar *good = w->config_file_name;
	w->config_file_name = g_build_filename(good, "no", "such", "folder", "tg.ini", NULL);
	w->bph = 14400;
	CHECK(!save_config_checked(w, &err) && err);
	g_clear_error(&err);
	CHECK(w->conf_data->bph == 18000);
	g_free(w->config_file_name);
	w->config_file_name = good;
}

int main(void)
{
	test_names();

	GError *err = NULL;
	gchar *dir = g_dir_make_tmp("tg-config-XXXXXX", &err);
	CHECK(dir);
	struct main_window w = {0};
	w.config_file = g_key_file_new();
	w.config_file_name = g_build_filename(dir, CONFIG_FILE_NAME, NULL);
	w.conf_data = tg_calloc(1, sizeof(struct conf_data));

	test_watches(&w);
	test_saving(&w);

	g_remove(w.config_file_name);
	g_free(w.audio_device_name);
	g_free(w.audio_output_device_name);
	close_config(&w);
	g_rmdir(dir);
	g_free(dir);
	CHECK(errors == 0);
	return 0;
}
