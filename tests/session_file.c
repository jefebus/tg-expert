/* TG-30: proposed session filename and safe replacement of the destination.
 *
 * Build: it includes src/core/session.c and only needs GLib (and the GTK headers
 * pulled in by tg.h), e.g. in MSYS2:
 *   gcc -o session_file tests/session_file.c $(pkg-config --cflags --libs gtk+-3.0) */
#include <assert.h>
#include <glib/gstdio.h>

#include "../src/core/session.c"

#define CHECK(X)                                                        \
	do {                                                            \
		if(!(X)) {                                              \
			fprintf(stderr, "line %d: %s\n", __LINE__, #X); \
			abort();                                        \
		}                                                       \
	} while(0)

static int same_text(char *s, const char *expected)
{
	int r = s && !strcmp(s, expected);
	g_free(s);
	return r;
}

static void test_names(void)
{
	CHECK(same_text(session_suggest_filename("2026-11-25", "Revisión Omega"),
		"2026-11-25 Revisión Omega.tgj"));
	CHECK(same_text(session_suggest_filename("2026-11-25", NULL), "2026-11-25.tgj"));
	CHECK(same_text(session_suggest_filename("2026-11-25", "   "), "2026-11-25.tgj"));
	CHECK(same_text(session_suggest_filename("2026-11-25", "a/b\\c:d*e?f\"g<h>i|j"),
		"2026-11-25 a_b_c_d_e_f_g_h_i_j.tgj"));
	CHECK(same_text(session_suggest_filename("2026-11-25", "line\nbreak\ttab"),
		"2026-11-25 line_break_tab.tgj"));
	CHECK(same_text(
		session_suggest_filename("2026-11-25", "  name. "), "2026-11-25 name_.tgj"));
	CHECK(same_text(
		session_suggest_filename("2026-11-25", "Reloj \xE2\x82\xAC \xF0\x9F\x95\x90"),
		"2026-11-25 Reloj \xE2\x82\xAC \xF0\x9F\x95\x90.tgj"));
	CHECK(session_sanitize_filename_part(NULL) == NULL);
	CHECK(session_sanitize_filename_part("") == NULL);
	CHECK(same_text(session_sanitize_filename_part("..."), "___"));
}

static int write_text(FILE *f, void *data)
{
	return fputs(data, f) == EOF;
}

static int write_and_fail(FILE *f, void *data)
{
	fputs(data, f);
	return 1;
}

static char *read_all(const char *path)
{
	char *s = NULL;
	if(!g_file_get_contents(path, &s, NULL, NULL)) return NULL;
	return s;
}

static int count_entries(const char *dir)
{
	GDir *d = g_dir_open(dir, 0, NULL);
	CHECK(d);
	int n = 0;
	while(g_dir_read_name(d))
		n++;
	g_dir_close(d);
	return n;
}

static void test_safe_write(void)
{
	char *dir = g_dir_make_tmp("tg-session-XXXXXX", NULL);
	CHECK(dir);
	/* Spaces and non-ASCII characters in the name */
	char *path = g_build_filename(dir, "2026-11-25 Revisión ñ €.tgj", NULL);

	CHECK(session_write_file_safely(path, write_text, "first") == 0);
	CHECK(same_text(read_all(path), "first"));
	CHECK(count_entries(dir) == 1);

	/* Replacing an existing file */
	CHECK(session_write_file_safely(path, write_text, "second") == 0);
	CHECK(same_text(read_all(path), "second"));
	CHECK(count_entries(dir) == 1);

	/* A failed write keeps the previous file and leaves no temporary file */
	CHECK(session_write_file_safely(path, write_and_fail, "broken") != 0);
	CHECK(same_text(read_all(path), "second"));
	CHECK(count_entries(dir) == 1);

	/* A destination in a folder that does not exist fails cleanly */
	char *missing = g_build_filename(dir, "no-such-folder", "x.tgj", NULL);
	CHECK(session_write_file_safely(missing, write_text, "x") != 0);
	CHECK(count_entries(dir) == 1);
	g_free(missing);

	/* The destination cannot be replaced (it is a folder): the folder stays */
	char *folder = g_build_filename(dir, "folder.tgj", NULL);
	CHECK(g_mkdir(folder, 0700) == 0);
	CHECK(session_write_file_safely(folder, write_text, "x") != 0);
	CHECK(g_file_test(folder, G_FILE_TEST_IS_DIR));
	CHECK(count_entries(dir) == 2);
	g_rmdir(folder);
	g_free(folder);

	CHECK(session_write_file_safely(NULL, write_text, "x") != 0);
	CHECK(session_write_file_safely("", write_text, "x") != 0);

	g_remove(path);
	g_rmdir(dir);
	g_free(path);
	g_free(dir);
}

/* TG-36: File > Open recent */

static int list_length(gchar **l)
{
	int n = 0;
	while(l && l[n])
		n++;
	return n;
}

/* The kept form of a path, to compare with the list */
static char *kept(const char *path)
{
	gchar **l = session_recent_add(NULL, path, 1);
	char *s = g_strdup(l[0]);
	g_strfreev(l);
	return s;
}

static int same_file(const char *a, const char *b)
{
	char *ka = session_recent_key(a), *kb = session_recent_key(b);
	int r = ka && kb && !strcmp(ka, kb);
	g_free(ka);
	g_free(kb);
	return r;
}

/* Add path to l, which is replaced */
static gchar **add(gchar **l, const char *path)
{
	gchar **n = session_recent_add((const gchar *const *)l, path, RECENT_SESSIONS_MAX);
	g_strfreev(l);
	return n;
}

static void test_recent(void)
{
	char *dir = g_dir_make_tmp("tg-recent-XXXXXX", NULL);
	CHECK(dir);
	char *p[6];
	for(int i = 0; i < 6; i++) {
		char name[32];
		snprintf(name, sizeof(name), "sesión %d.tgj", i);
		p[i] = g_build_filename(dir, name, NULL);
	}

	/* The newest first */
	gchar **l = NULL;
	l = add(l, p[0]);
	l = add(l, p[1]);
	l = add(l, p[2]);
	CHECK(list_length(l) == 3);
	CHECK(same_file(l[0], p[2]) && same_file(l[1], p[1]) && same_file(l[2], p[0]));

	/* Opening or saving one again moves it first, without a duplicate */
	l = add(l, p[0]);
	CHECK(list_length(l) == 3);
	CHECK(same_file(l[0], p[0]) && same_file(l[1], p[2]) && same_file(l[2], p[1]));

	/* The same file written another way is not a duplicate */
	char *dotted = g_build_filename(dir, ".", "sesión 2.tgj", NULL);
	l = add(l, dotted);
	CHECK(list_length(l) == 3 && same_file(l[0], p[2]) && same_file(l[1], p[0]));
	char *kept_dotted = kept(dotted);
	CHECK(!strstr(kept_dotted, G_DIR_SEPARATOR_S "." G_DIR_SEPARATOR_S)); // kept without "."
	g_free(kept_dotted);
	g_free(dotted);
#ifdef _WIN32
	/* Windows: no case, and '/' or '\' */
	char *upper = g_utf8_strup(p[2], -1);
	CHECK(same_file(upper, p[2]));
	for(char *c = upper; *c; c++)
		if(*c == '\\') *c = '/';
	CHECK(same_file(upper, p[2]));
	g_free(upper);
#else
	char *upper = g_utf8_strup(p[2], -1);
	CHECK(!same_file(upper, p[2])); // other systems tell case apart
	g_free(upper);
#endif
	CHECK(!same_file(p[1], p[2]));

	/* At most RECENT_SESSIONS_MAX: the oldest goes */
	l = add(l, p[3]);
	l = add(l, p[4]);
	l = add(l, p[5]);
	CHECK(RECENT_SESSIONS_MAX == 4);
	CHECK(list_length(l) == 4);
	CHECK(same_file(l[0], p[5]) && same_file(l[1], p[4]) && same_file(l[2], p[3]) &&
		same_file(l[3], p[2]));

	/* Kept in the settings and read back the same, after a restart */
	GKeyFile *kf = g_key_file_new();
	g_key_file_set_integer(kf, "tg", "bph", 21600); // other settings stay
	session_recent_write(kf, (const gchar *const *)l);
	gsize size;
	gchar *data = g_key_file_to_data(kf, &size, NULL);
	g_key_file_free(kf);
	kf = g_key_file_new();
	CHECK(g_key_file_load_from_data(kf, data, size, G_KEY_FILE_NONE, NULL));
	g_free(data);
	gchar **r = session_recent_read(kf, RECENT_SESSIONS_MAX);
	CHECK(list_length(r) == 4);
	for(int i = 0; i < 4; i++)
		CHECK(!strcmp(r[i], l[i]));
	CHECK(g_key_file_get_integer(kf, "tg", "bph", NULL) == 21600);
	g_strfreev(r);

	/* A shorter list replaces the longer one: no old entries stay */
	gchar *two[] = {l[1], l[0], NULL};
	session_recent_write(kf, (const gchar *const *)two);
	r = session_recent_read(kf, RECENT_SESSIONS_MAX);
	CHECK(list_length(r) == 2 && !strcmp(r[0], l[1]) && !strcmp(r[1], l[0]));
	g_strfreev(r);

	/* Settings edited by hand: empty, repeated and extra entries are left out */
	g_key_file_remove_group(kf, "recent", NULL);
	g_key_file_set_string(kf, "recent", "file1", l[0]);
	g_key_file_set_string(kf, "recent", "file2", "");
	g_key_file_set_string(kf, "recent", "file3", l[0]);
	g_key_file_set_string(kf, "recent", "file4", l[1]);
	g_key_file_set_string(kf, "recent", "file5", l[2]); // beyond the limit
	r = session_recent_read(kf, RECENT_SESSIONS_MAX);
	CHECK(list_length(r) == 2 && !strcmp(r[0], l[0]) && !strcmp(r[1], l[1]));
	g_strfreev(r);

	/* No settings yet: an empty list */
	g_key_file_free(kf);
	kf = g_key_file_new();
	r = session_recent_read(kf, RECENT_SESSIONS_MAX);
	CHECK(list_length(r) == 0);
	g_strfreev(r);
	g_key_file_free(kf);

	/* A file that is missing stays listed (a drive may be disconnected):
	 * the list does not look at the disk */
	CHECK(!g_file_test(p[5], G_FILE_TEST_EXISTS) && same_file(l[0], p[5]));

	/* Nothing to add */
	gchar **same = session_recent_add((const gchar *const *)l, NULL, RECENT_SESSIONS_MAX);
	CHECK(list_length(same) == 4);
	g_strfreev(same);
	same = session_recent_add((const gchar *const *)l, "", RECENT_SESSIONS_MAX);
	CHECK(list_length(same) == 4);
	g_strfreev(same);

	g_strfreev(l);
	for(int i = 0; i < 6; i++)
		g_free(p[i]);
	g_rmdir(dir);
	g_free(dir);
}

/* What the window decides about the state of the session */
static void test_state(void)
{
	CHECK(!session_text_set(NULL) && !session_text_set("") && session_text_set(" "));

	/* Something besides the live display: a file, tabs, or any text of the project */
	struct project_metadata m = {0};
	CHECK(!session_has_content(&m, NULL, 0));
	CHECK(session_has_content(&m, "session.tgj", 0));
	CHECK(session_has_content(&m, NULL, 1));
	m.owner = "Ana";
	CHECK(session_has_content(&m, NULL, 0));
	m.owner = ""; // empty is not set
	CHECK(!session_has_content(&m, NULL, 0));
	m.owner = NULL;
	m.notes = "note";
	CHECK(session_has_content(&m, NULL, 0));
	m.notes = NULL;

	/* The live Trend changed: other readings, or another one that started later */
	struct trend t = {.count = 5, .start_us = 100};
	CHECK(!session_trend_changed(NULL, 0, 0));
	CHECK(!session_trend_changed(&t, 5, 100));
	CHECK(session_trend_changed(&t, 4, 100));
	CHECK(session_trend_changed(&t, 5, 200));
	t.count = 0;
	CHECK(!session_trend_changed(&t, 0, 200)); // empty: when it started does not count

	/* The title of the window */
	char *s = session_window_title(&m, NULL, 0);
	CHECK(!strcmp(s, PROGRAM_NAME " " VERSION));
	g_free(s);
	s = session_window_title(&m, NULL, 1);
	CHECK(!strcmp(s, PROGRAM_NAME " " VERSION " *"));
	g_free(s);
	s = session_window_title(&m, "/some/dir/watch.tgj", 0);
	CHECK(!strcmp(s, PROGRAM_NAME " " VERSION " \xE2\x80\x94 watch.tgj"));
	g_free(s);
	m.title = "Omega 2500";
	s = session_window_title(&m, NULL, 0);
	CHECK(!strcmp(s, PROGRAM_NAME " " VERSION " \xE2\x80\x94 Omega 2500"));
	g_free(s);
	s = session_window_title(&m, "watch.tgj", 1);
	CHECK(!strcmp(s, PROGRAM_NAME " " VERSION " \xE2\x80\x94 Omega 2500 (watch.tgj) *"));
	g_free(s);

	/* The end of the last run, and a long pause before the next one */
	struct snapshot run1 = {.saved_state = 1, .wall_time = 1000};
	struct snapshot run2 = {.saved_state = 1, .wall_time = 3000};
	struct snapshot snap = {.wall_time = 9000}; // a snapshot is not a run
	const struct snapshot *list[] = {&run1, NULL, &snap, &run2};
	CHECK(session_last_run_end(list, 4) == 3000);
	CHECK(session_last_run_end(list, 0) == 0);
	CHECK(!session_gap_is_long(0, 5000));	 // no run before
	CHECK(!session_gap_is_long(3000, 3600)); // ten minutes exactly
	CHECK(session_gap_is_long(3000, 3601));

	/* A note goes first in the notes of a run */
	char *n = session_note_prepend("origin", NULL);
	CHECK(!strcmp(n, "origin"));
	free(n);
	n = session_note_prepend("origin", "");
	CHECK(!strcmp(n, "origin"));
	free(n);
	n = session_note_prepend("origin", "my notes\nsecond line");
	CHECK(!strcmp(n, "origin\nmy notes\nsecond line"));
	free(n);
}

int main(void)
{
	test_names();
	test_safe_write();
	test_recent();
	test_state();
	return 0;
}
