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

/* format.c: text of values shared by the window, the report and the CLI */

#ifndef TG_EXPERT_FORMAT_H_INCLUDED
#define TG_EXPERT_FORMAT_H_INCLUDED

#include <stddef.h>

/* "m:ss", or "h:mm:ss" from one hour, of a duration in seconds (negative is 0) */
/**
 * @brief Format a duration as m:ss or h:mm:ss.
 * @param s Destination buffer.
 * @param n Size of s in bytes.
 * @param seconds Duration in seconds; negative values are treated as zero.
 */
void format_duration(char *s, size_t n, double seconds);

#endif
