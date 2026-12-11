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

/* Umbrella header: the system headers every file uses and one header per
 * module (docs/quality/PLAN.md, Phase 3). New code includes the module
 * headers it needs; this one stays until every .c has been migrated. */

#ifndef TG_EXPERT_TG_H_INCLUDED
#define TG_EXPERT_TG_H_INCLUDED

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <stdbool.h>
#include <complex.h>
#include <fftw3.h>
#include <stdarg.h>
#include <gtk/gtk.h>
#include <glib/gi18n.h> // _() translates a string, N_() marks one for later translation
#include <locale.h>
#include <pthread.h>

/* No dependencies */
#include "tg_config.h"
#include "debug.h"
#include "format.h"
#include "tg_alloc.h"

/* Core: analysis, measurement data, no widgets */
#include "algo.h"
#include "audio_clock.h"
#include "audio_file.h"
#include "audio.h"
#include "watch_position.h"
#include "computer.h"
#include "trend.h"
#include "measurement.h"
#include "positional.h"
#include "guided.h"
#include "reserve.h"
#include "compare.h"
#include "input_level.h"
#include "serializer.h"
#include "session.h"

/* Drawing, from the data alone */
#include "render.h"
#include "correlations.h"
#include "trend_render.h"
#include "waveform_render.h"
#include "paperstrip_render.h"

/* Interface */
#include "output_panel.h"
#include "interface.h"
#include "config_file.h"
#include "algorithm_settings.h"
#include "audio_settings.h"
#include "notes_panel.h"
#include "positional_dialog.h"
#include "guided_dialog.h"
#include "reserve_dialog.h"
#include "compare_dialog.h"
#include "report.h"
#include "report_dialog.h"
#include "report_settings.h"
#include "ui_gtk.h"
#include "ui_style.h"
#include "ui_dialog.h"

#endif // TG_EXPERT_TG_H_INCLUDED
