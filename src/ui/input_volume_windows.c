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

/* The level of the input on Windows: the master volume of the capture endpoint,
 * the "Volume" of the microphone in the sound settings (see input_volume.h).
 * The endpoint is found among the active capture endpoints by its friendly name;
 * PortAudio's default input is the system's default capture endpoint. */

#ifdef _WIN32

#define COBJMACROS
#include <initguid.h>
#include <windows.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <functiondiscoverykeys_devpkey.h>
#include <stdlib.h>

#include "input_volume.h"

static IAudioEndpointVolume *endpoint_volume;
static int com_started;

/* The friendly name of an endpoint, in UTF-8, to free(); NULL if it has none */
static char *friendly_name(IMMDevice *device)
{
	IPropertyStore *store = NULL;
	char *name = NULL;
	if(FAILED(IMMDevice_OpenPropertyStore(device, STGM_READ, &store))) return NULL;
	PROPVARIANT v;
	PropVariantInit(&v);
	if(SUCCEEDED(IPropertyStore_GetValue(store, &PKEY_Device_FriendlyName, &v)) &&
		v.vt == VT_LPWSTR) {
		int n = WideCharToMultiByte(CP_UTF8, 0, v.pwszVal, -1, NULL, 0, NULL, NULL);
		if(n > 0 && (name = malloc(n)))
			WideCharToMultiByte(CP_UTF8, 0, v.pwszVal, -1, name, n, NULL, NULL);
	}
	PropVariantClear(&v);
	IPropertyStore_Release(store);
	return name;
}

/* The active capture endpoint of that name, or NULL */
static IMMDevice *find_endpoint(IMMDeviceEnumerator *e, const char *device_name)
{
	IMMDeviceCollection *all = NULL;
	IMMDevice *found = NULL;
	UINT count = 0;
	if(FAILED(IMMDeviceEnumerator_EnumAudioEndpoints(e, eCapture, DEVICE_STATE_ACTIVE, &all)))
		return NULL;
	IMMDeviceCollection_GetCount(all, &count);
	for(UINT i = 0; i < count && !found; i++) {
		IMMDevice *d = NULL;
		if(FAILED(IMMDeviceCollection_Item(all, i, &d))) continue;
		char *name = friendly_name(d);
		if(input_volume_name_matches(device_name, name))
			found = d;
		else
			IMMDevice_Release(d);
		free(name);
	}
	IMMDeviceCollection_Release(all);
	return found;
}

static void win_close(void)
{
	if(endpoint_volume) IAudioEndpointVolume_Release(endpoint_volume);
	endpoint_volume = NULL;
	if(com_started) CoUninitialize();
	com_started = 0;
}

static int win_open(const char *device_name, int is_default)
{
	// S_FALSE: COM was already started on this thread, and is to be closed as well
	HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
	com_started = SUCCEEDED(hr);
	IMMDeviceEnumerator *e = NULL;
	if(FAILED(CoCreateInstance(&CLSID_MMDeviceEnumerator, NULL, CLSCTX_ALL,
		   &IID_IMMDeviceEnumerator, (void **)&e))) {
		win_close();
		return 1;
	}
	IMMDevice *device = NULL;
	if(device_name) device = find_endpoint(e, device_name);
	if(!device && is_default) IMMDeviceEnumerator_GetDefaultAudioEndpoint(e, eCapture, eConsole, &device);
	IMMDeviceEnumerator_Release(e);
	if(!device) {
		win_close();
		return 1;
	}
	hr = IMMDevice_Activate(
		device, &IID_IAudioEndpointVolume, CLSCTX_ALL, NULL, (void **)&endpoint_volume);
	IMMDevice_Release(device);
	if(FAILED(hr)) {
		endpoint_volume = NULL;
		win_close();
		return 1;
	}
	return 0;
}

static int win_get(double *volume)
{
	float v;
	if(!endpoint_volume || FAILED(IAudioEndpointVolume_GetMasterVolumeLevelScalar(endpoint_volume, &v)))
		return 1;
	*volume = v;
	return 0;
}

static int win_set(double volume)
{
	return !endpoint_volume ||
		FAILED(IAudioEndpointVolume_SetMasterVolumeLevelScalar(endpoint_volume, (float)volume, NULL));
}

static const struct input_volume_backend windows_backend = {
	.name = "Windows",
	.open = win_open,
	.get = win_get,
	.set = win_set,
	.close = win_close,
};

const struct input_volume_backend *input_volume_os_backend(void)
{
	return &windows_backend;
}

#endif
