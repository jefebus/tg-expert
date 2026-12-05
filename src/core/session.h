/*
    tg
    Copyright (C) 2015 Marcello Mamino
    Copyright (C) 2026 jefebus (tg-expert contributions)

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

/* session.c: file names, deleting runs and snapshots, recent sessions */

#ifndef TG_EXPERT_SESSION_H_INCLUDED
#define TG_EXPERT_SESSION_H_INCLUDED

#include <stdio.h>
#include <glib.h>

#include "computer.h"
#include "serializer.h"
#include "trend.h"

char *session_sanitize_filename_part(const char *text);
char *session_suggest_filename(const char *date, const char *name);
char *session_suggest_filename_ext(const char *date, const char *name, const char *ext);
/* session.c: deleting runs and snapshots (TG-35), on the entries of a session */
int session_run_snapshot_count(const struct snapshot *const *s, int n, int run);
int session_delete_marks(const struct snapshot *const *s, int n, int index, unsigned char *deleted);
int session_next_run_number(const struct snapshot *const *s, int n, int used);
/* session.c: recent sessions (TG-36), the newest first, in the settings */
/* session.c: runs made from a recording (TG-07, TG-38) */
char *session_recording_run_name(const char *path);
gchar *session_recording_note(const char *path);
#define RECENT_SESSIONS_MAX 4
char *session_recent_key(const char *path);
gchar **session_recent_add(const gchar *const *list, const char *path, int max);
gchar **session_recent_read(GKeyFile *kf, int max);
void session_recent_write(GKeyFile *kf, const gchar *const *list);

int session_write_file_safely(const char *path, int (*writer)(FILE *f, void *data), void *data);

/* What the window decides about the state of the session, without widgets */
/* A text is set: not NULL and not empty */
int session_text_set(const char *s);
/* The session holds something besides the live display (a file, snapshots or runs, or
 * some text of the project): then new live readings are changes too */
int session_has_content(const struct project_metadata *m, const char *path, int tab_count);
/* The live Trend has readings the session does not have as saved (or is another one) */
int session_trend_changed(const struct trend *t, int saved_count, gint64 saved_start_us);
/* "tg-expert <version> — <project> (<file>) *", * with unsaved changes. g_free(). */
gchar *session_window_title(const struct project_metadata *m, const char *path, int dirty);
/* When the last run ended (seconds since 1970 UTC), 0 if unknown */
int64_t session_last_run_end(const struct snapshot *const *s, int n);
/* A pause of more than 10 minutes between the end of a run and the start of the next */
int session_gap_is_long(int64_t previous_end, int64_t start);
/* note as the first line of notes (which may be NULL or empty); malloc()ed, for free() */
char *session_note_prepend(const char *note, const char *notes);

#endif
