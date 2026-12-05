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

/* serializer.c: the .tgj session files and the CSV export */

#ifndef TG_EXPERT_SERIALIZER_H_INCLUDED
#define TG_EXPERT_SERIALIZER_H_INCLUDED

#include <stdio.h>
#include <stddef.h>
#include <stdint.h>

#include "computer.h"
#include "trend.h"

/* Project metadata stored in .tgj files (the "project-metadata" block inside "data").
 * All strings are UTF-8, owned by the structure, and NULL or "" mean "not set".
 * The watch label is a copy: it never refers to an entry of the INI file.
 * Functions in serializer.c. */
#define PROJECT_FIELD_MAX 256	// bytes, title, reference, label, owner and date
#define PROJECT_NOTES_MAX 65536 // bytes, general notes and snapshot notes
#define PROJECT_SCHEMA_VERSION 1

struct project_metadata {
	char *title;
	char *project_reference;
	char *watch_label;
	char *owner;
	char *last_service_date; // "", "YYYY", "YYYY-MM" or "YYYY-MM-DD"
	char *notes;
};

void project_metadata_init(struct project_metadata *m);
void project_metadata_free(struct project_metadata *m); // leaves it empty
int project_metadata_copy(struct project_metadata *dst, const struct project_metadata *src);
int project_metadata_is_empty(const struct project_metadata *m);
int project_date_valid(const char *date);		    // NULL and "" are valid (not set)
int project_text_valid(const char *text, size_t max_bytes); // UTF-8 and length

/* trends[i] is the long-term trend of snapshot i, NULL if it has none.
 * meta may be NULL: nothing is written (write_file) or read (read_file) of the project.
 * read_file fills *meta with the stored metadata, or leaves it empty if the file has none.
 * Fails if a stored value is invalid (too long, not UTF-8, duplicated, bad date). */
int write_file(FILE *f, struct snapshot **s, char **names, struct trend **trends, uint64_t cnt,
	const struct project_metadata *meta);
int write_trend_csv(FILE *f, const struct trend *t, char separator, char decimal);
int read_file(FILE *f, struct snapshot ***s, char ***names, struct trend ***trends, uint64_t *cnt,
	struct project_metadata *meta);

#endif
