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

#endif
