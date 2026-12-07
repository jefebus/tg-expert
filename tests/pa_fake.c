/* A fake PortAudio, see pa_fake.h */
#include <string.h>

#include "pa_fake.h"

struct pa_fake_state pa_fake;

static const PaHostApiInfo apis[2] = {
	{.structVersion = 1,
		.type = paALSA,
		.name = "ALSA",
		.deviceCount = 3,
		.defaultInputDevice = 0,
		.defaultOutputDevice = 1},
	{.structVersion = 1,
		.type = paJACK,
		.name = "JACK",
		.deviceCount = 1,
		.defaultInputDevice = 3,
		.defaultOutputDevice = paNoDevice},
};

static const PaDeviceInfo devices[PA_FAKE_DEVICES + 1] = {
	{.structVersion = 2,
		.name = "Fake mic",
		.hostApi = 0,
		.maxInputChannels = 2,
		.defaultLowInputLatency = 0.01,
		.defaultSampleRate = 44100},
	{.structVersion = 2,
		.name = "Fake speakers",
		.hostApi = 0,
		.maxOutputChannels = 2,
		.defaultLowOutputLatency = 0.01,
		.defaultHighOutputLatency = 0.1,
		.defaultSampleRate = 44100},
	{.structVersion = 2,
		.name = "Fake mono mic",
		.hostApi = 0,
		.maxInputChannels = 1,
		.defaultLowInputLatency = 0.01,
		.defaultSampleRate = 44100},
	{.structVersion = 2,
		.name = "Fake JACK in",
		.hostApi = 1,
		.maxInputChannels = 2,
		.defaultLowInputLatency = 0.01,
		.defaultSampleRate = 44100},
	{.structVersion = 2,
		.name = "Fake headphones",
		.hostApi = 0,
		.maxOutputChannels = 2,
		.defaultLowOutputLatency = 0.01,
		.defaultHighOutputLatency = 0.1,
		.defaultSampleRate = 44100},
};

static int device_count(void)
{
	return PA_FAKE_DEVICES + (pa_fake.extra_output ? 1 : 0);
}

void pa_fake_reset(void)
{
	memset(&pa_fake, 0, sizeof(pa_fake));
	pa_fake.rates[0] = 22050;
	pa_fake.rates[1] = 32000;
	pa_fake.rates[2] = 44100;
	pa_fake.rates[3] = 48000;
}

void pa_fake_feed(const float *samples, unsigned long frames)
{
	if(pa_fake.input && pa_fake.input->open)
		pa_fake.input->callback(
			samples, NULL, frames, NULL, 0, pa_fake.input->data);
}

void pa_fake_pull(float *out, unsigned long frames)
{
	if(pa_fake.output && pa_fake.output->open)
		pa_fake.output->callback(NULL, out, frames, NULL, 0, pa_fake.output->data);
}

PaError Pa_Initialize(void)
{
	pa_fake.init_calls++;
	if(pa_fake.init_fails) return paInternalError;
	pa_fake.initialized = 1;
	return paNoError;
}

PaError Pa_Terminate(void)
{
	pa_fake.terminate_calls++;
	pa_fake.initialized = 0;
	return paNoError;
}

const char *Pa_GetErrorText(PaError error)
{
	switch(error) {
	case paNoError: return "Success";
	case paInternalError: return "Internal PortAudio error";
	case paInvalidDevice: return "Invalid device";
	case paInvalidSampleRate: return "Invalid sample rate";
	default: return "Unknown error";
	}
}

PaHostApiIndex Pa_GetHostApiCount(void)
{
	return pa_fake.initialized ? 2 : paNotInitialized;
}

PaHostApiIndex Pa_GetDefaultHostApi(void)
{
	return pa_fake.initialized ? 0 : paNotInitialized;
}

const PaHostApiInfo *Pa_GetHostApiInfo(PaHostApiIndex index)
{
	static PaHostApiInfo named[2];
	if(!pa_fake.initialized || index < 0 || index >= 2) return NULL;
	if(!pa_fake.api_names[index]) return &apis[index];
	named[index] = apis[index];
	named[index].name = pa_fake.api_names[index];
	return &named[index];
}

PaHostApiIndex Pa_HostApiTypeIdToHostApiIndex(PaHostApiTypeId type)
{
	if(!pa_fake.initialized) return paNotInitialized;
	for(int i = 0; i < 2; i++)
		if(apis[i].type == type) return i;
	return paHostApiNotFound;
}

PaDeviceIndex Pa_GetDeviceCount(void)
{
	return pa_fake.initialized ? device_count() : paNotInitialized;
}

const PaDeviceInfo *Pa_GetDeviceInfo(PaDeviceIndex index)
{
	static PaDeviceInfo named[PA_FAKE_DEVICES + 1];
	if(!pa_fake.initialized || index < 0 || index >= device_count()) return NULL;
	if(!pa_fake.device_names[index]) return &devices[index];
	named[index] = devices[index];
	named[index].name = pa_fake.device_names[index];
	return &named[index];
}

PaError Pa_IsFormatSupported(const PaStreamParameters *input, const PaStreamParameters *output,
	double sampleRate)
{
	(void)input;
	(void)output;
	for(int i = 0; pa_fake.rates[i]; i++)
		if(pa_fake.rates[i] == (int)sampleRate) return paFormatIsSupported;
	return paInvalidSampleRate;
}

PaError Pa_OpenStream(PaStream **stream, const PaStreamParameters *input,
	const PaStreamParameters *output, double sampleRate, unsigned long framesPerBuffer,
	PaStreamFlags flags, PaStreamCallback *callback, void *userData)
{
	(void)framesPerBuffer;
	(void)flags;
	*stream = NULL;
	if(pa_fake.open_failures > 0) {
		pa_fake.open_failures--;
		return paInvalidDevice;
	}
	const PaStreamParameters *p = input ? input : output;
	struct pa_fake_stream *s = &pa_fake.streams[pa_fake.opened++ % PA_FAKE_STREAMS];
	*s = (struct pa_fake_stream){.open = 1,
		.is_input = input != NULL,
		.device = p->device,
		.channels = p->channelCount,
		.rate = sampleRate,
		.callback = callback,
		.data = userData};
	if(input)
		pa_fake.input = s;
	else
		pa_fake.output = s;
	*stream = s;
	return paNoError;
}

PaError Pa_CloseStream(PaStream *stream)
{
	struct pa_fake_stream *s = stream;
	s->open = 0;
	s->active = 0;
	return paNoError;
}

PaError Pa_StartStream(PaStream *stream)
{
	struct pa_fake_stream *s = stream;
	s->active = 1;
	return paNoError;
}

PaError Pa_StopStream(PaStream *stream)
{
	struct pa_fake_stream *s = stream;
	s->active = 0;
	return paNoError;
}

PaError Pa_IsStreamActive(PaStream *stream)
{
	struct pa_fake_stream *s = stream;
	return s->active;
}

const PaStreamInfo *Pa_GetStreamInfo(PaStream *stream)
{
	static PaStreamInfo info;
	struct pa_fake_stream *s = stream;
	info = (PaStreamInfo){.structVersion = 1, .sampleRate = s->rate};
	return &info;
}
