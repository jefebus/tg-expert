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

/* The level of the input on macOS: the input volume of the Core Audio device,
 * the "Input volume" of the sound settings (see input_volume.h). The device is
 * found by its name, as PortAudio takes it from Core Audio. Some devices have one
 * volume for all their channels (element 0); others one per channel, which are
 * all moved together. A device with neither has no volume to set. */

#ifdef __APPLE__

#include <CoreAudio/CoreAudio.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdlib.h>

#include "input_volume.h"

#define MAX_CHANNELS 8

static AudioObjectID device = kAudioObjectUnknown;
static UInt32 elements[MAX_CHANNELS + 1]; // the elements that have a volume
static int element_count;

static AudioObjectPropertyAddress volume_address(UInt32 element)
{
	AudioObjectPropertyAddress a = {kAudioDevicePropertyVolumeScalar,
		kAudioDevicePropertyScopeInput, element};
	return a;
}

/* Whether the device's volume of that element can be set */
static int settable(AudioObjectID id, UInt32 element)
{
	AudioObjectPropertyAddress a = volume_address(element);
	Boolean can = false;
	return AudioObjectHasProperty(id, &a) &&
		AudioObjectIsPropertySettable(id, &a, &can) == noErr && can;
}

static int has_input(AudioObjectID id)
{
	AudioObjectPropertyAddress a = {kAudioDevicePropertyStreams,
		kAudioDevicePropertyScopeInput, kAudioObjectPropertyElementMain};
	UInt32 size = 0;
	return AudioObjectGetPropertyDataSize(id, &a, 0, NULL, &size) == noErr && size > 0;
}

/* The name of a device, as PortAudio gives it */
static int device_name_matches(AudioObjectID id, const char *name)
{
	AudioObjectPropertyAddress a = {kAudioObjectPropertyName,
		kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
	CFStringRef s = NULL;
	UInt32 size = sizeof(s);
	if(AudioObjectGetPropertyData(id, &a, 0, NULL, &size, &s) != noErr || !s) return 0;
	char buffer[256];
	int ok = CFStringGetCString(s, buffer, sizeof(buffer), kCFStringEncodingUTF8) &&
		input_volume_name_matches(name, buffer);
	CFRelease(s);
	return ok;
}

static AudioObjectID default_input(void)
{
	AudioObjectPropertyAddress a = {kAudioHardwarePropertyDefaultInputDevice,
		kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
	AudioObjectID id = kAudioObjectUnknown;
	UInt32 size = sizeof(id);
	AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, NULL, &size, &id);
	return id;
}

static AudioObjectID find_device(const char *name)
{
	AudioObjectPropertyAddress a = {kAudioHardwarePropertyDevices,
		kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
	UInt32 size = 0;
	if(AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &a, 0, NULL, &size) != noErr)
		return kAudioObjectUnknown;
	AudioObjectID *ids = malloc(size ? size : 1);
	AudioObjectID found = kAudioObjectUnknown;
	if(ids && AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, NULL, &size, ids) == noErr)
		for(UInt32 i = 0; i < size / sizeof(*ids) && found == kAudioObjectUnknown; i++)
			if(has_input(ids[i]) && device_name_matches(ids[i], name)) found = ids[i];
	free(ids);
	return found;
}

static void mac_close(void)
{
	device = kAudioObjectUnknown;
	element_count = 0;
}

static int mac_open(const char *device_name, int is_default)
{
	mac_close();
	AudioObjectID id = device_name ? find_device(device_name) : kAudioObjectUnknown;
	if(id == kAudioObjectUnknown && is_default) id = default_input();
	if(id == kAudioObjectUnknown) return 1;
	// One volume for the device, or one for each channel
	if(settable(id, kAudioObjectPropertyElementMain))
		elements[element_count++] = kAudioObjectPropertyElementMain;
	else
		for(UInt32 e = 1; e <= MAX_CHANNELS; e++)
			if(settable(id, e)) elements[element_count++] = e;
	if(!element_count) return 1;
	device = id;
	return 0;
}

/* The volume of the first element: they are moved together */
static int mac_get(double *volume)
{
	if(device == kAudioObjectUnknown) return 1;
	AudioObjectPropertyAddress a = volume_address(elements[0]);
	Float32 v = 0;
	UInt32 size = sizeof(v);
	if(AudioObjectGetPropertyData(device, &a, 0, NULL, &size, &v) != noErr) return 1;
	*volume = v;
	return 0;
}

static int mac_set(double volume)
{
	if(device == kAudioObjectUnknown) return 1;
	Float32 v = (Float32)volume;
	int failed = 0;
	for(int i = 0; i < element_count; i++) {
		AudioObjectPropertyAddress a = volume_address(elements[i]);
		failed |= AudioObjectSetPropertyData(device, &a, 0, NULL, sizeof(v), &v) != noErr;
	}
	return failed;
}

static const struct input_volume_backend macos_backend = {
	.name = "Core Audio",
	.open = mac_open,
	.get = mac_get,
	.set = mac_set,
	.close = mac_close,
};

const struct input_volume_backend *input_volume_os_backend(void)
{
	return &macos_backend;
}

#endif
