#import "../lib.typ": *

= The main window <main-window>

#shot("main-window.png", [The main window while measuring a 28800 bph watch.])

The window has a menu bar, a top bar, a row of tabs, the results table, the
paperstrip on the left and, on the right, the #ui[Waveforms], #ui[Trend] or
#ui[Correlations] page. The first tab is the *real-time tab*, with the live
measurement. The other tabs hold runs and snapshots (see @concepts).

== The top bar

From left to right:

/ Watch: the list of saved watches. Selecting one sets its beat rate and lift
  angle. The save button stores the current values under a name, and the
  delete button removes the selected watch.
/ BEAT: the beat rate in bph. Choose a preset, type a value, or choose
  #ui[auto] to let the program find it.
/ L.A.: the lift angle in degrees, from 10 to 90.
/ Audio button: shows the audio input in use. Click it to open the audio
  settings.
/ Listen LIVE: plays the audio input through headphones (see @live-listening).
/ cal: the cal value, from −100 to +100 s/d. Calibration fills it in; you can
  also type it.
/ Position: the position of the watch: dial up, dial down, crown up, crown
  down, crown left, crown right, or not set.
/ Mark: marks an event on the Trend of the run: an adjustment, winding or a note
  (see @marks).
/ Record / Pause: starts a run, pauses it and goes on with it (see @runs).
/ Stop: ends the run, which goes to its own tab.
/ Take Snapshot: keeps the current measurement in a new tab, without stopping
  the recording. It is available only while recording.
/ Current snapshot / Current run: the name of the snapshot or run in the
  selected tab, which you can edit, with a delete button.

== The menus

#block(breakable: false, table(columns: (14%, 86%),
  table.header([Menu], [Entries]),
  [File], [#ui[New session], #ui[Open session…], #ui[Open recent],
    #ui[Import recording…] (see @recordings), #ui[Save], #ui[Save as…],
    #ui[Export data…] (see @export), #ui[Export report…] (see @report) and #ui[Quit].],
  [Edit], [#ui[Mark an event…] (see @marks), #ui[Delete selected range] (see @delete-range),
    #ui[Delete run or snapshot…] (see @delete), #ui[Combine runs…] (see @combine) and
    #ui[Correct watch or lift angle…] (see @lift-angle-correction).],
  [View], [#ui[Project and notes panel] (see @notes-panel).],
  [Settings], [#ui[Audio settings…] (see @audio-setup),
    #ui[Algorithm configuration…] (see @algorithm-configuration) and
    #ui[Report letterhead…] (see @letterhead).],
  [Tools], [#ui[Start calibration] or #ui[Stop calibration] (see @calibration),
    #ui[Guided measurement…] (see @guided), #ui[Power reserve test…] (see
    @power-reserve), #ui[Positional evaluation…] (see @positional) and
    #ui[Compare runs…] (see @compare).],
  [Help], [#ui[User manual] and #ui[About tg-expert], with the version, the
    license and a link to the source code.],
))

== Keyboard shortcuts

#table(columns: (22%, 28%, 22%, 28%),
  table.header([Shortcut], [Action], [Shortcut], [Action]),
  [Ctrl+Space], [Take a snapshot], [Ctrl+E], [Export data],
  [Ctrl+N], [New session], [Ctrl+P], [Export report],
  [Ctrl+O], [Open session], [F1], [User manual],
  [Ctrl+S], [Save], [Ctrl+Q], [Quit],
  [Ctrl+Shift+S], [Save as], [Ctrl+M], [Mark an event],
)

A shortcut only works while its menu entry or button is available.

== The results table

The table at the top of each tab shows:

/ RATE: the rate in s/d, corrected with the cal value.
/ AMP.: the amplitude in degrees, when it can be measured. When tic and toc are
  measured separately, both follow the average in parentheses:
  `244° (246°/242°)` is 246° for the tic and 242° for the toc.
/ B.E.: the beat error in ms.
/ L.A.: the lift angle used.
/ BEAT: the beat rate used, in bph. A value marked with \~ is a free estimate,
  shown when the signal doesn't match the selected beat rate.

At the left of the table, a clock icon shows the state of the signal:

#block(breakable: false, table(columns: (22%, 78%),
  table.header([Clock icon], [State]),
  [#clock-icon("no-input") *0*], [No audio input.],
  [#clock-icon("no-beat") *?*], [There is audio, but no beat rate has been recognized yet.],
  [#clock-icon("other-beat") *!*], [No valid rhythm at the selected beat rate.],
  [#clock-icon("ok")], [Audio and a valid beat period are detected.],
))

The four squares beside it are the four analysis windows; a square is lit when
its window has a valid period. Hover over the icon to see this explanation in
the program.

== The paperstrip

The paperstrip draws each beat as a dot. The newest beat is at the bottom,
and the older ones move up. The labels on the left are the time since the
measurement started, in minutes and seconds.

#shot("paper-strip.png", [The paperstrip with its controls. Tic and toc form
two close lines, with the amplitude history shown alongside.],
width: 45%)

How to read it:

- *Vertical lines:* the watch keeps time.
- *Lines leaning right toward the top:* the watch gains.
- *Lines leaning left toward the top:* the watch loses.
- *Two separate lines*, one for the tic and one for the toc in another color:
  there is beat error.
- *Scattered dots:* the signal is poor, or the movement is irregular.

#strips([The same watch on time, gaining 20 s/d, losing 20 s/d, with a beat error, and
with a poor signal.],
  on-time: [On time],
  gains: [Gains],
  loses: [Loses],
  beat-error: [Beat error],
  poor-signal: [Poor signal],
)

The legend at the bottom lists the other lines:

- *amplitude*: the pink line, read on the degree scale at the top;
- *rate guide*: the dashed blue lines lean with the measured rate, smoothed
  over about 10 seconds. When the dots run parallel to them, the rate is
  steady.

Two scales along the top share the vertical grid lines: the amplitude in
degrees, and the time in ms. A dot that crosses one side margin reappears at
the opposite one. Near a margin, a dot can appear on both sides.

The buttons below the strip:

/ < and >: shift the strip by one grid division.
/ Clear: erases the strip and starts it over (real-time tab only).
/ Center: puts the newest beat in the middle of the strip.
/ −, 1x, +: zoom, from 0.25× to 8×. At 1× the strip is about 30 ms wide. #ui[1x]
  returns to that level.

The settings below the buttons:

/ Y mark (s): the time between marks on the vertical axis, in seconds. + and
  − change it by 1 s. You can type smaller values, such as 0.5.
/ Y window (s): the time span shown vertically, in seconds.

== The waveform panels <waveforms>

The #ui[Waveforms] page shows the averaged sound of the beats:

/ Tic: the averaged sound of the first beat.
/ Toc: the averaged sound of the second beat.
/ Full period: the tic and toc together, with the two highlighted.

#shot("waveform-panels.png", [The waveform panels. Each beat shows the
separate clicks of the escapement.])

Sharp, separate clicks mean a good signal. A flat or fuzzy waveform means the
microphone isn't picking up the watch well.

The tic and toc panels have a ms scale at the bottom and an amplitude scale in
degrees at the top. When the amplitude is accepted, they also show how it was
measured:

- the *blue line* marks the start of the lift time, near unlocking;
- the *line in the amplitude color* marks its end, in the final pulse group;
- the *green curve* is the smoothed waveform used to find both. Snapshots from
  older versions may not have it.

Both scales start at 0 ms, the mean of the ends of the lift time detected so
far. They stay still: if one analysis finds another end, only its line moves.
The amplitude shown in AMP. comes from the distance between the two lines. The
mean starts over with #ui[Clear], a new session, or another watch, input, beat
rate or lift angle. It also does after about five seconds without a beat, or
when the sound changes for about two seconds.

The view expands to the left when needed to include the configured minimum
amplitude. This changes only the display.

The line below the panels reports what is missing. Hover over it if the text is
cut off.

/ Amplitude unavailable: the beat is detected, but the amplitude can't be
  measured. RATE and B.E. remain available, but B.E. is less refined.
/ Rate only: the period is stable, but tic and toc can't be separated. Only
  RATE is updated: there is no beat error, amplitude or waveform, and the
  paperstrip and the Trend get nothing new until tic and toc are detected
  again.

The #ui[Trend] and #ui[Correlations] pages are described in @trend.

== The project and notes panel <notes-panel>

This panel holds the details of the session and your notes. Show or hide it
with #ui[Project and notes panel] in the #ui[View] menu. It floats over the
right part of the tabs; drag its left edge to change its width.

/ Project: #ui[Project name], #ui[Job reference], #ui[Owner] and
  #ui[Last service], in the foldable #ui[Identification] group; the watch of
  the session, which is chosen in the top bar; and the #ui[General notes].
/ Measurement: the notes of the run or snapshot in the selected tab. On the
  real-time tab they are the notes of the run being recorded, and they go with
  it to its tab on #ui[Stop]. While stopped there is no run to write notes for,
  and the page says so.

#shot("notes_project.png", [The Project page, with identification details and
general notes.], width: 50%)

#shot("notes_measurement.png", [The Measurement page, with notes for a
snapshot.], width: 55%)

Enter #ui[Last service] as `YYYY`, `YYYY-MM` or `YYYY-MM-DD`. An invalid date
is shown in red and is not saved.

What you type changes the session at once; there is no Apply button. Notes are
plain text, up to 64 KiB each, and can use simple formatting for the PDF report
(see @report-notes).
