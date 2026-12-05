/*
    tg
    Copyright (C) 2015 Marcello Mamino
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

/* The debug messages of the analysis, on stderr (tg-expert-dbg and
 * tg-expert-cli-dbg). The release builds do not call them: debug() is empty. */

#include <stdarg.h>
#include <stdio.h>

#include "debug.h"

#ifdef DEBUG
/* The program runs its built-in tests ("tg-expert-dbg test"): no dialogs */
int testing = 0;
#endif

void print_debug(char *format, ...)
{
	va_list args;
	va_start(args, format);
	vfprintf(stderr, format, args);
	va_end(args);
}
