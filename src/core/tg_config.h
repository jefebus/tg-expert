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

/* Compile-time constants of the program: file names, audio buffers, limits
 * of the measurement settings. Macros only, no dependencies. */

#ifndef TG_EXPERT_TG_CONFIG_H_INCLUDED
#define TG_EXPERT_TG_CONFIG_H_INCLUDED

#ifdef __CYGWIN__
#define _WIN32
#endif

#define CONFIG_FILE_NAME "tg-expert.ini"
/* The workshop's logo for the PDF report, a PNG copy next to the
 * configuration file (Settings > Report letterhead…) */
#define REPORT_LOGO_FILE_NAME "tg-expert-logo.png"
/* The icon files keep the name of the original program (icons/.../tg-timer.png) */
#define ICON_NAME "tg-timer"
/* The user manual (PDF), in share/doc/tg-expert on every platform (DOCDIR is
 * set by the build to $(docdir)). If it is not installed, the releases page
 * is opened instead. */
#ifndef DOCDIR
#define DOCDIR ""
#endif
/* Translations: PACKAGE.mo in LOCALEDIR/<language>/LC_MESSAGES (set by the
 * build to $(localedir)), or in share/locale of the installation */
#ifndef LOCALEDIR
#define LOCALEDIR ""
#endif
/* The fonts of the PDF report (Inter), in FONTDIR (set by the build to
 * $(pkgdatadir)/fonts), or in share/tg-expert/fonts of the installation */
#ifndef FONTDIR
#define FONTDIR ""
#endif
#define MANUAL_FILE_NAME "tg-expert-manual.pdf"
#define MANUAL_URL "https://github.com/jefebus/tg-expert/releases/latest"

#define FIRST_STEP 1
#define FIRST_STEP_LIGHT 0

#define NSTEPS 4
#define PA_SAMPLE_RATE 44100u
#define PA_BUFF_SIZE (PA_SAMPLE_RATE << (NSTEPS + FIRST_STEP))
/* The longest analysis step holds 2^(NSTEPS-1+FIRST_STEP) seconds of audio,
 * which must fit in the PA_BUFF_SIZE ring buffer: 88200 Hz at most. */
#define MAX_SAMPLE_RATE (PA_BUFF_SIZE >> (NSTEPS - 1 + FIRST_STEP))
#define SAMPLE_RATES {22050, 32000, 44100, 48000, 0}
#define AUDIO_SAMPLE_RATE_AUTOMATIC 0

#define OUTPUT_FONT 40
#define OUTPUT_WINDOW_HEIGHT 70

#define POSITIVE_SPAN 10
#define NEGATIVE_SPAN 25

#define EVENTS_COUNT 10000
#define EVENTS_MAX 100
#define PAPERSTRIP_WINDOW_MS \
	30.0			      // paperstrip width at 1x zoom (nearest whole division of the beat)
#define PAPERSTRIP_WINDOW_MS_CAL 10.0 // the same in calibration (of a second)
#define PAPERSTRIP_MARGIN .2
#define PAPERSTRIP_DOT_SIZE 2 // width and height of a beat dot in pixels
#define PAPERSTRIP_DIVISIONS \
	10 // vertical grid, shared by the ms and amplitude scales (25 deg each)

#define MIN_BPH 8100
#define TYP_BPH 12000
#define MAX_BPH 72000
#define DEFAULT_BPH 21600
#define MIN_LA 10     // deg
#define MAX_LA 90     // deg
#define DEFAULT_LA 52 // deg
#define MIN_CAL -1000 // 0.1 s/d
#define MAX_CAL 1000  // 0.1 s/d
#define AUDIO_DEVICE_DEFAULT -1
#define AUDIO_API_DEFAULT -1 // use PortAudio's default host API

#define PRESET_BPH {12000, 14400, 17280, 18000, 19800, 21600, 25200, 28800, 36000, 43200, 72000, 0};

#endif
