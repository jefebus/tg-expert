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

/* The level of the audio input in the operating system: the same as the input
 * volume of its sound settings, which PortAudio does not reach. Each system has
 * its own way, a backend:
 *   Windows: the volume of the capture endpoint (WASAPI), input_volume_windows.c;
 *   macOS: the input volume of the device (Core Audio), input_volume_macos.c;
 *   Linux: the volume of the PulseAudio or PipeWire source, input_volume_pulse.c,
 *   when the program is built with libpulse.
 * The device is found by the name PortAudio gives it, or the system's default
 * input for PortAudio's default device. When it is not found, or the device has
 * no volume, the level is not available and the audio settings say so. */

#ifndef TG_EXPERT_INPUT_VOLUME_H_INCLUDED
#define TG_EXPERT_INPUT_VOLUME_H_INCLUDED

/* How a system's input volume is reached. Each function returns 0 on success. */
struct input_volume_backend {
	const char *name; // shown in the audio settings: "Windows", "Core Audio", "PulseAudio"
	/* The device named so by PortAudio; is_default: PortAudio's default input */
	int (*open)(const char *device_name, int is_default);
	int (*get)(double *volume); // 0 to 1
	int (*set)(double volume);
	void (*close)(void);
};

/**
 * @brief Whether the name PortAudio gives a device is that of a device of the
 *        system. Case is ignored, and one may be the start of the other: Windows
 *        MME cuts names at 31 characters ("Microphone (Realtek High Defini").
 * @param portaudio_name The name in PortAudio.
 * @param system_name The name in the system.
 * @return Nonzero if they are the same device.
 */
int input_volume_name_matches(const char *portaudio_name, const char *system_name);

/**
 * @brief The backend of the system the program was built for.
 * @return It, or NULL where there is none.
 */
const struct input_volume_backend *input_volume_os_backend(void);

/**
 * @brief Use another backend: the tests, which must not move the volume of the
 *        computer they run on. NULL goes back to that of the system.
 * @param backend The backend.
 */
void input_volume_use_backend(const struct input_volume_backend *backend);

/**
 * @brief Find the input device in the system. What was open is closed first.
 * @param device_name The name PortAudio gives the device, or NULL.
 * @param is_default Nonzero for PortAudio's default input.
 * @return 0 if its volume can be read and set.
 */
int input_volume_open(const char *device_name, int is_default);

/**
 * @brief Whether a device is open.
 * @return Nonzero if so.
 */
int input_volume_available(void);

/**
 * @brief The name of the backend in use.
 * @return It, or NULL without one.
 */
const char *input_volume_backend_name(void);

/**
 * @brief The volume of the input.
 * @param volume Receives it, 0 to 1.
 * @return 0 on success.
 */
int input_volume_get(double *volume);

/**
 * @brief Set the volume of the input.
 * @param volume From 0 to 1; values outside are taken to the nearest end.
 * @return 0 on success.
 */
int input_volume_set(double volume);

/**
 * @brief Let the device go.
 */
void input_volume_close(void);

#endif
