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

/* While a run is recorded, the computer must not go to sleep: a measurement
 * of hours would stop with it. The display may still turn off.
 *
 * GTK asks the desktop (the session manager or the portal on Linux, the
 * power management on macOS). On Windows the program tells the system
 * itself, for its main thread. Apart from the rest of the interface because
 * of windows.h. */

#include "interface_internal.h"

#ifdef G_OS_WIN32
#include <windows.h>
#endif

void keep_awake(struct main_window *w, int awake)
{
	awake = !!awake;
	if(awake == w->keeping_awake) return;
	w->keeping_awake = awake;
	if(awake) {
		// The window identifies the program to the desktop, once it exists
		GtkWindow *window = w->window && gtk_widget_get_realized(w->window)
			? GTK_WINDOW(w->window)
			: NULL;
		/* TRANSLATORS: why the computer is kept from sleeping, shown by the desktop */
		w->inhibit_cookie = gtk_application_inhibit(w->app, window,
			GTK_APPLICATION_INHIBIT_SUSPEND, _("A measurement is being recorded"));
		if(!w->inhibit_cookie) debug("The desktop did not accept to keep the computer awake\n");
#ifdef G_OS_WIN32
		SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED);
#endif
	} else {
		if(w->inhibit_cookie) gtk_application_uninhibit(w->app, w->inhibit_cookie);
		w->inhibit_cookie = 0;
#ifdef G_OS_WIN32
		SetThreadExecutionState(ES_CONTINUOUS);
#endif
	}
}
