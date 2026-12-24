#import "../lib.typ": *

= Recordings (WAV and FLAC) <recordings>

A WAV or FLAC recording of a watch can be the audio input instead of the
microphone. It is analyzed exactly as live sound: the paperstrip, the readings,
the waveforms and the Trend work as usual, and you take runs and snapshots the
same way. Use it to:

- measure a recording made with another device;
- compare algorithm settings on the same sound;
- analyze a long recording quickly.

== Importing a recording

A recording is imported, not opened: it becomes the audio input of the current
session, which keeps its runs and snapshots. There are three ways:

- #ui[Import recording…] in the #ui[File] menu;
- #ui[Audio file…] at the end of the #ui[Input device] list of the audio
  settings;
- a `.wav` or `.flac` file on the command line: `tg-expert watch.flac`. All its
  channels are mixed and the current cal value is used.

A dialog then shows the name, sample rate and duration of the file, and asks
for:

/ Channel: for recordings with more than one channel, #ui[All channels mixed] or
  a single channel. Use a single one when only it has the microphone, or when
  the other is noisier.
/ Watch: one of the saved watches, which fills in its beat rate and lift angle.
  If you change either by hand, no watch is selected.
/ Beats per hour (bph) and Lift angle (degrees): those of the watch in the
  recording. A wrong beat rate gives no results; #ui[auto] detects it.
/ Calibration (s/d): the cal value of the sound card the recording was made
  with. It starts as the current cal value, and is used only for this
  recording: the cal value of your own input device does not change.

#shot("import-recording.png", [The dialog of an imported recording with one channel.], width: 55%)

The watch, beat rate and lift angle you choose are also set in the top bar.

The supported sample rates are 22.05, 32, 44.1 and 48 kHz. Convert recordings at
other rates with an audio editor first. WAV files can be integer PCM or
floating point, and FLAC files can have any bit depth.

== Runs from a recording

- Importing a recording starts a new run, from the start of the recording. A run
  being recorded from the previous input ends and goes to its tab.
- The times in the run, the Trend and the paperstrip are times in the recording,
  not clock times.
- The run is named after the file, without its extension and cut to 40
  characters: #ui[Run 3 take_01]. Its notes start with #ui[Created from recording:
  take_01.flac]. You can change both.
- At the end of the recording, playback stops and the run goes to its own tab,
  as with #ui[Stop]. The recording stays open, and can be played again in a new
  run.

#note[The recording is not saved in the session. The `.tgj` file keeps only the
measurements, as with the microphone.]

== The recording player

While a recording is the input, a small #ui[Recording player] window shows the
name of the file, the position in the recording and its length. You can move it
anywhere.

/ Play / Pause: plays or pauses the recording. At its end, plays it again from
  the start, in a new run.
/ ⏮: plays the recording again from its start, in a new run, with the same
  channel and cal value.
/ Max speed: analyzes the recording as fast as the computer can.
/ Close: closes the recording and goes back to the input device of the audio
  settings. Closing the window or choosing another input device does the same.

#shot("recording-player.png", [The recording player.], width: 45%)

The audio button in the top bar shows #ui[Recording: name · rate]. The #ui[cal]
field shows the cal value of the recording; changing it affects only the
recording.

== Listening and maximum speed

In real time, #ui[Listen LIVE] plays the recording through the output device.

With #ui[Max speed] the analysis is usually many times faster than real time,
and there is no listening. The Trend readings are the same as in real time, one
for every 2 s of the recording, and the same as those of `tg-expert-cli`. The
screen is also updated every 2 s of the recording, so the paperstrip and the
readings jump. How long it takes depends on the length of the recording, its
sample rate and the computer; other busy programs make it slower. Light mode is
faster, but less stable (see @modes).

To import at maximum speed from the command line, add `--max-speed`:
`tg-expert --max-speed watch.flac`. If the program is already running, the file
is imported there at the speed chosen in it, and the option has no effect.

== From the command line <cli>

`tg-expert-cli` analyzes a recording without a window or an audio device, faster
than real time, and prints a summary of the whole recording. It is installed
next to `tg-expert` (on macOS, in `tg-expert.app/Contents/MacOS`). Its text is
always in English, with a decimal point, so that scripts can read it.

```
tg-expert-cli --bph 21600 --lift-angle 52 --cal 0 take.flac
tg-expert-cli --watch "Reverso" --cal +1.5 --tgj take.tgj take.wav
```

Give either `--watch`, or `--bph` and `--lift-angle` together.

#table(columns: (30%, 70%),
  table.header([Option], [Meaning]),
  [`--watch NAME`], [A saved watch, with its beat rate and lift angle.],
  [`--bph N`], [The beat rate in bph, or `auto`.],
  [`--lift-angle N`], [The lift angle in degrees.],
  [`--cal N`], [The cal value of the sound card the recording was made with, in s/d. Default: 0.],
  [`--channel N`], [Analyze one channel, counted from 1. Default: all channels mixed.],
  [`--settling SECONDS`], [Leave out the first seconds of the recording, instead of using the settling time saved in the program. `0` keeps everything.],
  [`--tgj FILE`], [Also save a session with one run, named after the recording.],
  [`--force`], [Let `--tgj` replace an existing file.],
  [`--progress`, `-q`], [Always or never show the progress. By default it is shown when the error output is a terminal.],
  [`--diagnose`], [Also print on the error output how the analysis cycles ended, and why those with a rate had no amplitude.],
)

The algorithm parameters, the mode, the settling time and the saved watches come
from the settings file (see @settings-file), which is not changed.

=== The summary

#block(breakable: false)[
```
Recording:    take.flac
              48000 Hz, 2 channels, all mixed, 1200.0 s
Beat rate:    21600 bph
Lift angle:   52 deg
Calibration:  +0.0 s/d
Algorithm:    full, default settings
Settling:     none (tg-expert.ini)
Summarised:   4.0 s to 1198.0 s of the recording, 100% with signal

                       mean       sd      min      max
Rate (s/d)             +3.1     0.52     +2.0     +4.2
Amplitude (deg)         243      1.8      239      247
  tic (deg)             246      2.1      241      251
  toc (deg)             240      1.9      236      244
Beat error (ms)        0.05    0.012     0.03     0.08

Analysed in 21.4 s (56.1x real time)
```
]

The statistics are those of the #ui[Trend] page: average (`mean`), standard
deviation (`sd`), minimum and maximum of the readings, one every 2 s while the
signal is good.

- Readings without a steady signal, with the rate only, or within the settling
  time are left out. The amplitude is left out where it is not available.
- `Summarised` gives the part of the recording covered and how much of it had a
  good signal. The first readings come once the analysis has enough sound.
- The tic and toc rows appear when both were measured separately for most of the
  recording.
- With `--bph auto`, a beat rate that changes for more than a minute starts the
  readings over.
- A row without readings shows `no data`, not zero.

=== Exit status

#table(columns: (14%, 86%),
  table.header([Status], [Meaning]),
  [0], [The recording was analyzed, even if there were no readings.],
  [1], [Internal error.],
  [2], [Invalid options, or a watch that is not saved.],
  [3], [The recording cannot be read, or its sample rate is not supported.],
  [4], [The session file cannot be written, already exists or has nothing to save.],
)

Messages go to the error output.
