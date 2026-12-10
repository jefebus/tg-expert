/*
    tg-expert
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

/* The level of the audio input in the operating system (see input_volume.h):
 * the backend in use and the device open in it */

#include <ctype.h>
#include <stddef.h>
#include <string.h>

#include "input_volume.h"

#define MIN_PREFIX 24 // a shorter common start says little: "Microphone (" begins many names

int input_volume_name_matches(const char *portaudio_name, const char *system_name)
{
	if(!portaudio_name || !system_name || !*portaudio_name || !*system_name) return 0;
	size_t i = 0;
	while(portaudio_name[i] && system_name[i] &&
		tolower((unsigned char)portaudio_name[i]) == tolower((unsigned char)system_name[i]))
		i++;
	if(!portaudio_name[i] && !system_name[i]) return 1; // the same
	// One ends where they still agree: it is the start of the other
	return (!portaudio_name[i] || !system_name[i]) && i >= MIN_PREFIX;
}

#if !defined(_WIN32) && !defined(__APPLE__) && !defined(HAVE_PULSE)
/* No way to reach the volume of the input on this system */
const struct input_volume_backend *input_volume_os_backend(void)
{
	return NULL;
}
#endif

static const struct input_volume_backend *chosen;
static int chosen_set;
static int open_ok;

static const struct input_volume_backend *backend(void)
{
	return chosen_set ? chosen : input_volume_os_backend();
}

void input_volume_use_backend(const struct input_volume_backend *b)
{
	input_volume_close();
	chosen = b;
	chosen_set = b != NULL;
}

int input_volume_open(const char *device_name, int is_default)
{
	input_volume_close();
	const struct input_volume_backend *b = backend();
	if(!b) return 1;
	open_ok = !b->open(device_name, is_default);
	double v;
	// A device with no volume to read is no use
	if(open_ok && b->get(&v)) input_volume_close();
	return !open_ok;
}

int input_volume_available(void)
{
	return open_ok;
}

const char *input_volume_backend_name(void)
{
	const struct input_volume_backend *b = backend();
	return b ? b->name : NULL;
}

int input_volume_get(double *volume)
{
	return open_ok ? backend()->get(volume) : 1;
}

int input_volume_set(double volume)
{
	if(!open_ok) return 1;
	if(!(volume >= 0)) volume = 0; // also NaN
	if(volume > 1) volume = 1;
	return backend()->set(volume);
}

void input_volume_close(void)
{
	if(open_ok) backend()->close();
	open_ok = 0;
}
