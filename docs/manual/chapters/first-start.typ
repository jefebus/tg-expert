#import "../lib.typ": *

= Audio setup <audio-setup>

On start, tg-expert opens the default input device of the default audio
system. If no input can be opened, it shows the message #ui[No audio input
could be opened.] with a button to the audio settings.

== The audio settings dialog

Open it with #ui[Audio settings…] in the #ui[Settings] menu, or click the audio
button in the top bar, which shows the input in use.

#shot("audio-settings.png", [The audio settings dialog. The line near the
bottom shows the input in use.], width: 55%)

/ Audio system: the sound system used for recording and live listening. On
  Windows these are MME, DirectSound, WASAPI and WDM-KS. On Linux, ALSA, and
  JACK if it is running. Choosing another audio system selects its default
  input and the default rate. The output device list follows this system too.
/ Input device: the microphone or line input to record from.
/ Output device: the device used to listen live. Only devices from the selected
  audio system are listed.
/ Sample rate: the rate at which the input is recorded. Only the rates the
  device accepts are listed, out of 22.05, 32, 44.1 and 48 kHz. 44.1 kHz is
  a good default. A higher rate isn't always better, especially with a noisy
  microphone: use the lowest rate that gives a stable reading.
/ Input level: the peaks of the incoming signal in dBFS, updated while the
  dialog is open. The bar jumps up with each tick and falls back quickly. A
  mark stays at the highest peak for a moment and then descends slowly, as the
  peak needle of a meter; the figure beside the bar is that mark. #ui[CLIP] lights for
  a few seconds when a sample reaches full scale. Under it, the highest peak and
  the samples that clipped in the last 5 seconds.
/ System input level: the input volume of the microphone in the sound settings
  of the system, which this setting changes too, also for other programs.
  #ui[Adjust] moves it by itself (see below). On Linux it needs a build with
  PulseAudio, which PipeWire also serves. When the input cannot be found in the
  system, the dialog says so, and the level is set in the system's own settings.

Changes take effect at once and are used at the next start.

#note[Changing the input or the sample rate restarts the measurement and starts
the Trend over.]

The input settings can be changed only on the real-time tab, and nothing can be
changed during calibration. The dialog says so when that is the case.

== Checking the input level

Hold the watch against the microphone and watch the meter. The ticks are best
with peaks between −18 and −12 dBFS. That leaves room: the peaks of a watch move
by several dB from one position to another, are stronger at full wind, and a
knock on the stand adds to them, while clipping spoils the shape of the ticks. A
lower level costs little. The bar turns amber over −12 dBFS, where little room is
left, and red over −6 dBFS, where a louder position may clip.

- If the meter barely moves, the wrong device is selected or the level is too
  low. Raise the #ui[System input level].
- If #ui[CLIP] lights, the tops of the ticks are cut and the measurement can go
  wrong. Lower the level.
- Tapping the microphone should make the meter jump. If it doesn't, the
  program is listening to a different device.

#ui[Adjust] does it for you: with the watch ticking on the microphone, in
silence, it brings the peaks up to −12 dBFS and no higher. It always starts at 50 %,
whatever the level was, and measures the peaks for a second and a half at a time.
The level of the system is not in decibels, and each system has its own curve, so
it assumes nothing of it: each step halves the interval between the highest level
found under −12 dBFS and the lowest found over it, and it ends when the two are 2 %
apart, keeping the one under. So the same watch and microphone end at the same
level. Each step says what it measured and what it tries next; it takes six or
seven, about fifteen seconds. At the end it says how it went: done, or that the
level is at its end and the microphone should be moved closer or further.
Adjust in the position where the ticks sound loudest, so that the others stay
under it. #ui[Stop] ends it where it is. The level is
that of the input in the system, so other programs get it too.

The clock icon in the results table tells you whether the program recognizes a
beat (see @main-window).

#note(color: orange)[Calibrate the sound card before trusting the rate, and
again after changing the audio input or the sample rate (see @calibration).]
