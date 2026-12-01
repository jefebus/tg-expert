#import "../lib.typ": *

= Recordings (WAV and FLAC) <recordings>
A WAV or FLAC recording of a watch can be used as the audio input instead of the microphone. It is analysed exactly as live sound: the paper strip, the readings, the waveforms and the Trend work as usual, and runs and snapshots are taken the same way (see @runs). This is useful to measure a recording made with another device, to compare settings of the algorithm on the same sound, or to analyse a long recording quickly.

== Opening a recording
- #ui[Open recording…] in the #ui[File] menu;
- #ui[Audio file…] at the end of the #ui[Input device] list of the audio settings;
- give a `.wav` or `.flac` file on the command line: `tg-expert watch.flac`. All its channels are mixed and the current cal is used.

After choosing the file, a dialog shows its name, sample rate and duration, and asks for:

- #ui[Channel], for recordings with more than one channel: #ui[All channels mixed], or a single channel. Use one channel when only it has the microphone, or when the other one is noisier.
- #ui[Watch]: one of the saved watches, which fills in its beat rate and lift angle. Changing either of them by hand leaves no watch selected.
- #ui[Beats per hour (bph)] and #ui[Lift angle (degrees)] of the watch in the recording, as in the top bar. A wrong beat rate gives no results at all; #ui[guess] detects it.
- #ui[Calibration (s/d)]: the calibration of the sound card the recording was made with, as measured in @calibration. It is filled with the current cal. It is used only while the recording is the input: the input device keeps its own, which is the one saved in the settings.

The watch, beat rate and lift angle chosen are then those of the top bar.

The supported sample rates are 22.05, 32, 44.1 and 48 kHz. Recordings at other rates are refused with a message; convert them first with an audio editor. WAV files may be integer PCM or floating point; FLAC files of any bit depth are accepted.

== Runs
Opening a recording starts a new run, from the start of the recording; a run being recorded from the previous input ends and goes to its tab. Times in the run, in the Trend and on the paper strip are times in the recording, not on the clock of the computer.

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

The top bar shows #ui[Recording: name · rate] instead of the input device. The cal field shows the cal of the recording; changing it changes only the cal of the recording.

== Listening and maximum speed
In real time, #ui[Listen LIVE] plays the recording through the output device, as it does with the microphone.

With #ui[Max speed] the recording is analysed as fast as the computer can, usually many times faster than real time. Each part of the sound is analysed exactly as in real time, so the results are the same. The screen is updated once per second of the recording, so the paper strip and the readings jump from one second to the next; the Trend still gets all its readings. There is no listening at maximum speed. To open a recording at maximum speed from the command line, add `--max-speed`: `tg-expert --max-speed watch.flac`. The option has no effect when the program is already running: the file is opened in it, at the speed chosen there.

#note[The recording is not saved in the session: the `.tgj` file keeps only the measurements, as with the microphone.]
