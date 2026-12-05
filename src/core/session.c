/*
    tg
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

/* Session files: the proposed filename and the safe replacement of the
 * destination. No GTK widgets here, so that it can be tested on its own. */

#include "tg.h"
#include <errno.h>
#include <fcntl.h>
#include <glib/gstdio.h>

#ifdef _WIN32
#include <windows.h>
#include <io.h>
#else
#include <unistd.h>
#endif

#ifndef O_BINARY
#define O_BINARY 0
#endif

/* Characters not allowed in filenames on Windows (and '/' everywhere) become
 * '_', as do control characters. Leading and trailing spaces are removed and
 * trailing dots or spaces replaced, which Windows would drop. Only the
 * filename is changed: the title stored in the session keeps its text.
 * Returns NULL if nothing usable is left. */
char *session_sanitize_filename_part(const char *text)
{
	if(!text) return NULL;
	char *s = g_strdup(text);
	g_strstrip(s);
	for(char *p = s; *p; p++)
		if((guchar)*p < 0x20 || (guchar)*p == 0x7f || strchr("\\/:*?\"<>|", *p)) *p = '_';
	size_t length = strlen(s);
	// Trailing dots and spaces become '_' (the length stays: "..." is "___")
	for(size_t i = length; i > 0 && (s[i - 1] == ' ' || s[i - 1] == '.'); i--)
		s[i - 1] = '_';
	if(!length || !g_utf8_validate(s, -1, NULL)) {
		g_free(s);
		return NULL;
	}
	return s;
}

/* "YYYY-MM-DD name<ext>", or "YYYY-MM-DD<ext>" without a usable name.
 * date is "YYYY-MM-DD" (today, local time), ext e.g. ".pdf". Free with g_free(). */
char *session_suggest_filename_ext(const char *date, const char *name, const char *ext)
{
	char *safe = session_sanitize_filename_part(name);
	char *s = safe ? g_strdup_printf("%s %s%s", date, safe, ext)
		       : g_strdup_printf("%s%s", date, ext);
	g_free(safe);
	return s;
}

/* The same for a session file (.tgj) */
char *session_suggest_filename(const char *date, const char *name)
{
	return session_suggest_filename_ext(date, name, ".tgj");
}

static int flush_to_disk(FILE *f)
{
	if(fflush(f)) return 1;
#ifdef _WIN32
	return _commit(_fileno(f)) != 0;
#else
	return fsync(fileno(f)) != 0;
#endif
}

/* Replace `to` by `from` in one step. The previous `to` stays in place if it fails. */
static int replace_file(const char *from, const char *to)
{
#ifdef _WIN32
	wchar_t *wfrom = g_utf8_to_utf16(from, -1, NULL, NULL, NULL);
	wchar_t *wto = g_utf8_to_utf16(to, -1, NULL, NULL, NULL);
	int ok = wfrom && wto &&
		MoveFileExW(wfrom, wto, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
	g_free(wfrom);
	g_free(wto);
	return !ok;
#else
	return rename(from, to) != 0;
#endif
}

/* Write a file through `writer` into a temporary file next to `path`, check
 * that everything was written and closed, and only then replace `path` with
 * it. On any failure the temporary file is removed and `path` is left as it
 * was. `path` is UTF-8 (GLib filename encoding on Windows). */
int session_write_file_safely(const char *path, int (*writer)(FILE *f, void *data), void *data)
{
	if(!path || !*path || !writer) return 1;
	char *tmp = g_strconcat(path, ".tmp-XXXXXX", NULL);
	int fd = g_mkstemp_full(tmp, O_RDWR | O_BINARY, 0666);
	if(fd < 0) {
		g_free(tmp);
		return 1;
	}
	FILE *f = fdopen(fd, "wb");
	if(!f) {
		close(fd);
		g_remove(tmp);
		g_free(tmp);
		return 1;
	}
	int failed = writer(f, data);
	if(!failed && (ferror(f) || flush_to_disk(f))) failed = 1;
	if(fclose(f)) failed = 1;
	if(!failed && replace_file(tmp, path)) failed = 1;
	if(failed) g_remove(tmp);
	g_free(tmp);
	return failed;
}

/* ---- Deleting runs and snapshots (TG-35) ----
 * The measurements of a session as an array of entries: runs
 * (saved_state) and snapshots, each snapshot with the run it was taken in
 * (run, 0 for older files without runs). */

/* The snapshots taken in run `run` (> 0) */
int session_run_snapshot_count(const struct snapshot *const *s, int n, int run)
{
	int count = 0;
	if(run <= 0) return 0;
	for(int i = 0; i < n; i++)
		if(s[i] && !s[i]->saved_state && s[i]->run == run) count++;
	return count;
}

/* What goes when entry `index` is deleted: itself and, for a run, the
 * snapshots taken in it (not those of other runs, nor those without a run).
 * deleted[] (n entries) is set to 1 for them and 0 for the others. Returns
 * how many, 0 if index is not an entry. Nothing is renumbered. */
int session_delete_marks(const struct snapshot *const *s, int n, int index, unsigned char *deleted)
{
	if(!s || !deleted || n <= 0) return 0;
	memset(deleted, 0, n);
	if(index < 0 || index >= n || !s[index]) return 0;
	deleted[index] = 1;
	int count = 1;
	const struct snapshot *target = s[index];
	if(target->saved_state && target->run > 0)
		for(int i = 0; i < n; i++)
			if(i != index && s[i] && !s[i]->saved_state && s[i]->run == target->run) {
				deleted[i] = 1;
				count++;
			}
	return count;
}

/* The number of the next run: one after the highest of the runs in the
 * session and of `used`, the highest number given in it so far, so that the
 * number of a deleted run is not given again */
int session_next_run_number(const struct snapshot *const *s, int n, int used)
{
	int max = used > 0 ? used : 0;
	for(int i = 0; i < n; i++)
		if(s[i] && s[i]->saved_state && s[i]->run > max) max = s[i]->run;
	return max + 1;
}

/* ---- Recent sessions (TG-36) ----
 * The last session files opened or saved, the newest first, kept in the
 * settings file as [recent] file1=… fileN=…. Paths are UTF-8, as the
 * session paths. */

#define RECENT_GROUP "recent"

/* The path as it is kept: absolute and without "." and ".." */
static char *recent_canonical(const char *path)
{
#if GLIB_CHECK_VERSION(2, 58, 0)
	return g_canonicalize_filename(path, NULL);
#else
	if(g_path_is_absolute(path)) return g_strdup(path);
	char *cwd = g_get_current_dir();
	char *s = g_build_filename(cwd, path, NULL);
	g_free(cwd);
	return s;
#endif
}

/* The form of a path used to tell whether two paths are the same file: the
 * kept form and, on Windows, with '\' separators and without case */
char *session_recent_key(const char *path)
{
	if(!path || !*path) return NULL;
	char *s = recent_canonical(path);
#ifdef _WIN32
	for(char *p = s; *p; p++)
		if(*p == '/') *p = '\\';
	char *folded = g_utf8_casefold(s, -1);
	g_free(s);
	s = folded;
#endif
	return s;
}

/* A new list (NULL-terminated, g_strfreev()): path first, then those of
 * list that are not the same file, at most max in all. path NULL or not
 * UTF-8 only cleans list: no empty, invalid or repeated entries. */
gchar **session_recent_add(const gchar *const *list, const char *path, int max)
{
	if(max < 1) max = 1;
	gchar **out = g_new0(gchar *, max + 1);
	gchar **keys = g_new0(gchar *, max + 1);
	int n = 0;
	if(path && *path && g_utf8_validate(path, -1, NULL)) {
		out[n] = recent_canonical(path);
		keys[n++] = session_recent_key(path);
	}
	for(int i = 0; list && list[i] && n < max; i++) {
		if(!*list[i] || !g_utf8_validate(list[i], -1, NULL)) continue;
		char *key = session_recent_key(list[i]);
		int seen = 0;
		for(int j = 0; j < n && !seen; j++)
			seen = !strcmp(keys[j], key);
		if(seen) {
			g_free(key);
			continue;
		}
		out[n] = recent_canonical(list[i]);
		keys[n++] = key;
	}
	g_strfreev(keys);
	return out;
}

/* The list in the settings, cleaned (see session_recent_add) */
gchar **session_recent_read(GKeyFile *kf, int max)
{
	gchar **raw = g_new0(gchar *, max + 1);
	int n = 0;
	for(int i = 1; kf && i <= max; i++) {
		char key[16];
		snprintf(key, sizeof(key), "file%d", i);
		gchar *s = g_key_file_get_string(kf, RECENT_GROUP, key, NULL);
		if(s) raw[n++] = s;
	}
	gchar **list = session_recent_add((const gchar *const *)raw, NULL, max);
	g_strfreev(raw);
	return list;
}

/* Replace the list in the settings (the file itself is written by the caller) */
void session_recent_write(GKeyFile *kf, const gchar *const *list)
{
	if(!kf) return;
	g_key_file_remove_group(kf, RECENT_GROUP, NULL);
	for(int i = 0; list && list[i]; i++) {
		char key[16];
		snprintf(key, sizeof(key), "file%d", i + 1);
		g_key_file_set_string(kf, RECENT_GROUP, key, list[i]);
	}
}

/* ---- Runs made from a recording (TG-07, TG-38) ---- */

#define RUN_NAME_MAX_CHARS 40 // a run named after a long file name is cut to this

/* The name of a run made from the recording at path (UTF-8): its file name
 * without the extension, cut to RUN_NAME_MAX_CHARS. NULL if nothing is
 * left; free() it. */
char *session_recording_run_name(const char *path)
{
	if(!path) return NULL;
	gchar *name = g_path_get_basename(path);
	char *dot = strrchr(name, '.');
	if(dot && dot != name) *dot = 0;
	g_strstrip(name);
	if(g_utf8_strlen(name, -1) > RUN_NAME_MAX_CHARS) {
		gchar *cut = g_utf8_substring(name, 0, RUN_NAME_MAX_CHARS - 1);
		g_free(name);
		name = g_strconcat(cut, "\xE2\x80\xA6", NULL); // …
		g_free(cut);
	}
	char *s = *name ? strdup(name) : NULL;
	g_free(name);
	return s;
}

/* The first line of the notes of such a run; g_free() it */
gchar *session_recording_note(const char *path)
{
	gchar *base = g_path_get_basename(path ? path : "");
	/* TRANSLATORS: first line of the notes of a run made from
	 * a WAV or FLAC file; %s is the file name */
	gchar *note = g_strdup_printf(_("Created from recording: %s"), base);
	g_free(base);
	return note;
}

/* ---- The state of the session, decided without widgets ---- */

int session_text_set(const char *s)
{
	return s && *s;
}

int session_has_content(const struct project_metadata *m, const char *path, int tab_count)
{
	return path || tab_count || session_text_set(m->title) ||
		session_text_set(m->project_reference) || session_text_set(m->owner) ||
		session_text_set(m->last_service_date) || session_text_set(m->notes);
}

int session_trend_changed(const struct trend *t, int saved_count, gint64 saved_start_us)
{
	if(!t) return 0;
	return t->count != saved_count || (t->count && t->start_us != saved_start_us);
}

gchar *session_window_title(const struct project_metadata *m, const char *path, int dirty)
{
	const char *title = session_text_set(m->title) ? m->title : NULL;
	gchar *file = path ? g_path_get_basename(path) : NULL;
	GString *s = g_string_new(PROGRAM_NAME " " VERSION);
	if(title || file) g_string_append(s, " \xE2\x80\x94 ");
	if(title) g_string_append(s, title);
	if(file) g_string_append_printf(s, title ? " (%s)" : "%s", file);
	if(dirty) g_string_append(s, " *");
	g_free(file);
	return g_string_free(s, FALSE);
}

int64_t session_last_run_end(const struct snapshot *const *s, int n)
{
	int64_t end = 0;
	for(int i = 0; i < n; i++)
		if(s[i] && s[i]->saved_state && s[i]->wall_time > end) end = s[i]->wall_time;
	return end;
}

int session_gap_is_long(int64_t previous_end, int64_t start)
{
	return previous_end > 0 && start - previous_end > 600;
}

char *session_note_prepend(const char *note, const char *notes)
{
	gchar *t = notes && *notes ? g_strdup_printf("%s\n%s", note, notes) : g_strdup(note);
	char *s = strdup(t);
	g_free(t);
	return s;
}
