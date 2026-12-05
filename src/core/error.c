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

/* Error reports of the core. The core only formats the message; what to do
 * with it (a dialog, a line on stderr) is the program's: it registers a
 * handler with error_set_handler(). */

#include <stdarg.h>
#include <stdio.h>
#include <glib.h>

#include "debug.h"

static void (*error_handler)(const char *message);

void error_set_handler(void (*handler)(const char *message))
{
	error_handler = handler;
}

void error(char *format, ...)
{
	va_list args;
	va_start(args, format);
	char *message = g_strdup_vprintf(format, args);
	va_end(args);

	if(error_handler)
		error_handler(message);
	else
		fprintf(stderr, "%s\n", message);
	g_free(message);
}
