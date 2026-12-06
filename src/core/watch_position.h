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

#ifndef TG_EXPERT_WATCH_POSITION_H_INCLUDED
#define TG_EXPERT_WATCH_POSITION_H_INCLUDED

/* Watch position during a measurement (stored in snapshots and .tgj files) */
enum watch_position {
	POS_NONE = 0,
	POS_DU, // dial up
	POS_DD, // dial down
	POS_CU, // crown up
	POS_CD, // crown down
	POS_CL, // crown left
	POS_CR, // crown right
	POS_COUNT
};

/* interface.c: short code (DU, DD, ...) and translated label of a position */
/**
 * @brief Get the short code for a watch position.
 * @param pos Position from enum watch_position.
 * @return Position code.
 */
const char *watch_position_code(int pos);
/**
 * @brief Get the translated label for a watch position.
 * @param pos Position from enum watch_position.
 * @return Translated position label.
 */
const char *watch_position_label(int pos);

#endif
