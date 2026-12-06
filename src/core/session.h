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

/**
 * @brief Make text safe for use as a filename component.
 * @param text UTF-8 text, or NULL.
 * @return Allocated component, or NULL if unusable; free with g_free().
 */
char *session_sanitize_filename_part(const char *text);
/**
 * @brief Suggest a TGJ filename from a date and name.
 * @param date Date in YYYY-MM-DD form.
 * @param name Optional name to sanitize.
 * @return Allocated filename; free with g_free().
 */
char *session_suggest_filename(const char *date, const char *name);
/**
 * @brief Suggest a filename with the given extension.
 * @param date Date in YYYY-MM-DD form.
 * @param name Optional name to sanitize.
 * @param ext Extension including its leading dot.
 * @return Allocated filename; free with g_free().
 */
char *session_suggest_filename_ext(const char *date, const char *name, const char *ext);
/* session.c: deleting runs and snapshots (TG-35), on the entries of a session */
/**
 * @brief Count snapshots belonging to a run.
 * @param s Session entries.
 * @param n Number of entries.
 * @param run Run number.
 * @return Number of snapshots.
 */
int session_run_snapshot_count(const struct snapshot *const *s, int n, int run);
/**
 * @brief Mark an entry and, for a run, its snapshots for deletion.
 * @param s Session entries.
 * @param n Number of entries and deletion flags.
 * @param index Index of the entry to delete.
 * @param deleted Receives one flag per entry.
 * @return Number marked, or zero for an invalid entry.
 */
int session_delete_marks(const struct snapshot *const *s, int n, int index, unsigned char *deleted);
/**
 * @brief Find a run number that has not already been used.
 * @param s Session entries.
 * @param n Number of entries.
 * @param used Highest previously assigned run number.
 * @return Next run number.
 */
int session_next_run_number(const struct snapshot *const *s, int n, int used);
/* session.c: recent sessions (TG-36), the newest first, in the settings */
/* session.c: runs made from a recording (TG-07, TG-38) */
/**
 * @brief Derive a run name from a recording filename.
 * @param path Recording path.
 * @return Allocated name, or NULL if none; free with free().
 */
char *session_recording_run_name(const char *path);
/**
 * @brief Create the recording provenance line for run notes.
 * @param path Recording path.
 * @return Allocated note; free with g_free().
 */
gchar *session_recording_note(const char *path);
#define RECENT_SESSIONS_MAX 4
/**
 * @brief Make a canonical comparison key for a recent session path.
 * @param path Session path.
 * @return Allocated key, or NULL for an empty path; free with g_free().
 */
char *session_recent_key(const char *path);
/**
 * @brief Add a path to a cleaned, deduplicated recent-session list.
 * @param list Existing NULL-terminated list, or NULL.
 * @param path New path, or NULL to clean the list without adding one.
 * @param max Maximum number of entries.
 * @return New NULL-terminated list; free with g_strfreev().
 */
gchar **session_recent_add(const gchar *const *list, const char *path, int max);
/**
 * @brief Read and clean the recent-session list from settings.
 * @param kf Settings file.
 * @param max Maximum number of entries to read.
 * @return New NULL-terminated list; free with g_strfreev().
 */
gchar **session_recent_read(GKeyFile *kf, int max);
/**
 * @brief Replace the recent-session list in settings.
 * @param kf Settings to update.
 * @param list NULL-terminated list of paths.
 */
void session_recent_write(GKeyFile *kf, const gchar *const *list);

/**
 * @brief Write a file through a temporary sibling before replacing its destination.
 * @param path UTF-8 destination path.
 * @param writer Callback that writes to the stream and returns zero on success.
 * @param data User data passed to writer.
 * @return Zero on success, nonzero on failure; an existing destination is preserved.
 */
int session_write_file_safely(const char *path, int (*writer)(FILE *f, void *data), void *data);

/* What the window decides about the state of the session, without widgets */
/* A text is set: not NULL and not empty */
/**
 * @brief Check whether text is set.
 * @param s Text, possibly NULL.
 * @return Nonzero if not NULL and not empty.
 */
int session_text_set(const char *s);
/* The session holds something besides the live display (a file, snapshots or runs, or
 * some text of the project): then new live readings are changes too */
/**
 * @brief Check whether the session holds content beyond the live display.
 * @param m Project metadata.
 * @param path Session path, or NULL.
 * @param tab_count Number of saved measurement tabs.
 * @return Nonzero if the session has content.
 */
int session_has_content(const struct project_metadata *m, const char *path, int tab_count);
/* The live Trend has readings the session does not have as saved (or is another one) */
/**
 * @brief Check whether the live Trend differs from the saved one.
 * @param t Live Trend.
 * @param saved_count Number of readings when saved.
 * @param saved_start_us Start time when saved, in audio-clock microseconds.
 * @return Nonzero if the Trend changed.
 */
int session_trend_changed(const struct trend *t, int saved_count, gint64 saved_start_us);
/* "tg-expert <version> — <project> (<file>) *", * with unsaved changes. g_free(). */
/**
 * @brief Make the session window title.
 * @param m Project metadata.
 * @param path Session path, or NULL.
 * @param dirty Nonzero if the session has unsaved changes.
 * @return Allocated title; free with g_free().
 */
gchar *session_window_title(const struct project_metadata *m, const char *path, int dirty);
/* When the last run ended (seconds since 1970 UTC), 0 if unknown */
/**
 * @brief Find the end time of the latest saved run.
 * @param s Session entries.
 * @param n Number of entries.
 * @return Unix time in seconds, or zero if unknown.
 */
int64_t session_last_run_end(const struct snapshot *const *s, int n);
/* A pause of more than 10 minutes between the end of a run and the start of the next */
/**
 * @brief Check whether the gap between runs exceeds ten minutes.
 * @param previous_end Previous run's end time in Unix seconds, or zero if unknown.
 * @param start Next run's start time in Unix seconds.
 * @return Nonzero for a long gap.
 */
int session_gap_is_long(int64_t previous_end, int64_t start);
/* note as the first line of notes (which may be NULL or empty); malloc()ed, for free() */
/**
 * @brief Prepend a line to existing notes.
 * @param note Line to prepend.
 * @param notes Existing notes, possibly NULL or empty.
 * @return Allocated text; free with free().
 */
char *session_note_prepend(const char *note, const char *notes);

#endif
