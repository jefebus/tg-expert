#import "../lib.typ": *

#set heading(numbering: "A.1")
#counter(heading).update(0)

= Limits

#table(
  columns: 2,
  table.header([Item], [Range]),
  [Beat rate], [8100 to 72000 bph],
  [Lift angle], [10° to 90°, default 52°],
  [cal value], [−100.0 to +100.0 s/d],
  [Sample rates], [22.05, 32, 44.1 and 48 kHz, if the device supports them],
  [Trend recording], [one reading every 2 s, up to 100 hours],
  [Calibration], [about 15 minutes by default (900 ticks of a 1 Hz quartz reference)],
)

= Glossary

/ Amplitude: the swing of the balance wheel from its rest position, in degrees.
/ auto: the setting of BEAT with which the program finds the beat rate.
/ Beat: one tic or one toc. The balance wheel makes two beats per oscillation.
/ Beat error: how uneven the intervals from tic to toc and from toc to tic are,
  in ms. It is always positive.
/ Beat rate: the number of beats per hour the movement is designed for.
/ bph: beats per hour, the unit of the beat rate.
/ cal value: the error of the sound card clock, in s/d, used to correct the
  rate.
/ Calibration: the procedure that measures the cal value, using a quartz watch.
/ dBFS: decibels relative to full scale. 0 dBFS is the loudest signal the
  input can record.
/ Full mode: the default way of analyzing the sound, with noise suppression.
/ Lift angle: the angle over which the balance wheel is in contact with the
  escapement, in degrees.
/ Lift time: the time the balance wheel takes to pass through the lift angle.
  The amplitude is calculated from it.
/ Light mode: a faster way of analyzing the sound, less stable and more
  sensitive to noise.
/ Paperstrip: the display of beat times, named after the paper charts of
  older timegraphers.
/ Period: the time from one tic to the next tic. It contains two beats.
/ Position: how the watch is held: dial up (DU), dial down (DD), crown up (CU),
  crown down (CD), crown left (CL) or crown right (CR).
/ Positional error: the largest difference in average rate between
  positions.
/ Rate: the gain or loss of the watch, in s/d.
/ Real-time tab: the first tab, with the live measurement.
/ Recording: a WAV or FLAC file with the sound of a watch.
/ Run: a period of recording, from #ui[Record] to #ui[Stop]. #ui[Pause]
  interrupts it without ending it.
/ s/d: seconds per day, the unit of the rate.
/ Session: everything measured on a watch, saved as one `.tgj` file.
/ Settings file: `tg-expert.ini`, where the program keeps its settings.
/ Settling time: the seconds left out of the statistics after a start or a
  change of position.
/ Snapshot: one moment of a run, kept in its own tab.
/ Tic, toc: the two alternating beats of a watch.
/ .tgj: the file format of Tg, tg-timer and tg-expert.
/ Trend: the history of the readings of a run.

= Credits and license

tg-expert is based on *Tg*, written by Marcello Mamino and the contributors of
#link("https://github.com/vacaboja/tg")[vacaboja/tg], and on *tg-timer*,
Alejandro Grigera's continuation of Tg. tg-expert is maintained by jefebus at
#link("https://github.com/jefebus/tg-expert")[github.com/jefebus/tg-expert].

tg-expert is free software, distributed under the GNU General Public
License, version 2. It comes with no warranty. The full license is in the
`LICENSE` file distributed with the program.

This manual is distributed under the same license.

tg-expert uses third-party libraries and components, such as GTK, GLib, Cairo,
FFTW, PortAudio and GStreamer, which belong to their respective authors and are
distributed under their own licenses. Those licenses are respected, and they do
not change the license of tg-expert. In the Windows and macOS editions, the
license texts and notices are in the `third-party` folder of the installation
(`share\doc\tg-expert\third-party` on Windows, `Resources/third-party` inside the
application on macOS), with the list in `THIRD-PARTY-NOTICES.txt`. On Linux, the
libraries come from the packages of your distribution, with their licenses in
`/usr/share/doc`.
