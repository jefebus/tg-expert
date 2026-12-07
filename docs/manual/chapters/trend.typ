#import "../lib.typ": *

= Long-term measurement <trend>

The rate of a watch changes as the mainspring unwinds and as the watch moves
between positions. The #ui[Trend] page records the measurement over hours, so
that these changes become visible.

#shot("trend.png", [The Trend page with statistics and graphs of the recorded
readings.])

== Recording

Every 2 seconds, while the signal is good, the program records the rate,
amplitude and beat error, with the selected position. Periods without a
good signal are left out.

The recording starts over when a setting that changes the results changes:
bph, lift angle, cal, the audio input, the sample rate or the light
algorithm. #ui[Reset] starts it over by hand. Recording stops after 100 hours.

With #ui[BEAT] set to #ui[guess], the program can briefly recognize another
beat rate while the watch is turned or the signal is weak. Those readings are
left out, and the recording continues. Only a guessed beat rate that stays
different for a minute starts the recording over. For long recordings, set
the beat rate by hand.
Nothing is recorded during calibration.

== Settling at startup and after a position change

On the live Trend page, set #ui[Settling time (s)] (default 0, which disables
it). The setting is saved between sessions and changes apply to
the next countdown.

The countdown begins when the application starts and runs even without a good
signal, so initial readings affected by the smoothing window are excluded.
Select the new position in the software *before* physically moving the
watch. When changing from a named position to another position, including
#ui[not set], the countdown begins immediately and runs even without a good
signal. Returning to a previously used position starts it again. #ui[Reset]
does not start or restart a countdown; an active one continues.

Good-signal readings during the countdown are retained, shaded in the
graphs, and marked #ui[Settling] in CSV exports. They are excluded from
overall and per-position statistics, including positional error and graph
averages. The *now* column still shows the latest reading. Snapshots save
the settling markers; older application versions may ignore them.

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

Below it, the page shows how long the recording has run, the share of that
time with a good signal, and the bph, lift angle and cal used.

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
positions not counted are shown in grey.
A σ over 5 s/d is marked #ui[unsteady rate]: the mean of that position is
less reliable.

The second table compares the results with the limits:

#table(
  columns: (2.4fr, 1fr, 2.6fr),
  [*Criterion*], [*Limit*], [*How it is calculated here*],
  [Average daily rate], [−4 / +6 s/d], [The mean of the average rates of the
    positions, each position counting the same.],
  [Difference horizontal − vertical], [−6 / +8 s/d], [The mean of the
    horizontal positions (DU, DD) minus the mean of the vertical ones (CU, CD,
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
and the mean and greatest variation of rates, the thermal variation and the
rate resumption cannot be evaluated.]

A PDF report includes the evaluation on its first page for each chosen run
measured in two or more positions (see @files).

For a useful evaluation, set the position in the measurement bar before turning the
watch, use a settling time, and measure each position for several minutes.
#ui[Guided measurement…] does this step by step (see @guided).

== Guided measurement <guided>

Choose #ui[Guided measurement…] in the #ui[Tools] menu to measure the watch
in a sequence of positions, one after the other, in one run. A floating
window leads you through it. The same can be done by hand with
#ui[Record]/#ui[Pause] and the position selector; the window only makes it
easier.

First choose:

/ Positions: one of the sequences below.
/ Time per position (min): how long each position is measured, settling not
  included; 2 to 60 minutes, 5 by default. At least 2 minutes, so that each
  position counts in the positional evaluation.
/ Settling time (s): the seconds left out after each position is started. It
  is the settling time of the Trend page and is changed there too. When
  settling is off, 30 s are suggested.

#table(
  columns: (1.6fr, 2fr),
  [*Sequence*], [*Positions, in this order*],
  [2 positions], [DU, CD],
  [3 positions (workshop)], [DU, CD, CL],
  [5 positions (COSC, ISO 3159)], [DU, DD, CU, CD, CL],
  [6 positions], [DU, DD, CU, CD, CL, CR],
)

#ui[Start] selects the real-time tab, where the measurement can be followed.
The window shows the total time and which run is used. The measurement is
recorded in the run in progress if it is empty: no readings, no snapshots and
no notes. Otherwise that run is closed into its tab and a new run starts.
The first line of the notes of the run describes the measurement. The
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

After the last position, the window shows the positional evaluation of the
run (see @positional). #ui[Close] closes the run into its tab; a PDF report
shows the evaluation on its first page.

While the measurement runs, #ui[Record]/#ui[Pause], the position selector of
the real-time tab, calibration and #ui[Import recording…] are locked.
Snapshots can still be taken. #ui[Stop…] asks first, then keeps the
positions already measured in the run and closes it into its tab; closing
the window does the same. If the Trend starts over, because a setting of the
measurement changes or #ui[Reset] is pressed, the measurement stops and the
positions measured are lost. The guided measurement is not available with an
imported recording, since its positions are those of a real watch. A
position cannot be measured again within the same measurement: start a new
one.

== Graphs

At the bottom, three graphs share a time axis: rate, amplitude and beat error.
Each has a dashed line for its average when that average is within the visible
range. A vertical line with the position code (DU, DD, ...) marks each change of position. The
controls below the page set:

/ Rate: the vertical range of the rate graph: #ui[Auto], ±10 s/d or
  ±50 s/d.
/ B.E.: #ui[All] automatically scales beat error, or choose < 1 ms or < 2 ms
  for a fixed vertical range. Larger values appear at the edge; the recorded
  data and statistics are unchanged. This setting also applies to Correlations.
/ Show: the time shown: #ui[All], or the last 1, 6 or 24 hours.

== Deleting a range

A stretch of bad readings, such as noise, a poor pickup or the minutes spent
placing the watch, can be cut out of the Trend without losing the rest of the
measurement. Drag across the graphs, in either direction and at any height:
the range is shaded on the three graphs at once, and the line under the page
shows its times and how many readings it holds. A range without readings, a
silence, can be selected too. A click or #ui[Esc] cancels the selection, and
dragging alone deletes nothing.

#ui[Delete selected range] asks first, showing the range and the number of
readings, and then cuts it out. The readings after the range move back by its
length, so the two parts meet without a gap, and the recording becomes that
much shorter. The statistics, the statistics per position, the positional
evaluation, the correlations, the exported data and the PDF report are
computed again from the remaining readings, with the same rules (settling
readings and readings without amplitude are still left out). The bph, lift
angle, calibration and the readings on the results bar do not change. On the
real-time tab the recording goes on after the join.

There is no undo. The session file changes only when it is saved; saving and
opening it again keeps the cut. Deleting is not available while calibrating
or during a guided measurement.

== Correlations

The #ui[Correlations] page uses the same recorded readings. Its three scatter
plots show amplitude → rate, beat error → rate and beat error → amplitude.
Points are not joined, and a relationship does not establish a cause. The
position selector shows all positions as separate series or one position at
a time. Colours and symbols remain consistent across the plots. #ui[(not set)]
is an unknown position, not an additional physical position.

#shot("correlations.png", [The Correlations page with its three scatter plots
and position filter.])

The #ui[Show] time selector and the axis ranges are shared with Trend,
independently of the position filter. Values outside those ranges are shown
at the edge. Hover over a point for the elapsed time, recorded position and
available values. A reading without amplitude can still appear in the beat
error → rate plot; zero rate and zero beat error are valid. Readings marked
as settling are excluded, although they still contribute to Trend's axis
ranges. Older files without settling markers cannot identify such readings.
Rate-only readings are not recorded in Trend.

Each reading retains the position selected when it was recorded. The history
does not store the start of the detector's audio window, so readings whose
window crosses a position change cannot be identified or excluded reliably.
Older files without recorded positions are shown as #ui[(not set)]; files
without Trend history cannot supply correlation points.

== Exporting data

Choose #ui[Export data…] in the #ui[File] menu to save the Trend data
from the active tab. Time values are elapsed seconds from the start of the
recording, not clock times. The file includes position codes and the
measurement settings. Only readings with a good signal are recorded, so
omitted periods appear as gaps; rows are marked valid or settling. Amplitude
is empty when it was not available.

The algorithm is marked #ui[Light (custom)] or #ui[Full (custom)] if any
measurement parameter used in that mode differs from its default. Calibration
parameters do not count, nor do noise suppression parameters in Light mode.
Snapshots retain this information; older snapshots without it are exported as
#ui[Light] or #ui[Full].

Choose portable CSV (comma separator and decimal point) or, when the
interface is in Spanish or German, localized CSV (semicolon separator and
decimal comma). The selected format is saved and reused for later exports,
including after restarting the program. Column names and descriptive values
follow the interface language; position codes remain the standard codes.
Both formats use UTF-8 with a byte order mark so Excel recognizes accented
characters.

== Measuring a power reserve

1. Wind the watch fully and set the position.
2. Start the measurement and leave the watch undisturbed.
3. Come back after some hours. The amplitude graph shows the amplitude
  falling as the mainspring unwinds, and the rate graph shows how the rate
  follows it.
4. Take a snapshot and save it. The Trend data is saved with it.
#note[*Before changing settings:* take a snapshot and save it if you need to keep the current Trend recording. Changing bph, lift angle, cal, audio input, sample rate, or algorithm settings resets the Trend data. For long recordings, enter the known bph instead of relying on automatic detection.]
