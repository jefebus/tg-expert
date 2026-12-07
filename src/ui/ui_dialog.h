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

/* Dialogs that do not block (docs/DESIGN-GUIDE.md, phase 2). GTK 4 has no
 * gtk_dialog_run(): a dialog is shown, the program goes on, and what follows
 * the answer runs in a callback. The window keeps the dialog modal, so the
 * user still cannot do anything else meanwhile. */

#ifndef UI_DIALOG_H
#define UI_DIALOG_H

#include <gtk/gtk.h>

/**
 * @brief What to do with the answer to a dialog.
 * @param dialog The dialog, still alive, to read its widgets; NULL when it
 * was destroyed without an answer (e.g. with its parent).
 * @param response The response id (GTK_RESPONSE_...); GTK_RESPONSE_NONE when
 * @p dialog is NULL.
 * @param data The data given to tg_dialog_open().
 */
typedef void (*tg_dialog_done)(GtkWidget *dialog, int response, void *data);

/**
 * @brief Show a dialog without waiting for it. On the first response, @p done
 * is called with the dialog still alive (so it can read its widgets), then
 * the dialog is destroyed and @p free_data frees @p data. The application is
 * held while the dialog is open, so that it is not left unanswered when the
 * last window closes.
 * @param dialog A GtkDialog, not shown yet.
 * @param done Called once with the answer, or NULL.
 * @param data Passed to @p done.
 * @param free_data Frees @p data after @p done, or NULL.
 */
void tg_dialog_open(GtkWidget *dialog, tg_dialog_done done, void *data, GDestroyNotify free_data);

/**
 * @brief Called from the @p done callback of tg_dialog_open(): the dialog
 * stays open after this answer (e.g. the input was not valid) and the next
 * answer calls @p done again.
 * @param dialog The dialog given to @p done.
 */
void tg_dialog_keep_open(GtkWidget *dialog);

/**
 * @brief If set, called by tg_dialog_open() in place of showing the dialog,
 * and again each time it stays open after an answer (tg_dialog_keep_open).
 * NULL in the program; the tests of the window (tests/ui_harness.c) answer
 * the dialogs with it.
 */
extern void (*tg_dialog_opened)(GtkWidget *dialog);

/**
 * @brief Answer a dialog opened by tg_dialog_open() as its buttons do, without
 * the checks of GTK's own dialog (a file chooser checks its file first). For
 * the tests of the window.
 */
void tg_dialog_answer(GtkWidget *dialog, int response);

/**
 * @brief Show a message with a Close button, without waiting for it.
 * @param parent Window it belongs to, or NULL.
 * @param type GTK_MESSAGE_ERROR, _WARNING, _INFO...
 * @param text The message.
 * @param detail A second line, or NULL.
 */
void tg_message(GtkWindow *parent, GtkMessageType type, const char *text, const char *detail);

/**
 * @brief tg_message(), then @p done when it is closed.
 * @param parent Window it belongs to, or NULL.
 * @param type Message type.
 * @param text The message.
 * @param detail A second line, or NULL.
 * @param done Called when the message is closed, or NULL.
 * @param data Passed to @p done.
 */
void tg_message_then(GtkWindow *parent, GtkMessageType type, const char *text,
	const char *detail, tg_dialog_done done, void *data);

#endif
