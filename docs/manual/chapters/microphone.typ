#import "../lib.typ": *

= The microphone <microphone>

Most bad readings come from the audio setup, not from the program: a weak or
noisy microphone, a microphone too far from the watch, or room noise.

== Which microphone

Better choices:

- a contact microphone or piezo pickup;
- an earbud or headset microphone pressed against the case;
- a decent USB microphone placed against the watch.

Usually worse:

- the built-in microphone of a laptop;
- a desk microphone at a distance;
- microphones with noise cancellation or automatic gain enabled.

A simple earbud microphone held against the case often works better than an
expensive microphone a few centimeters away.

== Placement

- Put the microphone in contact with the case, the caseback or the movement
  holder.
- Keep the watch and microphone still. A small holder or a clamp helps.
- If the signal is weak, try other spots on the case. Small changes in
  position can make a large difference.
- When measuring positions (see @measuring), check the signal again after
  turning the watch.

#shot("microphone-setup.jpg", [A piezo microphone housed in a case for
watch measurement with USB interface.], width: 60%, shared: true)

== Gain

Raise the gain until the beats are clearly visible in the waveform panels
and the peaks of the ticks are between −18 and −12 dBFS on the input level
meter, well above the noise. Too much gain amplifies room noise and can clip
the beats. #ui[Adjust] in the audio settings sets the level of the system for
you (see @audio-setup); the gain of a preamplifier is still yours to set.

Turn off audio "enhancements" in the operating system: noise suppression,
automatic gain control and echo cancellation change the signal and disturb
the measurement.

== Live listening <live-listening>

Choose #ui[Listen LIVE] to hear the current microphone input through the
selected output. Use headphones: speakers can feed back into the microphone,
and tg-expert cannot detect which of them is connected. You always hear the
current input, even while a run or snapshot tab is selected.

Choose the output device and the listening volume in the audio settings. The
volume is deliberately limited, and it does not change the gain or the signal
used for measurement. If the output device disappears, listening stops: choose
another one and press #ui[Listen LIVE] again.

Listening helps you to:

- hear how loud the beats are compared with the room noise;
- compare different spots on the case and different contact pressures;
- notice knocks or a rubbing cable.

== Noise

- Work in a quiet room. Switch off fans, speakers and noisy devices nearby.
- Don't touch the desk or the cables while measuring.
- A soft pad under the holder isolates the watch from desk vibrations.
- Leave Light mode off unless the computer is too slow: it skips noise
  suppression (see @modes).
