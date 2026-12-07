#import "../lib.typ": *

= Introduction

tg-expert listens to a mechanical watch through the computer's audio input
and measures how the movement runs. It does the job of a timegrapher, using a
microphone instead of a dedicated sensor.

To measure a watch right away, go to @quick-start.

== What a timegrapher measures

A mechanical movement makes two sounds per oscillation of the balance wheel,
called the *tic* and the *toc*. Each of them is a *beat*: a group of short
clicks from the escapement. From the timing of the beats the program derives:

/ Rate: how much the watch gains or loses, in seconds per day (s/d). A rate
  of +5 s/d means the watch gains 5 seconds every day.
/ Amplitude: how far the balance wheel swings from its rest position, in
  degrees. A healthy, fully wound movement typically shows 270° to 310° dial
  up. Low amplitude often points to a weak mainspring, dirty oil or wear.
/ Beat error: how uneven the intervals from tic to toc and from toc to tic
  are, in milliseconds. Zero means the watch is "in beat".

Two properties of the movement are needed to calculate them:

/ Beat rate: the number of beats per hour (bph) the movement is designed for,
  such as 18000, 21600, 28800 or 36000. The rate is calculated against this
  value, so it must be right.
/ Lift angle: the angle, in degrees, over which the balance wheel is in contact
  with the escapement. The maker publishes it. A wrong lift angle gives a
  wrong amplitude, but does not affect the rate or the beat error.

== What tg-expert can do

- Measure rate, amplitude and beat error in real time, in any position.
- Detect the beat rate of an unknown movement.
- Show the beats on a paperstrip, so that irregularities are visible.
- Record for up to 100 hours, with statistics per position.
- Guide you through a sequence of positions and compare the results with the
  COSC criteria.
- Analyze WAV and FLAC recordings.
- Save everything measured on a watch in one file, and export it as a PDF
  report or CSV data.

== How it differs from a hardware timegrapher

- *The microphone matters.* A hardware timegrapher has a piezo sensor clamped
  to the watch. A microphone also picks up room noise, so the setup needs more
  care (see @microphone).
- *You must calibrate.* A hardware timegrapher has its own reference
  oscillator. tg-expert relies on the sound card clock, which can be off by
  several seconds per day (see @calibration).
- *There is no positioning stand.* You place the watch in each position
  yourself and tell the program which position it is in.
- *Accuracy follows the setup.* With a good microphone against the case, a
  quiet room and a calibrated sound card, readings are repeatable to a
  fraction of a second per day. With a poor setup the numbers can be
  misleading.
