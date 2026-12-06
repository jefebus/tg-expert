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

/* Debug output and small helpers with no dependencies. */

#ifndef TG_EXPERT_DEBUG_H_INCLUDED
#define TG_EXPERT_DEBUG_H_INCLUDED

/* Report an error (printf format). The core only formats it; the program
 * decides what to do with it by registering a handler (error.c). Without
 * one, the message goes to stderr. */
/**
 * @brief Report a formatted error through the registered handler or stderr.
 * @param format printf-style format string.
 * @param ... Values referenced by format.
 */
void error(char *format, ...);
/**
 * @brief Register the destination for formatted error messages.
 * @param handler Message handler, or NULL to use stderr.
 */
void error_set_handler(void (*handler)(const char *message));

#ifdef DEBUG
#define debug(...) print_debug(__VA_ARGS__)
#else
#define debug(...) \
	{          \
	}
#endif

#define UNUSED(X) (void)(X)

#ifdef DEBUG
extern int testing;
#endif

/**
 * @brief Print a formatted debug message.
 * @param format printf-style format string.
 * @param ... Values referenced by format.
 */
void print_debug(char *format, ...);

#endif
