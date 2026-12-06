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

#ifndef TG_EXPERT_TG_ALLOC_H_INCLUDED
#define TG_EXPERT_TG_ALLOC_H_INCLUDED

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Allocation failure is fatal for the structures and buffers whose size is
 * fixed by the program: there is nothing useful to do without memory, and
 * the callers do not check. They never return NULL. What is freed with
 * free(), as before. Where the size comes from a file or from the user, use
 * malloc() and check it, so that a damaged file is refused instead of
 * aborting the program (docs/CODING-STYLE.md). */
// GCOVR_EXCL_START: cannot be reached without running out of memory
#ifdef __GNUC__
__attribute__((noreturn))
#endif
/**
 * @brief Report a fatal allocation failure and abort.
 * @param size Requested size in bytes.
 */
static inline void tg_out_of_memory(size_t size)
{
	fprintf(stderr, "tg-expert: out of memory (%lu bytes)\n", (unsigned long)size);
	abort();
}
// GCOVR_EXCL_STOP

/**
 * @brief Allocate fixed-size program storage or abort on failure.
 * @param size Requested size in bytes.
 * @return Non-NULL storage; release with free().
 */
static inline void *tg_malloc(size_t size)
{
	void *p = malloc(size ? size : 1);
	if(!p) tg_out_of_memory(size);
	return p;
}

/**
 * @brief Allocate zeroed fixed-size program storage or abort on failure.
 * @param count Number of elements.
 * @param size Size of each element in bytes.
 * @return Non-NULL storage; release with free().
 */
static inline void *tg_calloc(size_t count, size_t size)
{
	void *p = calloc(count ? count : 1, size ? size : 1);
	if(!p) tg_out_of_memory(count * size);
	return p;
}

/**
 * @brief Duplicate a string or abort on allocation failure.
 * @param s NUL-terminated string.
 * @return Owned copy; release with free().
 */
static inline char *tg_strdup(const char *s)
{
	size_t n = strlen(s) + 1;
	return memcpy(tg_malloc(n), s, n);
}

#endif
