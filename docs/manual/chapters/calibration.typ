#import "../lib.typ": *

= Calibration <calibration>

== Why

tg-expert times the beats with the clock of the sound card. Like any
inexpensive quartz clock, it has an error, which can be several tens of parts
per million (ppm) and changes slightly with temperature.

That error goes directly into RATE: 10 ppm is 0.864 s/d, and 50 ppm is
4.32 s/d. Calibration measures it against a quartz watch. The result is the
*cal value*, in s/d, which the program uses to correct every later
measurement. Amplitude and beat error need no calibration in practice.

== How

You need a quartz watch or clock that ticks once per second, such as an
analog quartz watch with a seconds hand. Its accuracy becomes the accuracy of
the calibration, typically better than 0.5 s/d.

1. Place the quartz watch very close to the microphone, ideally touching it.
2. Work in a quiet room. Switch off fans and speakers nearby, and don't touch
  the desk.
3. Choose #ui[Start calibration] in the #ui[Tools] menu. The right side of the
  window shows the instructions.
4. Watch the status in the results table:
  - *cal (wait)*: no steady tick once per second found yet. Check the setup.
  - *cal (acq.) NN %*: collecting ticks. Leave everything untouched.
  - *Provisional estimate*: shown separately once enough valid observations
    are available. It is marked with `≈`, can change, and is not
    applied yet. The dashed lines of the paperstrip take its slope.
  - *cal (done) ±X.X s/d*: finished. The value is copied to the #ui[cal]
    field and saved.
  - *cal (fail)*: the signal was too irregular. Improve the setup and start
    again.
5. When it shows *done*, click the #ui[Stop calibration] button below the
  provisional estimate, or choose it in the #ui[Tools] menu, to return to
  normal measurement.

If you stop before calibration is complete and there is a usable estimate,
tg-expert asks whether to apply it. If you accept, it becomes the cal value. If you
don't, or there is no usable estimate, the previous cal value is kept.

With default algorithm settings, calibration takes about 15 minutes (900 ticks).
Other algorithm settings can change the duration. Repeat it once to confirm
the result. The two results should agree within a few tenths of a second per day.

#shot("calibration.png", [Calibration in progress, at 40 %. The paperstrip
shows the reference ticks, and the right side shows the instructions.])

The sign of the cal value is that of the sound card, so the reference ticks lean
the other way. A sound card that runs slow has a negative cal value, and on the
paperstrip the quartz ticks lean as a watch that gains; one that runs fast has a
positive value, and the ticks lean as a watch that loses. The program says which
under the estimate.

== How long it lasts

The cal value belongs to the sound card and its clock, not to the watch. It
is saved and used at every start. Calibrate again:

- when you change the audio input or the sample rate;
- when you use another computer or sound card;
- if the room temperature is very different, since the crystal drifts a
  little with temperature;
- from time to time, to check it. Once a year is a reasonable habit.

If you know the cal value from an earlier calibration, you can type it in the
#ui[cal] field.

The details of the procedure can be adjusted, but this is rarely needed (see
@calibration-parameters).
