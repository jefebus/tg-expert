#import "../lib.typ": *

= Quick start <quick-start>

This chapter takes you from a closed program to a first saved measurement. You
need a mechanical watch that is running, a microphone and a quiet room.

#shot("main-window.png", [A good measurement: green status icon, sharp
waveforms and clean lines on the paperstrip.], width: 65%)

+ *Install and open tg-expert* (see @installation). It starts recording at
  once; you don't have to press anything.
+ *Put the microphone in contact with the watch case.* Distance is the most
  common cause of bad readings.
+ *Choose the microphone.* Click the audio button in the top bar and select
  your #ui[Input device]. Tap the microphone: the #ui[Input level] meter must
  jump.
+ *Set the level.* With the watch ticking on the microphone, in silence, press
  #ui[Adjust] in the same dialog and wait about fifteen seconds. It sets the
  #ui[System input level] so that the peaks of the ticks reach −12 dBFS, which
  leaves room for louder positions; do it in the position where the ticks sound
  loudest. If it cannot change the level of your input, it says so: then set the
  input volume in the system's sound settings until the peaks stay between −18
  and −12 dBFS and #ui[CLIP] never lights (see @audio-setup).
+ *Enter the watch data.* Set #ui[BEAT] to the beat rate of the movement, or
  leave it on #ui[auto]. Set #ui[L.A.] to its lift angle, or leave 52° if you
  don't know it.
+ *Choose the position* in the top bar, for example dial up, and place the
  watch that way.
+ *Wait about a minute.* The clock icon should show a plain clock face, without
  #ui[0], #ui[?] or #ui[!], and the dots on the paperstrip should form clean
  lines.
+ *Read the results table:* #ui[RATE], #ui[AMP.] and #ui[B.E.] The table below
  says what they mean.
+ *Keep the result.* Press #ui[Take Snapshot] (Ctrl+Space), then choose
  #ui[Save] in the #ui[File] menu (Ctrl+S).

#note(color: orange)[RATE is not reliable until you calibrate the sound card,
which takes about 15 minutes with a quartz watch (see @calibration). AMP. is
only as good as the lift angle you enter.]

== What the numbers mean

#table(columns: (18%, 82%),
  table.header([Reading], [Meaning]),
  [RATE (s/d)], [Seconds gained (+) or lost (−) per day.],
  [AMP. (°)], [Swing of the balance wheel. A healthy, fully wound movement typically shows 270° to 310° dial up.],
  [B.E. (ms)], [Beat error: how uneven the tic and the toc are. Zero is ideal.],
)

== If something looks wrong

#block(breakable: false, table(columns: (36%, 64%),
  table.header([What you see], [What to do]),
  [#clock-icon("no-input") *0* on the clock icon], [There is no audio input. Choose another input device.],
  [#clock-icon("no-beat") *?* on the clock icon], [No beat is recognized. Move the microphone closer and reduce the noise.],
  [#clock-icon("other-beat") *!* on the clock icon], [No beat at the selected beat rate. Check #ui[BEAT], or choose #ui[auto].],
  [Scattered dots], [The signal is weak or noisy. Try another spot on the case.],
  [RATE but no AMP.], [The signal is good enough for the rate only. Improve the microphone contact.],
))

See @troubleshooting for more.

== Where to go next

- Get a better signal: @microphone.
- Make RATE reliable: @calibration.
- Compare positions step by step: @guided.
- Record for hours: @trend.
