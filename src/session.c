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
		if((guchar)*p < 0x20 || (guchar)*p == 0x7f || strchr("\\/:*?\"<>|", *p))
			*p = '_';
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
	char *s = safe ? g_strdup_printf("%s %s%s", date, safe, ext) :
		g_strdup_printf("%s%s", date, ext);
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
	int ok = wfrom && wto && MoveFileExW(wfrom, wto,
		MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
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
	if(!failed && (ferror(f) || flush_to_disk(f)))
		failed = 1;
	if(fclose(f))
		failed = 1;
	if(!failed && replace_file(tmp, path))
		failed = 1;
	if(failed)
		g_remove(tmp);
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
		if(s[i] && !s[i]->saved_state && s[i]->run == run)
			count++;
	return count;
}

/* What goes when entry `index` is deleted: itself and, for a run, the
 * snapshots taken in it (not those of other runs, nor those without a run).
 * deleted[] (n entries) is set to 1 for them and 0 for the others. Returns
 * how many, 0 if index is not an entry. Nothing is renumbered. */
int session_delete_marks(const struct snapshot *const *s, int n, int index,
	unsigned char *deleted)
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
		if(s[i] && s[i]->saved_state && s[i]->run > max)
			max = s[i]->run;
	return max + 1;
}
