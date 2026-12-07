/* A fake PortAudio for the tests of src/core/audio.c: two audio systems (ALSA and
 * JACK) with four devices, and streams that only record how they were opened.
 * Link tests/pa_fake.c instead of PortAudio's own functions: the program
 * defines them, so the library is not used. */
#ifndef TG_EXPERT_PA_FAKE_H_INCLUDED
#define TG_EXPERT_PA_FAKE_H_INCLUDED

#include <portaudio.h>

/* Devices: 0 "Fake mic" (2 in), 1 "Fake speakers" (2 out), 2 "Fake mono mic" (1 in), all
 * of the audio system 0 (ALSA); 3 "Fake JACK in" (2 in) of the audio system 1 (JACK). With
 * pa_fake.extra_output, also 4 "Fake headphones" (2 out) of the audio system 0 */
#define PA_FAKE_DEVICES 4
#define PA_FAKE_STREAMS 16

struct pa_fake_stream {
	int open, active, is_input, device, channels;
	double rate;
	PaStreamCallback *callback;
	void *data;
};

struct pa_fake_state {
	int initialized, init_fails, init_calls, terminate_calls;
	int open_failures; // the next opens that fail
	int extra_output;  // a second output device, number 4
	int opened;	   // streams opened so far
	int rates[8];	   // the sample rates every device accepts, ended by 0
	const char *api_names[2];			// shown instead of the fake names, if set
	const char *device_names[PA_FAKE_DEVICES + 1];	// (the screenshots of the manual)
	struct pa_fake_stream streams[PA_FAKE_STREAMS];
	struct pa_fake_stream *input, *output; // the latest of each, NULL if none
};

extern struct pa_fake_state pa_fake;

/* Back to the start: not initialized, 22050, 32000, 44100 and 48000 Hz accepted */
void pa_fake_reset(void);
/* The sound card gives these frames (interleaved) to the open input stream */
void pa_fake_feed(const float *samples, unsigned long frames);
/* The sound card asks the open output stream for frames */
void pa_fake_pull(float *out, unsigned long frames);

#endif
