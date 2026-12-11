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

/* report.c: the PDF report (TG-16). The data is a copy taken when the export
 * starts, so that the report is coherent while the measurement goes on; the
 * report is built from it alone, without GTK widgets. */

#ifndef TG_EXPERT_REPORT_H_INCLUDED
#define TG_EXPERT_REPORT_H_INCLUDED

#include <stdint.h>
#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>

#include "computer.h"
#include "render.h"
#include "serializer.h"
#include "trend.h"

struct report_measurement {
	struct snapshot *snapshot; // owned copy, NULL = not in the report
	char *title;		   // as the tab shows it (name and position)
	int negative_span;	   // ms before a beat in the waveforms
};

/* One run in the report: its Trends, optionally its final state, and the
 * snapshots chosen among those taken in it */
struct report_run {
	int number;
	char *name;			 // given by the user (owned), or NULL
	int in_progress;		 // the run being recorded when exporting
	int64_t start, end;		 // seconds since 1970 UTC, 0 = unknown
	struct trend *trend;		 // owned copy, NULL if it has none
	int show_trends;		 // statistics, graphs and correlations
	struct report_measurement state; // its final state (owned); its notes are the run's
	int show_state;
	struct report_measurement *snapshots; // in the order taken
	int snapshot_count;
	int show_pages;	     // its own pages (heading, notes and the parts above); 0 = only the first page
	int snapshots_taken; // in the session, chosen or not (summary table)
};

/* Two runs side by side on the first page (compare.c), whether they are in the
 * report or not */
struct report_comparison {
	char *before, *after;			  // their titles ("Run 1 name"), owned
	struct trend *before_trend, *after_trend; // owned copies, NULL if none
};

/* The workshop's letterhead (Settings > Report letterhead…). On every page the
 * header shows its logo and company in place of the program's; the first page
 * also has a card with all of it. Strings are owned, NULL or "" when not set. */
struct report_letterhead {
	char *company;	  // the watchmaker's company or workshop
	char *watchmaker; // the watchmaker's own name
	char *address;	  // may have several lines
	char *phone;
	char *email;
	char *tax_id;
	GdkPixbuf *logo; // owned, or NULL
};

struct report_data {
	struct project_metadata project; // copy
	int include_owner;		 // the owner is left out unless asked for
	enum render_theme_id theme;	 // RENDER_DOC_COLOR or RENDER_DOC_MONO
	char *date;			 // when it was exported, "YYYY-MM-DD HH:MM"
	double paperstrip_tick_seconds, paperstrip_window_seconds;
	int summary;		 // the table of the runs on the first page
	int notes;		 // the notes of the project on the first page
	int positional;		 // the positional evaluation of the runs on the first page
	struct report_run *runs; // in chronological order
	int run_count;
	struct report_measurement current; // the real-time tab, frozen, or no snapshot
	struct report_measurement *others; // snapshots without a run (older files)
	int other_count;
	GdkPixbuf *logo;		      // the program icon for the page header (owned), or NULL
	struct report_comparison *comparison; // owned, NULL = none
	struct report_letterhead letterhead;  // the workshop's (owned); empty = the program's header
};

#define REPORT_ERROR_WRITE 1  // the file could not be written (the previous one is kept)
#define REPORT_ERROR_NO_PDF 2 // this Cairo has no PDF backend

/**
 * @brief Release the owned copies in report data.
 * @param d Report data to clear.
 */
void report_data_free(struct report_data *d);

/**
 * @brief Whether a letterhead has anything to show (a logo or any text).
 * @param l The letterhead.
 * @return 1 if it is used in the report, 0 if it is empty.
 */
int report_letterhead_set(const struct report_letterhead *l);

/**
 * @brief Release the strings and the logo of a letterhead and empty it.
 * @param l The letterhead.
 */
void report_letterhead_clear(struct report_letterhead *l);
/* Draw the report on cr, one A4 page after another (cairo_show_page). With
 * total_pages 0 the footers say "page N of N"; returns the number of pages. */
/**
 * @brief Draw an A4 report page by page.
 * @param cr Cairo drawing context.
 * @param d Frozen report data.
 * @param total_pages Total for footers, or zero to use the current page number.
 * @return Number of pages drawn.
 */
int report_render(cairo_t *cr, const struct report_data *d, int total_pages);
/* Write the report to path safely (temporary file, then replace). 0 = written. */
/**
 * @brief Export a report to PDF without replacing an existing file on failure.
 *
 * Renders from the copied report data into a temporary file before replacing
 * the destination.
 * @param path Destination path.
 * @param d Frozen report data.
 * @return Zero on success, or a REPORT_ERROR_* code.
 */
int report_write_pdf(const char *path, const struct report_data *d);

/**
 * @brief The pages the report would have, drawn without a file.
 * @param d The report.
 * @return The number of pages.
 */
int report_count_pages(const struct report_data *d);

#endif
