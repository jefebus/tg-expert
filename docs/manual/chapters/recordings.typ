#import "../lib.typ": *

= Recordings (WAV and FLAC) <recordings>
A WAV or FLAC recording of a watch can be used as the audio input instead of the microphone. It is analysed exactly as live sound: the paper strip, the readings, the waveforms and the Trend work as usual, and runs and snapshots are taken the same way (see @runs). This is useful to measure a recording made with another device, to compare settings of the algorithm on the same sound, or to analyse a long recording quickly.

== Importing a recording
A recording is imported, not opened: it becomes the audio input of the session in use, which keeps its runs and snapshots. Sessions are opened with #ui[Open session…] (see @files).

- #ui[Import recording…] in the #ui[File] menu;
- #ui[Audio file…] at the end of the #ui[Input device] list of the audio settings;
- give a `.wav` or `.flac` file on the command line: `tg-expert watch.flac`. All its channels are mixed and the current cal is used.

After choosing the file, a dialog shows its name, sample rate and duration, and asks for:

- #ui[Channel], for recordings with more than one channel: #ui[All channels mixed], or a single channel. Use one channel when only it has the microphone, or when the other one is noisier.
- #ui[Watch]: one of the saved watches, which fills in its beat rate and lift angle. Changing either of them by hand leaves no watch selected.
- #ui[Beats per hour (bph)] and #ui[Lift angle (degrees)] of the watch in the recording, as in the measurement bar. A wrong beat rate gives no results at all; #ui[guess] detects it.
- #ui[Calibration (s/d)]: the calibration of the sound card the recording was made with, as measured in @calibration. It is filled with the current cal. It is used only while the recording is the input: the input device keeps its own, which is the one saved in the settings.

The watch, beat rate and lift angle chosen are then those of the measurement bar.

The supported sample rates are 22.05, 32, 44.1 and 48 kHz. Recordings at other rates are refused with a message; convert them first with an audio editor. WAV files may be integer PCM or floating point; FLAC files of any bit depth are accepted.

== Runs
Importing a recording starts a new run, from the start of the recording; a run being recorded from the previous input ends and goes to its tab. Times in the run, in the Trend and on the paper strip are times in the recording, not on the clock of the computer.

A run recorded from a file is named after it, without its extension and cut to 40 characters: #ui[Run 3 take_01]. Its notes start with #ui[Created from recording: take_01.flac]. Both can be changed like those of any other run.

At the end of the recording, playback stops and the run is closed into its own tab, as with #ui[Pause]. The recording stays open: it can be played again from its start, in a new run.

== The recording player
While a recording is the input, a small #ui[Recording player] window with its controls is shown over the main window. It can be moved anywhere; it is shown again where it was left.

- The name of the file.
- The progress bar shows the position in the recording and its length, as `minutes:seconds`.
- #ui[Play / Pause] plays or pauses the recording. At its end, it plays it again from the start, in a new run.
- #ui[⏮] plays the recording again from its start, in a new run, with the same channel and cal.
- #ui[Max speed] analyses the recording as fast as the computer can, instead of in real time (see below).
- #ui[Close] closes the recording and goes back to the input device of the audio settings. Closing the window, or choosing another device in the audio settings, does the same.

The measurement bar shows #ui[Recording: name · rate] instead of the input device. The cal field shows the cal of the recording; changing it changes only the cal of the recording.

== Listening and maximum speed
In real time, #ui[Listen LIVE] plays the recording through the output device, as it does with the microphone.

With #ui[Max speed] the recording is analysed as fast as the computer can, usually many times faster than real time. The Trend readings are the same as in real time: each one analyses the sound that ends at the same instant of the recording, every 2 s, however fast the analysis goes, and the same as `tg-expert-cli` gives. The screen is updated every 2 s of the recording, so the paper strip and the readings jump; the Trend still gets all its readings. There is no listening at maximum speed. To import a recording at maximum speed from the command line, add `--max-speed`: `tg-expert --max-speed watch.flac`. The option has no effect when the program is already running: the file is imported in it, at the speed chosen there.

#note[The recording is not saved in the session: the `.tgj` file keeps only the measurements, as with the microphone.]

== From the command line <cli>
`tg-expert-cli` analyses a recording without opening the window, without an audio device and without waiting for real time, and prints a summary of the whole recording. It is installed next to `tg-expert` (on macOS, in `tg-expert.app/Contents/MacOS`). Its text is in English on every system, with a point as the decimal separator, so that it can be read by scripts.

```
tg-expert-cli --bph 21600 --lift-angle 52 --cal 0 take.flac
tg-expert-cli --watch "Reverso" --cal +1.5 --tgj take.tgj take.wav
```

- The watch: either `--watch NAME`, a saved watch with its bph and lift angle, or `--bph` (a number, or `guess`) and `--lift-angle` together.
- `--cal`: the calibration of the sound card the recording was made with, in s/d, as in the program. Without it, 0 is used; the summary shows the value used.
- `--channel N` analyses one channel, from 1; all channels are mixed by default.
- `--settling SECONDS` leaves out the readings of the first seconds of the recording (see @trend), instead of the settling time saved in the program. `--settling 0` keeps them all.
- `--tgj FILE` also saves the recording as a session with one run, named after the recording, as the program does at the end of a recording. An existing file is only replaced with `--force`.
- While it analyses, a line on the error output shows the progress: the share and the seconds of the recording analysed, the speed, and how much of it so far had a good signal. It is shown when the error output is a terminal; `--progress` shows it always, `-q` never.
- `--diagnose` also prints on the error output how the analysis cycles (one per Trend reading, every 2 s of the recording) ended, with the detection status of the program, and why the cycles with a rate had no amplitude.

The summary looks like this:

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

The tic and toc rows appear when both beats were measured separately for most
of the recording. They show the same statistics as the amplitude row, for
each beat independently.

What it includes, to compare a recording with other timegraphers: the readings of the Trend (see @trend), one every 2 s of the recording while the signal is good, as the program records them when it plays the recording at maximum speed. Readings without a steady signal, with the rate only, or within the settling time are left out; the amplitude is left out where it is not available. The statistics are those of the Trend page: mean, standard deviation, minimum and maximum. #ui[Summarised] gives the part of the recording they cover and, as the Trend page, how much of it had a good signal: the first readings come once the analysis has enough sound, and with `--bph guess` a beat rate that changes for more than a minute starts the readings over. A metric without readings shows `no data`, not zero.

The settings of `tg-expert.ini` are used as in the program: the algorithm configuration, the light algorithm, the settling time and the saved watches. The file is not changed.

The exit status is 0 when the recording was analysed, also without readings; 2 for invalid options or a watch that is not saved; 3 when the recording cannot be read or has an unsupported sample rate; 4 when the session file cannot be written, already exists or has nothing to save; 1 for an internal error. Messages go to the error output.
