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

#include <glib/gi18n.h> // _() translates a string, N_() marks one for later translation

#include "watch_position.h"

static const char *position_codes[POS_COUNT] = {NULL, "DU", "DD", "CU", "CD", "CL", "CR"};

/* Short code of a position (DU, DD, ...), NULL if not set */
const char *watch_position_code(int pos)
{
	return pos > POS_NONE && pos < POS_COUNT ? position_codes[pos] : NULL;
}

/* The position names are in a combo box and in the tab titles. The codes in
 * parentheses are the same in every language, see the comments below. */
static const char *position_labels[POS_COUNT] = {N_("(not set)"),
	/* TRANSLATORS: watch position. Translate the words, keep the code (DU) unchanged */
	N_("Dial up (DU)"),
	/* TRANSLATORS: watch position. Translate the words, keep the code (DD) unchanged */
	N_("Dial down (DD)"),
	/* TRANSLATORS: watch position. Translate the words, keep the code (CU) unchanged */
	N_("Crown up (CU)"),
	/* TRANSLATORS: watch position. Translate the words, keep the code (CD) unchanged */
	N_("Crown down (CD)"),
	/* TRANSLATORS: watch position. Translate the words, keep the code (CL) unchanged */
	N_("Crown left (CL)"),
	/* TRANSLATORS: watch position. Translate the words, keep the code (CR) unchanged */
	N_("Crown right (CR)")};

const char *watch_position_label(int pos)
{
	if(pos < POS_NONE || pos >= POS_COUNT) pos = POS_NONE;
	return _(position_labels[pos]);
}
