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

/* The level of the input on Linux: the volume of the PulseAudio source, also
 * that of PipeWire through its PulseAudio server (see input_volume.h). PortAudio
 * reaches these through ALSA, as "pulse", "pipewire" or "default", which are the
 * default source; any other name is looked for among the descriptions of the
 * sources. Built only with libpulse (configure: HAVE_PULSE). */

#if !defined(_WIN32) && !defined(__APPLE__) && defined(HAVE_PULSE)

#include <pulse/pulseaudio.h>
#include <stdlib.h>
#include <string.h>

#include "input_volume.h"

#define DEFAULT_SOURCE "@DEFAULT_SOURCE@"

static pa_threaded_mainloop *loop;
static pa_context *context;
static char *source;		 // the name of the source in PulseAudio
static pa_cvolume source_volume; // its volume, with its channels

/* What a request waits for, filled by its callback */
struct request {
	const char *wanted; // the PortAudio name, for the list of the sources
	char *found;
	pa_cvolume volume;
	int ok, done;
};

static void context_state(pa_context *c, void *data)
{
	(void)c;
	(void)data;
	pa_threaded_mainloop_signal(loop, 0);
}

/* Wait, with the loop locked, for an operation to end */
static void wait_for(pa_operation *o)
{
	if(!o) return;
	while(pa_operation_get_state(o) == PA_OPERATION_RUNNING)
		pa_threaded_mainloop_wait(loop);
	pa_operation_unref(o);
}

static void source_info(pa_context *c, const pa_source_info *info, int eol, void *data)
{
	(void)c;
	struct request *r = data;
	if(eol) {
		pa_threaded_mainloop_signal(loop, 0);
		return;
	}
	// Monitors of the outputs are sources too, but no microphone
	if(!info || r->found || info->monitor_of_sink != PA_INVALID_INDEX) return;
	if(!r->wanted || input_volume_name_matches(r->wanted, info->description) ||
		input_volume_name_matches(r->wanted, info->name)) {
		r->found = strdup(info->name);
		r->volume = info->volume;
		r->ok = 1;
	}
}

static void success(pa_context *c, int ok, void *data)
{
	(void)c;
	struct request *r = data;
	r->ok = ok;
	pa_threaded_mainloop_signal(loop, 0);
}

static void pulse_close(void)
{
	if(context) {
		pa_threaded_mainloop_lock(loop);
		pa_context_disconnect(context);
		pa_context_unref(context);
		pa_threaded_mainloop_unlock(loop);
		context = NULL;
	}
	if(loop) {
		pa_threaded_mainloop_stop(loop);
		pa_threaded_mainloop_free(loop);
		loop = NULL;
	}
	free(source);
	source = NULL;
}

/* Connected to the server; 0 on success. The loop, if made, is left locked. */
static int connect_server(void)
{
	loop = pa_threaded_mainloop_new();
	if(!loop) return 1;
	pa_threaded_mainloop_lock(loop);
	context = pa_context_new(pa_threaded_mainloop_get_api(loop), "tg-expert");
	if(!context) return 1;
	pa_context_set_state_callback(context, context_state, NULL);
	// No server to start: without one there is nothing to set
	if(pa_context_connect(context, NULL, PA_CONTEXT_NOAUTOSPAWN, NULL) < 0 ||
		pa_threaded_mainloop_start(loop) < 0)
		return 1;
	for(;;) {
		pa_context_state_t s = pa_context_get_state(context);
		if(s == PA_CONTEXT_READY) return 0;
		if(!PA_CONTEXT_IS_GOOD(s)) return 1;
		pa_threaded_mainloop_wait(loop);
	}
}

/* The ALSA devices of PortAudio that are the server's default source */
static int is_server_default(const char *name)
{
	return !name || !strcmp(name, "default") || !strcmp(name, "pulse") ||
		!strcmp(name, "pipewire") || !strcmp(name, "sysdefault");
}

static int pulse_open(const char *device_name, int is_default)
{
	if(connect_server()) {
		if(loop) pa_threaded_mainloop_unlock(loop);
		pulse_close();
		return 1;
	}
	struct request r = {0};
	if(is_default || is_server_default(device_name)) {
		wait_for(pa_context_get_source_info_by_name(context, DEFAULT_SOURCE, source_info, &r));
	} else {
		r.wanted = device_name;
		wait_for(pa_context_get_source_info_list(context, source_info, &r));
	}
	pa_threaded_mainloop_unlock(loop);
	if(!r.ok) {
		free(r.found);
		pulse_close();
		return 1;
	}
	source = r.found;
	source_volume = r.volume;
	return 0;
}

static int pulse_get(double *volume)
{
	if(!source) return 1;
	struct request r = {0};
	pa_threaded_mainloop_lock(loop);
	wait_for(pa_context_get_source_info_by_name(context, source, source_info, &r));
	pa_threaded_mainloop_unlock(loop);
	free(r.found);
	if(!r.ok) return 1;
	source_volume = r.volume;
	*volume = (double)pa_cvolume_max(&r.volume) / PA_VOLUME_NORM;
	return 0;
}

/* All the channels to the same volume; 1.0 is the server's 100 % */
static int pulse_set(double volume)
{
	if(!source) return 1;
	pa_cvolume v = source_volume;
	pa_cvolume_set(&v, v.channels ? v.channels : 1, (pa_volume_t)(volume * PA_VOLUME_NORM));
	struct request r = {0};
	pa_threaded_mainloop_lock(loop);
	wait_for(pa_context_set_source_volume_by_name(context, source, &v, success, &r));
	pa_threaded_mainloop_unlock(loop);
	if(r.ok) source_volume = v;
	return !r.ok;
}

static const struct input_volume_backend pulse_backend = {
	.name = "PulseAudio",
	.open = pulse_open,
	.get = pulse_get,
	.set = pulse_set,
	.close = pulse_close,
};

const struct input_volume_backend *input_volume_os_backend(void)
{
	return &pulse_backend;
}

#endif
