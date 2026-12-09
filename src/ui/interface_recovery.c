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

/* Automatic saving of the session. Every few minutes, while the session
 * has unsaved changes or records a run without a file, it is written to a
 * recovery file in the configuration
 * folder, beside tg-expert.ini; its own file is not touched. Saving, a new
 * session, opening one or quitting deletes the recovery file. If it is still
 * there at the next start, the program did not end normally (a crash, a power
 * cut, the system shut down), and the session is offered back.
 *
 * The program is a single instance (GtkApplication), so there is one recovery
 * file. While it waits for an answer, nothing overwrites or deletes it. */

#include "interface_internal.h"
#include <glib/gstdio.h>

#define AUTOSAVE_SECONDS 120
#define RECOVERY_FILE "tg-expert-recovery.tgj"
#define RECOVERY_INFO "tg-expert-recovery.ini" // the session's own file and when
#define RECOVERY_GROUP "recovery"

static gchar *recovery_path(const char *name)
{
	return g_build_filename(g_get_user_config_dir(), name, NULL);
}

static void recovery_delete(void)
{
	gchar *file = recovery_path(RECOVERY_FILE);
	gchar *info = recovery_path(RECOVERY_INFO);
	if(g_file_test(file, G_FILE_TEST_EXISTS)) debug("Recovery file deleted\n");
	g_remove(file);
	g_remove(info);
	g_free(file);
	g_free(info);
}

static int recovery_exists(void)
{
	gchar *file = recovery_path(RECOVERY_FILE);
	int exists = g_file_test(file, G_FILE_TEST_IS_REGULAR);
	g_free(file);
	return exists;
}

void session_recovery_init(struct main_window *w)
{
	w->recovery_pending = recovery_exists();
}

void session_recovery_forget(struct main_window *w)
{
	if(!w->recovery_pending) recovery_delete();
}

/* Beside the recovery file: the session's own file, if any, and when */
static void recovery_info_write(struct main_window *w)
{
	GKeyFile *k = g_key_file_new();
	if(w->session_path) g_key_file_set_string(k, RECOVERY_GROUP, "session", w->session_path);
	GDateTime *now = g_date_time_new_now_local();
	gchar *when = g_date_time_format(now, "%Y-%m-%d %H:%M");
	g_key_file_set_string(k, RECOVERY_GROUP, "saved", when);
	gchar *info = recovery_path(RECOVERY_INFO);
	if(!g_key_file_save_to_file(k, info, NULL)) debug("Recovery information not written\n");
	g_free(info);
	g_free(when);
	g_date_time_unref(now);
	g_key_file_free(k);
}

/* What recovery_info_write() wrote, or NULL; g_free() both */
static void recovery_info_read(gchar **session_file, gchar **when)
{
	GKeyFile *k = g_key_file_new();
	gchar *info = recovery_path(RECOVERY_INFO);
	*session_file = NULL;
	*when = NULL;
	if(g_key_file_load_from_file(k, info, G_KEY_FILE_NONE, NULL)) {
		*session_file = g_key_file_get_string(k, RECOVERY_GROUP, "session", NULL);
		*when = g_key_file_get_string(k, RECOVERY_GROUP, "saved", NULL);
	}
	g_free(info);
	g_key_file_free(k);
}

/* Unsaved changes, or a run being recorded in a session that has no file
 * yet: its Trend is not a change of the session (nothing asks to save it),
 * but hours of it can be lost */
static int worth_saving(struct main_window *w)
{
	const struct trend *t = w->active_panel ? w->active_panel->trend : NULL;
	return session_is_modified(w) || (w->recording && !w->session_path && t && t->count > 0);
}

int session_autosave(struct main_window *w)
{
	if(w->zombie || w->recovery_pending || !worth_saving(w)) return 0;
	g_mkdir_with_parents(g_get_user_config_dir(), 0700);
	gchar *file = recovery_path(RECOVERY_FILE);
	int written = !session_write(w, file);
	if(written)
		recovery_info_write(w);
	else
		debug("The session could not be saved to %s\n", file);
	g_free(file);
	return written;
}

static gboolean autosave_timer(gpointer w)
{
	session_autosave(w);
	return G_SOURCE_CONTINUE;
}

static gboolean offer_later(gpointer w)
{
	session_recovery_offer(w);
	return G_SOURCE_REMOVE;
}

void session_recovery_start(struct main_window *w)
{
	w->autosave_timeout = g_timeout_add_seconds_full(
		G_PRIORITY_LOW, AUTOSAVE_SECONDS, autosave_timer, w, NULL);
	// After a session given on the command line, if any, is open
	if(w->recovery_pending) g_idle_add(offer_later, w);
}

void session_recovery_stop(struct main_window *w)
{
	if(w->autosave_timeout) {
		g_source_remove(w->autosave_timeout);
		w->autosave_timeout = 0;
	}
}

/* The current session is answered (saved or discarded): the recovered one
 * replaces it, with the file it had, and its changes still unsaved */
static void recover_after_discard(struct main_window *w, int ok, void *data)
{
	UNUSED(data);
	if(!ok) { // the current session is kept for now: the question comes back
		session_recovery_offer(w);
		return;
	}
	gchar *file = recovery_path(RECOVERY_FILE);
	gchar *session_file, *when;
	recovery_info_read(&session_file, &when);
	int loaded = session_load(w, file, session_file);
	w->recovery_pending = 0;
	if(loaded) {
		session_mark_changed(w);
		session_autosave(w); // the recovery file holds the session as it is now
	} else
		recovery_delete(); // it cannot be read: it would be offered at every start
	g_free(session_file);
	g_free(when);
	g_free(file);
}

static void recovery_answered(GtkWidget *dialog, int response, void *data)
{
	UNUSED(dialog);
	struct main_window *w = data;
	if(w->zombie) return;
	if(response == GTK_RESPONSE_ACCEPT) {
		session_confirm_discard(w, recover_after_discard, NULL, NULL);
	} else if(response == GTK_RESPONSE_REJECT) {
		w->recovery_pending = 0;
		recovery_delete();
	}
	// Closed without an answer: kept, and offered again at the next start
}

void session_recovery_offer(struct main_window *w)
{
	if(w->zombie || !w->recovery_pending) return;
	if(!recovery_exists()) { // deleted meanwhile, by another program
		w->recovery_pending = 0;
		return;
	}
	gchar *session_file, *when;
	recovery_info_read(&session_file, &when);
	gchar *name = session_file ? g_filename_display_basename(session_file) : NULL;
	gchar *text = when
		? g_strdup_printf(_("tg-expert did not close normally. The session had unsaved changes, saved automatically at %s."), when)
		: g_strdup(_("tg-expert did not close normally. The session had unsaved changes, saved automatically."));
	gchar *detail = name
		? g_strdup_printf(_("Recover it to go on from there: it keeps its file, %s, and its changes stay unsaved until you save them. Delete discards those changes."), name)
		: g_strdup(_("Recover it to go on from there: it had not been saved to a file yet, and its changes stay unsaved until you save them. Delete discards those changes."));
	GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(w->window),
		GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_QUESTION,
		GTK_BUTTONS_NONE, "%s", text);
	gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d), "%s", detail);
	gtk_dialog_add_buttons(GTK_DIALOG(d), _("_Delete"), GTK_RESPONSE_REJECT, _("_Recover"),
		GTK_RESPONSE_ACCEPT, NULL);
	gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_ACCEPT);
	tg_mark_response(d, GTK_RESPONSE_REJECT, TG_CLASS_DESTRUCTIVE);
	tg_mark_response(d, GTK_RESPONSE_ACCEPT, TG_CLASS_SUGGESTED);
	tg_dialog_open(d, recovery_answered, w, NULL);
	g_free(text);
	g_free(detail);
	g_free(name);
	g_free(session_file);
	g_free(when);
}
