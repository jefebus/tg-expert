#import "../lib.typ": *

= Long-term measurement <trend>

The rate of a watch changes as the mainspring unwinds and as the watch moves
between positions. The *Trend* records the readings of a run over hours, so that
these changes become visible.

#shot("trend.png", [The Trend page with statistics and graphs of the recorded
readings.])

== Recording

Every 2 seconds, while the signal is good, the program records the rate,
amplitude and beat error, with the selected position. Periods without a
good signal are left out.

#note(color: orange)[The Trend of the current run is *erased and starts over* when
you change the beat rate, the lift angle, the cal value, the audio input, the
sample rate or any algorithm setting, and when you press #ui[Reset]. To keep it,
press #ui[Stop] first: the run goes to its own tab with its Trend. Then save the
session.]

When the Trend of the run being recorded is 10 minutes or longer, the program
asks before such a change: #ui[Close the run first] keeps the run, with its
Trend, in its own tab, and the new readings go to a new run; #ui[Delete the
Trend] starts it over; #ui[Cancel] leaves the setting as it was. During a guided
measurement the run cannot be closed: deleting the Trend stops the guided
measurement.

While a run is open, also while paused, the computer does not go to sleep, so that a
measurement of hours is not cut. The display may still turn off.

The Trend stops after 100 hours. Nothing is recorded during calibration.

With #ui[BEAT] set to #ui[auto], the program can briefly recognize another
beat rate while the watch is turned or the signal is weak. Those readings are
left out, and the Trend continues. Only a detected beat rate that stays
different for a minute starts it over. For long measurements, set the beat rate
by hand.

== Settling time <settling>

The first readings after a start or a change of position are often not
representative. #ui[Settling time (s)], on the #ui[Trend] page of the real-time
tab, leaves them out of the statistics. The default, 0, turns it off. A change
applies to the next countdown.

The countdown starts:

- when the program starts;
- with each new run and each new session;
- when #ui[Record] goes on with a paused run;
- when you mark an adjustment or winding (see @marks);
- when you change from one position to another, or to #ui[(not set)].

It runs even without a good signal. #ui[Reset] does not restart it.

#note[Select the new position in the program *before* you turn the watch, so that
the countdown covers the movement.]

The readings taken during the countdown are kept, shaded in the graphs and marked
#ui[Settling] in the exported data, but no statistic or average includes them.
Only the *now* column shows them. They are saved with the run.

== Marks of events <marks>

When you adjust the watch, wind it or do anything else that changes the
readings, mark it on the Trend while a run is recorded or paused. Press
#ui[Mark] beside the position in the top bar, or choose #ui[Mark an event…] in the
#ui[Edit] menu (Ctrl+M), which also works with another tab shown. Choose what it was:

/ Adjustment (regulator, stud): the rate or the beat error was adjusted.
/ Winding: the watch was wound.
/ Note: anything else, such as the case opened or a change of microphone.

#shot("mark-dialog.png", [The dialog of a mark: a note with its text.], width: 55%)

A short text is optional, as #ui[regulator +2]. The mark is placed when you
press the button, and the run is paused while the dialog is open: nothing is
recorded until you close it, so the mark and the readings after it meet. If the
run was already paused, it stays paused. The kind you chose is proposed next
time.

- The graphs show each mark as a dotted line with its text, or its kind
  without one. The codes of the positions are marked from the readings
  themselves.
- With marks, the dashed lines of the graphs are the averages between one mark
  and the next, each with its number, instead of the average of the whole run:
  you see at a glance what each adjustment did. A change of position also
  separates them, so that positions are not mixed. Where there is no room for
  the number there is only the line.
- Under the statistics, a line compares rate, amplitude and beat error before
  and after the last mark, with the change in brackets:
  #ui[“regulator +2”: rate +1.2 → +2.0 s/d (+0.8)]. Before goes back to the
  previous mark, or to the start. With several positions, both sides are of the
  current one, whose code is shown. Without readings before the mark in that
  position, the line gives the averages since the mark.
- After an adjustment or winding the settling time starts again (see
  @settling) when the dialog closes, so that the readings of a watch just
  touched are left out. A note, or #ui[Cancel], goes on without it.
- The marks are saved with the run, appear in the PDF report and in the
  exported data, and are deleted with a range of the Trend that holds them. If
  the Trend starts over, its marks go with it.

#note[Measure for a few minutes in one position, adjust the watch, mark the
adjustment right after you make it, and measure again in the same position. To
compare a whole service in several positions, use two runs (see @compare).]

== Statistics since the start

The table at the top shows, for rate (s/d), amplitude (°) and beat error
(ms):

- *now*: the latest reading;
- *avg*: the average;
- *min* and *max*;
- *spread*: max minus min;
- *σ*: the standard deviation.

When tic and toc amplitudes are measured separately, two indented rows appear
under the amplitude row, showing the same statistics for each beat
independently.

Below it, the page shows how long the Trend has run, the share of that time with
a good signal, and the beat rate, lift angle and cal value used.

== Statistics per position

When the position was set during the recording, a second table shows, for
each position: the time spent in it, and the average rate, amplitude and beat
error. Readings taken with no position set are listed as #ui[not set].

With two or more positions, the page shows the *positional error*: the
largest difference between the average rates of the positions. A small
positional error means the watch is well adjusted.

== Positional evaluation <positional>

Choose #ui[Positional evaluation…] in the #ui[Tools] menu to compare the
statistics per position of the Trend with the chronometer criteria of COSC
(ISO 3159, movements over 20 mm). The window stays open beside the main one.
It shows the Trend of the selected tab, the real-time tab or a run, and is
updated with every new reading and when another tab is selected. A snapshot
has no Trend, so it cannot be evaluated.

The first table lists the positions measured: the time in each, the average
rate and its σ, the amplitude (with tic and toc when they are measured
separately) and the beat error. A position counts only when it was measured
for at least 2 minutes; shorter ones are marked #ui[too short], and the
positions not counted are shown in gray.
A σ over 5 s/d is marked #ui[unsteady rate]: the average of that position
is less reliable.

#shot("positional.png", [The positional evaluation of a run measured in five positions.], width: 75%)

The second table compares the results with the limits:

#table(
  columns: (2.4fr, 1fr, 2.6fr),
  table.header([Criterion], [Limit], [How it is calculated here]),
  [Average daily rate], [−4 / +6 s/d], [The average of the rates of the
    positions, each position counting the same.],
  [Difference horizontal − vertical], [−6 / +8 s/d], [The average of
    the horizontal positions (DU, DD) minus that of the vertical ones (CU, CD,
    CL, CR).],
  [Largest difference between positions], [≤ 10 s/d], [The largest average
    rate minus the smallest.],
)

The values are compared as shown, rounded to 0.1 s/d, and each is marked
#ui[within] or #ui[outside].

How much can be evaluated depends on the positions measured:

- With one position, or with no position set, only the average daily rate is
  evaluated: that of the position, or that of all the readings. The other
  criteria show #ui[needs two or more positions].
- With two or more positions, the largest difference is evaluated too, and
  the difference horizontal − vertical when there is at least one horizontal
  and one vertical position. Readings without a position are then
  #ui[not counted].

ISO 3159 measures both horizontal positions and three vertical ones; with
fewer, the window says how many were counted. With several positions it also
shows two indicators that the standard does not limit: the amplitude drop
from the horizontal to the vertical positions, and the largest beat error of
the positions.

#note[The evaluation is for orientation only, not a certification. ISO 3159
tests a bare movement for 15 days, in five positions and at three
temperatures, with daily rates. Here the rates are those of the timegrapher,
and the mean and greatest variation of rates (as the standard defines them), the thermal variation and the
rate resumption cannot be evaluated.]

A PDF report includes the evaluation on its first page for each chosen run
measured in two or more positions (see @report).

For a useful evaluation, set the position in the measurement bar before turning the
watch, use a settling time, and measure each position for several minutes.
#ui[Guided measurement…] does this step by step (see @guided).

== Comparing two runs <compare>

To show what a service or a regulation changed, measure the watch in one run
before and in another after, and choose #ui[Tools] → #ui[Compare runs…]. Choose
the run #ui[Before] and the run #ui[After]; the run shown is proposed after the
one recorded before it. The run being recorded can be compared too, and the
window follows its readings.

- *By position*: for each position measured in either run, its time, rate,
  amplitude and beat error, from the positional evaluation of each run (see
  @positional). A position measured in only one run has a dash in the other.
- *Whole run*: all the settled readings of each run, as the statistics of the
  Trend page, and with two positions or more, the mean of the positions and
  the largest difference between them.

#shot("compare.png", [Two runs compared: before and after regulating.])

Under each quantity, the columns #ui[Before], #ui[After] and #ui[Change], which
is after minus before. The rate has one more, #ui[Closer to 0]: how much it came
nearer to 0. From +10 to −3 s/d the change is −13, the watch now runs 13 s/d
slower, and it is 7 closer to 0. The colour goes on #ui[Closer to 0] for the rate,
and on the change for the amplitude and the beat error: green when it got better,
red when it got worse: a rate closer to 0, a higher amplitude, a smaller beat
error or a smaller difference between positions is better. Small changes, within
what two measurements of the same watch differ, are not coloured:

#table(columns: (40%, 34%, 26%),
  table.header([Quantity], [Better when], [Coloured from]),
  [Rate], [#ui[Closer to 0] is positive], [0.5 s/d],
  [Amplitude], [the change is positive], [5°],
  [Beat error], [the change is negative], [0.05 ms],
  [Largest difference between positions], [#ui[Closer to 0] is positive], [0.5 s/d],
)

From +3.0 to +2.7 s/d, or from +2 to −2, the rate is not coloured. The report can
include the comparison on its first page (see @report). There ▲ marks what got
better and ▼ what got worse, with the same limits, since the report may be printed
in grey; it leaves out the time, which its positional evaluation already gives.

== Guided measurement <guided>

Choose #ui[Guided measurement…] in the #ui[Tools] menu to measure the watch
in a sequence of positions, one after the other, in one run. A floating
window leads you through it. The same can be done by hand with
#ui[Record], #ui[Stop] and the position selector; the window only makes it
easier.

First choose:

/ Positions: one of the sequences below.
/ Time per position (min): how long each position is measured, settling not
  included; 2 to 60 minutes, 5 by default. At least 2 minutes, so that each
  position counts in the positional evaluation.
/ Settling time (s): the seconds left out after each position is started. It
  is the settling time of the #ui[Trend] page (see @settling) and is changed there too. When
  settling is off, 30 s are suggested.

#table(
  columns: (1.6fr, 2fr),
  table.header([Sequence], [Positions, in this order]),
  [2 positions], [DU, CD],
  [3 positions (workshop)], [DU, CD, CL],
  [5 positions (COSC, ISO 3159)], [DU, DD, CU, CD, CL],
  [6 positions], [DU, DD, CU, CD, CL, CR],
)

#ui[Start] selects the real-time tab, where the measurement can be followed.
The window shows the total time and which run is used. The measurement is
recorded in the run in progress if it is empty: no readings, no snapshots and
no notes. Otherwise that run is closed into its tab and a new run starts.
The first line of the notes of the run describes the measurement, and the run is
named #ui[Measurement 5 pos], with the number of positions. The
program remembers your choices.

Then, for each position:

1. The window shows the position and the program sets it in the measurement bar. The
  run is on hold: nothing is recorded.
2. Place or turn the watch, then press #ui[Start measuring now]. There is no
  automatic continuation: the program always waits for you.
3. The settling time runs, then the time of measurement. The countdown
  follows the readings of the position, the same time the positional
  evaluation counts: without a signal, the time does not advance and the
  window says so. Leave the watch undisturbed.
4. When the time is complete, the run is on hold again, and the window comes
  to the front with the next position; #ui[Start measuring now] has the
  focus, so Enter starts it.

#shot("guided.png", [The guided measurement in the third of five positions.], width: 55%)

After the last position, the window shows the positional evaluation of the
run (see @positional). As the last step, #ui[Save session] and
#ui[Export report…] do what #ui[Save] and #ui[Export report…] in the #ui[File]
menu do (see @report); the report shows the evaluation on its first page.
#ui[Close] closes the window. The run is closed into its tab with the first of
these buttons pressed, and the window stays until you close it.

While the measurement runs, #ui[Stop], the position selector of the real-time
tab, calibration and #ui[Import recording…] are locked. #ui[Record]/#ui[Pause]
is available only while a position settles or is measured. You can still take
snapshots.

- #ui[Pause], in the window or in the measurement bar, pauses the position: for
  a phone call, or to touch the watch. Its time does not advance and nothing is
  recorded, but what was measured is kept. #ui[Continue] in the window, or
  #ui[Record] in the bar, goes on with the same position: it settles again, then
  its measurement goes on.
- #ui[Stop…] asks first, then keeps the positions already measured and closes the
  run into its tab. Closing the window does the same.
- A position can't be measured again within the same measurement: start a new one.
- Guided measurement is not available with an imported recording.

#note(color: orange)[If the Trend starts over, because you change a setting or
press #ui[Reset], the guided measurement stops and the positions measured are
lost.]

== Graphs

At the bottom, three graphs share a time axis: rate, amplitude and beat error.
Each has a dashed line for its average when that average is within the visible
range; with marks of events, one for each stretch between them. A vertical line with the position code (DU, DD, ...) marks each change of position,
and a dotted line each mark of an event (see @marks). The
controls below the page set:

/ Rate: the vertical range of the rate graph: #ui[Auto], ±10 s/d or
  ±50 s/d.
/ B.E.: #ui[All] automatically scales beat error, or choose < 1 ms or < 2 ms
  for a fixed vertical range. Larger values appear at the edge; the recorded
  data and statistics are unchanged. This setting also applies to Correlations.
/ Show: the time shown: #ui[All], or the last 1, 6 or 24 hours.

== Deleting a range <delete-range>

A stretch of bad readings, such as noise, a poor pickup or the minutes spent
placing the watch, can be cut out of the Trend without losing the rest of the
measurement:

+ Drag across the graphs. The range is shaded on all three, and the line under the
  page shows its times and how many readings it holds. It can also be a silence,
  without readings. A click or #ui[Esc] cancels the selection.
+ Choose #ui[Delete selected range] in the #ui[Edit] menu and confirm.

The readings after the range move back by its length, so that the two parts meet
without a gap, and the Trend becomes that much shorter. The statistics, the statistics per position, the positional
evaluation, the correlations, the exported data and the PDF report are
computed again from the remaining readings, with the same rules (settling
readings and readings without amplitude are still left out). The results table
does not change. On the real-time tab the recording goes on. The marks of events
in the range are deleted too, and the question says so; those after it move back
with the readings.

#note[There is no undo. The file changes only when you save the session.]

Deleting is not available while calibrating or during a guided measurement.

== Correlations

The #ui[Correlations] page uses the same recorded readings. Its three scatter
plots show amplitude → rate, B.E. → rate and B.E. → amplitude.
Points are not joined, and a relationship does not establish a cause. The
position selector shows all positions as separate series or one position at
a time. Colors and symbols remain consistent across the plots. #ui[(not set)]
is an unknown position, not an additional physical position.

The plots are updated with each new reading, every 2 s. Where readings overlap,
the newest is on top.

#shot("correlations.png", [The Correlations page with its three scatter plots
and position filter.])

The #ui[Show] time selector and the axis ranges are shared with Trend,
independently of the position filter. Values outside those ranges are shown
at the edge.

Hover over a point for the elapsed time, recorded position and
available values. A reading without amplitude can still appear in the
B.E. → rate plot; zero rate and zero beat error are valid. Settling
readings are left out, although they still count for the axis ranges of the
Trend. Older files do not mark them.

Each reading has the position selected when it was recorded. A reading taken just
after a change may still include sound from the previous position; a settling
time leaves these readings out. Readings from older files without positions are
shown as #ui[(not set)].

== Exporting data <export>

Choose #ui[Export data…] in the #ui[File] menu (Ctrl+E) to save the Trend of the
selected tab as a CSV file.

- Times are seconds from the start of the Trend, not clock times.
- Each row has the position code and the measurement settings, and is marked
  #ui[Valid] or #ui[Settling].
- Periods without a good signal have no rows.
- The amplitude is empty when it was not available.
- The last column lists the marks of events since the previous row, as
  #ui[Adjustment: regulator +2].

The algorithm is marked #ui[Light (custom)] or #ui[Full (custom)] if any
measurement parameter used in that mode differs from its default. Calibration
parameters do not count, nor do noise suppression parameters in Light mode.
Older files do not have this information and are exported as #ui[Light] or
#ui[Full].

Choose portable CSV (comma separator and decimal point) or, when the
interface is in Spanish or German, localized CSV (semicolon separator and
decimal comma). The selected format is saved and reused for later exports,
including after restarting the program. Column names and descriptive values
follow the interface language; position codes remain the standard codes.
Both formats use UTF-8 with a byte order mark so Excel recognizes accented
characters.

== Power reserve test <power-reserve>

The power reserve test records the watch, fully wound, in one position until it
stops, and measures how long it ran and how its rate and amplitude changed as
the mainspring unwound. Choose #ui[Tools] → #ui[Power reserve test…]. It is not
available with an imported recording, nor during a guided measurement.

+ Wind the watch fully and place it.
+ Choose the #ui[Position] for the whole test and, if you know it, the
  #ui[Nominal reserve] given by the maker in hours (0 if unknown). Then press
  #ui[Start].
+ Leave the watch and the microphone undisturbed. The test may take days: the
  computer does not go to sleep, and the session is saved for recovery every
  few minutes (see @autosave).

While it runs, the window shows the running time in large figures and, with a
nominal reserve, about how long is left of it. Below it are the rate, amplitude
and beat error of the last 5 minutes and those of the start. #ui[Record],
#ui[Pause], #ui[Stop], the position and calibration are locked; a mark of an
event (see @marks) does not pause the run during the test.

The watch has stopped when no beat has come for 5 minutes, and the stop is the
last reading. A shorter loss of the signal, a noise or the microphone touched,
does not end the test: the window says how long it has been without beats. If
the beats come again after the stop was found, the test goes on by itself, and
#ui[Keep Waiting] goes on by hand. #ui[End Test…] ends it before the watch
stops, with the results of the readings so far. The Trend holds at most 100
hours: a watch still running then ends the test with its results.

The results are those of the isochronism tests of watchmakers, which compare
the watch fully wound (0 h) with the watch 24 hours later:

/ Running time: from the first reading to the stop, against the nominal reserve
  if given.
/ Start, After 24 h, End: rate, amplitude and beat error averaged over 10
  minutes, at the start (after the settling time), around 24 hours (if it ran
  that long) and before it stopped.
/ Isochronism 0–24 h: how much the rate and the amplitude changed in the first
  24 hours.
/ Mean rate: over the whole test, with the time it gained or lost.
/ Amplitude change: degrees per hour over the first 24 hours.
/ Amplitude below 200° and 180°: when the amplitude, averaged over 10 minutes,
  fell below them. Below about 180° the rate is no longer stable, and the end
  of the reserve is near.

#ui[Finish] puts the results in the notes of the run, so that they go in the
report, marks the stop on the Trend and closes the run into its tab. The run is
named #ui[Reserve].

#note[A loss of amplitude of up to about 40° in the first 24 hours is usual.
The same test can be made by hand: #ui[Stop] a run in progress, #ui[Record],
and leave the watch until it stops.]

