#import "../lib.typ": *

= Sessions and files <files>

== Sessions

A session is one `.tgj` file with everything measured on a watch: the project
details, the watch, its runs and its snapshots. The title bar shows the project
name and the file; `*` means there are unsaved changes.

/ New session: starts an empty session for the watch selected in the top bar.
/ Open session…: replaces the current session with the one in a file.
/ Save: writes the whole session to its file, whichever tab is shown. The first
  time, it works as #ui[Save as…].
/ Save as…: writes the session to another file, which becomes the session file.

The program asks about unsaved changes before it closes or replaces a session.
Any change to the runs, the snapshots or the project details counts. New
readings count too, while recording in a session that has runs, snapshots or a
file. Watching the real-time tab while paused or stopped does not.

== Runs and snapshots <runs>

=== Runs

A run is a period of recording. #ui[Record] starts it and #ui[Stop] ends it.
#ui[Pause], on the same button as #ui[Record], interrupts it without ending it.
The title of the real-time tab shows the state: #ui[Real time ● Run 2] while
recording, #ui[Real time ❚❚ Run 2] while paused, and #ui[Real time ■ stopped]
when no run is open.

- *Start.* The program and #ui[New session] start recording run 1 by themselves.
  Opening a session leaves it stopped.
- *#ui[Pause]* keeps the run open, but records no readings: for a phone call, or
  to open the case or move the stand. #ui[Record] then goes on with the same run
  and the same Trend, after the settling time (see @settling), since the watch may
  have been moved. The Trend shows the pause as a gap.
- *#ui[Stop]* ends the run and moves it to its own tab, #ui[Run 1], #ui[Run 2]…,
  with its Trend, its correlations and the real-time tab as it was at the end.
- *#ui[Record]* after #ui[Stop] starts a new run, with an empty Trend. Runs are
  separate measurements and are never joined. After a break of more than 10
  minutes, a notice says how long it was.
- *While paused or stopped*, the real-time tab still analyzes the sound, so that
  you can place the watch and the microphone, but nothing is recorded and you
  can't take snapshots.

A finished run can be named in the #ui[Current run] field, as in
#ui[Run 2 after adjustment], and deleted. Its position can't be changed, since a
run can be measured in several; its Trend shows them.

=== Snapshots

A snapshot keeps one moment: readings, paperstrip and waveforms. It does not
stop the recording.

#note[A snapshot has no Trend. The Trend belongs to the run. To keep it, save the
session.]

Snapshots are numbered within their run: #ui[2.1] and #ui[2.2] are the first and
second snapshots of run 2. The position follows when one is set, as in
#ui[2.3 (DU)], and a name goes after the number: #ui[2.3 after adjustment (DU)].

=== Order of the tabs

After #ui[Real time] come the snapshots of the run being recorded, then the
newest run with its snapshots, then the run before it, and so on. The newest
snapshot of each run comes first. Snapshot tabs show a camera, and their tooltip
names the run.

#shot("tabs.png", [A stopped session with two runs. The selected tab is the
first snapshot of run 2.], width: 100%)

== Deleting runs and snapshots <delete>

There are three ways, which all do the same:

- the × on the tab;
- the delete button next to the #ui[Current run] or #ui[Current snapshot] field;
- #ui[Delete run or snapshot…] in the #ui[Edit] menu.

#note[A tab is never just closed: closing it deletes its run or snapshot from the
session. The program asks first.]

- Deleting a snapshot leaves its run and the other snapshots.
- Deleting a run also deletes its snapshots. The question says how many there
  are.
- The run being recorded can't be deleted. Press #ui[Stop] first.
- Nothing is renumbered, and the number of a deleted run is not used again in the
  session.
- The file changes only with the next #ui[Save]. Until then, opening the file
  again brings back what was deleted from it.

== Combining runs <combine>

When one position of a measurement went wrong, measure only that position again
in a run of its own and add it to the first one, instead of repeating them all.
Choose #ui[Edit] → #ui[Combine runs…], with two closed runs or more, and choose
which comes #ui[First] and which #ui[Then]. The run shown is proposed after the
one recorded before it.

- The readings of the second run go right after those of the first, with their
  positions, in a single run with the number and name of the first. The
  evaluation by positions (see @positional) then has the positions of both.
- A mark with the title of the second run shows where it starts on the Trend
  (see @marks). Its own marks go with its readings.
- The real-time tab of the combined run is that of the second, where it ended.
  The notes of both are kept, and the snapshots of the second go to the combined
  run, numbered after those of the first.
- If the second was measured with another lift angle, its amplitudes are
  recalculated with that of the first. Runs measured at different beat rates
  cannot be combined.
- The two runs are replaced by the combined one. The session file is not changed
  until it is saved.

#note[The readings of a position in both runs all count for it. To leave out the
position that went wrong, delete its range of the Trend of the first run before
combining (see @delete-range).]

== Saving

#ui[Save] writes the runs, the snapshots and the run being recorded, with its
Trend up to that moment. You can save as often as you like: the run in progress
is not duplicated. While calibrating, the real-time tab is not saved.

The proposed file name is `YYYY-MM-DD project name.tgj`, with today's date, or
the watch name when there is no project name. Characters that file names can't
hold become `_`.

If saving fails, the previous file stays as it was and the session keeps its
unsaved changes.

== Automatic saving <autosave>

While the session has unsaved changes, or records a run before it has a file, the
program saves it every 2 minutes to a recovery file, `tg-expert-recovery.tgj` in the settings folder. The session's own
file is not touched, and the changes stay unsaved.

#ui[Save], #ui[New session], #ui[Open session…] and quitting delete the recovery
file. If it is still there at the next start, the program did not close normally:
it crashed, the power went off or the system shut down. The program then offers
the session:

/ Recover: the session as it was at the last automatic save, with its own file,
  if it had one, and its changes unsaved. Save it to keep them.
/ Delete: the recovery file is deleted, and those changes are lost.

Closing the question without an answer keeps the recovery file, and the question
comes again at the next start. At most the last 2 minutes of measurement are lost.

== Opening

- #ui[Open session…] in the #ui[File] menu.
- #ui[Open recent] in the #ui[File] menu: the last 4 sessions opened or saved, the
  newest first. The tooltip shows the whole path. A file that can't be found
  stays in the list, since it may be on a drive that is not connected.
- Double-click a `.tgj` file, on systems where the file type is registered. The
  Windows installer and `make install` do this.
- Give a file on the command line: `tg-expert file.tgj`. If you give several,
  only the first one is opened.

Each run and snapshot opens in its own tab, and the session is stopped. You can
rename and delete them, but not change their position.

=== Continuing a session

Press #ui[Record]. A new run starts, with the next number; a saved run can't be
resumed. The next #ui[Save] keeps everything in the file and adds the new run and
its snapshots.

Opening a session does not change the watch, the beat rate, the lift angle or
the cal value in the top bar. A notice tells you whether the watch of the session
is among your saved watches and has the same settings. #ui[Use this watch]
selects it, to continue measuring.

== The watch of a session

The watch of a session is the one selected in the top bar. If you choose another
one when the session already has snapshots or a file, the program asks whether to
start a #ui[New session] for it or to #ui[Associate] this session with it. Either
way, the snapshots keep their names, beat rate and lift angle.

== Correcting the watch or the lift angle <lift-angle-correction>

If you measured with the wrong watch selected or the wrong lift angle, you don't
have to measure again:

+ Select the tab of the run or snapshot.
+ Choose #ui[Correct watch or lift angle…] in the #ui[Edit] menu.
+ Choose the right saved watch, or #ui[(lift angle only)] and type the lift
  angle.
+ If other runs and snapshots were measured with the same lift angle, choose
  whether to correct only this one or all of them.
+ If you chose a watch, leave #ui[Also make it the watch of the session] checked
  to use it in the project details and the report.
+ Press #ui[Apply], then save the session.

What changes:

- The amplitudes are recalculated exactly, also in the Trend, for each position
  and for tic and toc. Rate and beat error do not depend on the lift angle.
- An amplitude that falls outside the accepted range, from the configured minimum
  to 360°, becomes unavailable. Amplitudes rejected while measuring can't be
  recovered.
- A line in the notes records the correction.

#note[The beat rate can't be corrected: measure again. For this reason you can
only choose a watch with the beat rate of the measurement, or with #ui[auto],
and measurements with another beat rate are left as they are.]

To correct the run being recorded, change the lift angle in the top bar. This
starts its Trend over.

== Report (PDF) <report>

#ui[Export report…] in the #ui[File] menu (Ctrl+P) writes a PDF report of the
session, on A4 pages. The report is not a certificate of conformity with any
standard.

#shot("pdf-export.png", [Example of the first page of an exported PDF report.],
width: 70%)

=== Choosing the contents

At the top, choose the kind of report:

- #ui[Compact]: the first page alone, with the project, the notes, the table of
  the runs, the positional evaluation and the comparison.
- #ui[Complete]: the first page, then each run with its Trends, its final state
  and its snapshots. This is how the dialog opens.
- #ui[Custom]: chosen by itself as soon as you change any box below.

#ui[Workshop letterhead] puts your workshop in the report (see @letterhead). It
is checked when the letterhead is in use, and no kind of report changes it.

The #ui[First page] section chooses what the first page shows:

#table(columns: (34%, 66%),
  table.header([Option], [What it includes]),
  [#ui[Include the owner]], [The owner's name in the project data, which is otherwise left out. No kind of report changes it.],
  [#ui[Notes of the project]], [The general notes of the project.],
  [#ui[Table of the runs]], [A summary of each run and its snapshots.],
  [#ui[Positional evaluation]], [For each run measured long enough in two or more positions (see @positional).],
  [#ui[Comparison of two runs]], [The runs #ui[Before] and #ui[After] side by side (see @compare). They are chosen among the runs checked under #ui[Runs], and the same run can't be on both sides. If #ui[Compare runs] is open, its runs are chosen; otherwise the last two. The comparison is kept together: if it does not fit on the first page, it starts the next one.],
)

The #ui[Runs] section lists the runs in the order recorded, with their length,
including the one being recorded. Unchecking a run leaves it out of the report,
also out of the first page. Under each run, the parts that have pages of their own:

#table(columns: (34%, 66%),
  table.header([Option], [What it includes]),
  [#ui[Trends]], [The statistics, the rate, amplitude and beat error graphs and the correlations, over the whole run.],
  [#ui[Final state]], [The real-time tab as it was when the run ended or the session was saved. For the run being recorded it is #ui[State when exporting].],
  [#ui[Snapshots]], [A menu with #ui[Check all], #ui[Uncheck all] and one check box for each snapshot of the run, which scrolls when there are many; the button shows how many are chosen.],
  [#ui[Current state]], [The real-time tab at the moment of exporting. Unchecked by default; not available without a valid measurement or while calibrating.],
  [#ui[Other snapshots (older files)]], [Snapshots from files saved before runs existed, if there are any.],
)

At the bottom, #ui[Colour] or #ui[Monochrome] (graphs in black and gray, for
printing), and the number of pages the report will have.

#shot("report-dialog.png", [The dialog that chooses the contents of the report.], width: 55%)

=== Layout

+ *First page:* the workshop's card (with a letterhead), the project details,
  the general notes and the table of the runs. For each run measured long
  enough in two or more positions, also its positional evaluation (see
  @positional).
+ *Each run*, in the order recorded, from a new page: its details, notes and
  Trends, then its final state and its snapshots, each on its own page.
+ *At the end:* the current state and the other snapshots.

Each measurement is shown with its own beat rate, lift angle and cal value. The
data is taken when you press #ui[Export], so the report shows one moment even if
the measurement goes on. Exporting never changes the session.

=== Workshop letterhead <letterhead>

#ui[Report letterhead…] in the #ui[Settings] menu sets your workshop's details for
the report:

- *On every page*, the header shows your logo and your company in place of the
  program's icon and name. The footer still says the report was made with
  tg-expert.
- *On the first page*, a card like a business card shows the logo, the company,
  the watchmaker's name, the address, the phone, the email and the tax ID.

Check #ui[Use my workshop's letterhead] to edit the details and use them.
Unchecked, the report has the program's own header again, and the details are kept,
greyed, for the next time you check it.

#shot("report-letterhead.png", [The workshop's details for the report.], width: 55%)

Fill in only what you want to show: empty fields are left out. The logo can be a
PNG, JPEG or SVG picture; a wide logo is fine. #ui[Choose…] keeps a copy of it with
the settings, so the original may be moved or deleted afterwards, and #ui[Remove]
takes it out. Nothing changes until #ui[Apply].

The letterhead belongs to you, not to a session: it is the same for every report,
and it is not saved in the session files. A monochrome report shows the logo in
greys. To export a report without it, uncheck #ui[Workshop letterhead] in the
export dialog.

=== Formatting the notes <report-notes>

The report understands this part of Markdown in the notes:

#table(columns: (46%, 54%),
  table.header([What you type], [What you get]),
  [A blank line], [A new paragraph. A single line break is kept.],
  [`#`, `##` or `###` at the start of a line], [A heading.],
  [`**bold**`], [Bold text.],
  [`*italic*` or `_italic_`], [Italic text.],
  [`-`, `*`, `+` or `1.` and a space, at the start of a line], [A list.],
)

Anything else is shown as you typed it.

== What a file contains

For each run and snapshot:

- its number, name and notes, and the position of a snapshot;
- when it was taken, or when the run started and ended;
- the rate, amplitude, beat error, beat rate, lift angle and cal value;
- the paperstrip, with its zoom and offset, and the averaged waveforms;
- for a run, its statistics and its Trend.

The file also has the project details and the general notes. It does not contain
the sound.

== Compatibility with other versions

*Opening older files.* Files saved by Tg, tg-timer and older versions of tg-expert
open in tg-expert. Some things may be missing or different:

- they have no project details, and may have no dates;
- snapshots without a run keep their name and come last in the tabs;
- snapshots saved with a Trend keep it; without one, the #ui[Trend] page shows a
  message;
- each #ui[Saved state] opens as a run;
- snapshots of a run saved without numbers are numbered in the order they were
  taken.

*Opening new files in older programs.* Older programs show a run as one more
snapshot and ignore what they don't know.

#note[If an older program saves the file again, the project details, the notes and
the Trend may be lost. Work on a copy.]

The watch is stored in the file as text. Opening a file never adds or changes a
saved watch.
