#import "../lib.typ": *
#import "../diagrams.typ": position

= Measuring a watch <measuring>

== Runs, snapshots, sessions and the Trend <concepts>

Four words appear throughout this manual:

/ Run: a period of recording. It starts with #ui[Record] and ends with
  #ui[Stop]; #ui[Pause] interrupts it without ending it.
/ Trend: the history of the readings of a run: rate, amplitude and beat error
  over time. It belongs to the run.
/ Snapshot: one moment of a run: its results table, paperstrip and waveforms.
  It has no Trend.
/ Session: everything measured on a watch, with all its runs and snapshots. It
  is saved as one `.tgj` file.

@runs has the details.

== Setting the beat rate and the lift angle

+ Look up the beat rate and the lift angle of the movement. Movement data
  sheets and watchmaking references list both.
+ Set #ui[BEAT] to the beat rate. If you don't know it, choose #ui[auto]. This
  works for most watches, but the result can be wrong with a weak signal.
+ Set #ui[L.A.] to the lift angle. Many common movements use 50° to 53°. If you
  don't know it, the default of 52° is reasonable, but the amplitude is then
  approximate.

#note[Changing the beat rate, the lift angle or the cal value starts the Trend
of the current run over.]

== Saved watches

For a watch you measure often, set its beat rate and lift angle, press the save
button next to the watch list and give it a name. Selecting the watch later
sets both values. The delete button removes the selected watch from the list.

== Positions

A watch runs differently in different positions, because gravity acts on the
balance wheel differently. Timegraphers use these standard positions:

#table(
  columns: (1fr,) * 6,
  align: center + horizon,
  table.header([DU], [DD], [CU], [CD], [CL], [CR]),
  position("DU"),
  position("DD"),
  position("CU"),
  position("CD"),
  position("CL"),
  position("CR"),
  [Dial up],
  [Dial down],
  [Crown up],
  [Crown down],
  [Crown left],
  [Crown right],
)

In DU and DD the watch lies flat. In the other positions it is upright, seen from the
front, and the crown (in orange) points up, down, left or right.

Select the new position in the top bar *before* you turn the watch. The position
is recorded with the readings and the snapshots. Then check the signal and wait
about a minute, so that the readings can settle.

== Taking snapshots

#ui[Take Snapshot] (Ctrl+Space) keeps the current measurement in a new tab. Its
title has the number of the run, the number of the snapshot and the position:
#ui[2.3 (DU)] is the third snapshot of run 2, dial up.

In a snapshot tab you can:

- add a name in the #ui[Current snapshot] field, shown after the number;
- change the position in the top bar, until the session is saved and opened
  again;
- delete the snapshot with the × in the tab title.

#note[The × doesn't just close the tab: it deletes the snapshot from the
session. The program asks first (see @delete).]

== A typical session

+ Select dial up, place the watch and wait for the readings to settle.
+ Take a snapshot.
+ Select the next position, turn the watch, wait and take another snapshot.
+ Repeat for the other positions.
+ Save the session. One file holds all the snapshots (see @files).

#ui[Guided measurement…] in the #ui[Tools] menu leads you through the positions
and times each one (see @guided).
