# Changelog

## Unreleased

### Fixed

- Windows: Help > Manual (F1) opened the browser at "c/Program%20Files/…"
  instead of the manual when Edge was the viewer of PDF files. The manual is
  now opened by the shell, as a double click in Explorer does.

## 0.15.0

### Added

- Audio settings: the input level shows the peaks, which a tick has far above
  its average: a bar that falls back quickly, and a mark at the highest peak
  that stays a moment and then descends slowly; the highest of the last 5
  seconds; and CLIP, lit for a few seconds when a sample reaches full scale,
  with the clipped samples of the last 5 seconds. The bar turns amber over −12 dBFS and red
  over −6 dBFS, to leave room for louder positions.
  
- Audio settings: the System input level, the input volume of the microphone
  in the sound settings of Windows (WASAPI), macOS (Core Audio) or Linux
  (PulseAudio or PipeWire, in builds with libpulse), and Adjust, which always
  starts at 50 % and halves the interval between the highest level under
  −12 dBFS and the lowest over it, whatever the curve of the system, until they
  are 2 % apart: the same watch ends at the same level. It says why when it
  cannot.

- Tools > Compare runs… puts two runs side by side, before and after a service
  or a regulation: by position, from the positional evaluation of each, and
  over the whole run, with the mean of the positions and the largest difference
  between them. Each value reads before → after (change), in green when it got
  better and in red when it got worse. The run being recorded can be compared
  too. The report can include the comparison on its first page.

- Tools > Power reserve test… records the watch, fully wound, in one position
  until it stops, with the running time in large figures and, if the nominal
  reserve is given, about how much is left. The stop is confirmed after 5
  minutes without beats, so a short loss of the signal does not end the test,
  and the test goes on by itself if the beats come again. The results give the
  running time against the nominal reserve; rate, amplitude and beat error at
  the start, around 24 hours and at the end; the isochronism from 0 to 24 h;
  the mean rate and the time gained or lost; the amplitude change per hour;
  and when the amplitude fell below 200 and 180 degrees. Finish puts them in
  the notes of the run and marks the stop on its Trend.

- Edit > Combine runs… joins two closed runs: the readings of the second go
  right after those of the first, in a single run with its number and name, so
  that a position measured again in a run of its own completes the evaluation
  by positions of the rest. A mark shows where the second starts; its notes,
  marks and snapshots go with it, and its amplitudes are recalculated if it
  was measured with another lift angle. Runs of different beat rates cannot be
  combined.

- Marks of events on the Trend: Mark in the measurement bar, Edit > Mark an
  event… (Ctrl+M) or the button under the graphs of the real-time Trend page marks
  an adjustment (regulator, stud), winding or a note, with an optional text,
  while a run is recorded or paused; the run is paused while the dialog is open,
  so the mark and what follows it meet. The graphs show them as dotted lines, the
  Trend page gives the averages since the last mark, and after an adjustment
  or winding the readings settle again. They are saved in the session (older
  versions ignore them), shown in the PDF report, exported in a new last column
  of the data, and deleted with a range of the Trend that holds them.

- The session is saved automatically every 2 minutes while it has unsaved
  changes, or records a run before it has a file, to a recovery file in the settings folder; its own file is not
  touched. If the program does not close normally (a crash, a power cut), the
  next start offers to recover it, with its file and its changes unsaved.

- While a run is open, also while paused, the computer does not go to sleep
  (the display may still turn off).

- Before a change of setting, or Reset, would delete a Trend of 10 minutes or
  more of the run being recorded, the program asks: close the run first (it is
  kept in its tab), delete the Trend, or cancel.

### Changed

- Mark is beside the position in the top bar, and no longer under the graphs
  of the Trend page. Edit > Mark an event… (Ctrl+M) stays.

- Compare runs is a table: under the time, the rate, the amplitude and the
  beat error, the columns Before, After and Change, with the figures aligned.
  The rate has one more column, Closer to 0: from +10 to −3 s/d the change is
  −13 and the rate is 7 closer to 0. Only what says better or worse is
  coloured: Closer to 0 for the rate, the change for the amplitude and the beat
  error. The comparison on the first page of the PDF report has the same
  columns but the time, which the positional evaluation already gives, with ▲
  and ▼ for printing in grey.

- Calibration: the dashed lines of the paperstrip take the slope of the
  provisional estimate once there is one, so the reference ticks run parallel
  to them, and a line under the estimate says which way the sound card runs:
  a negative cal value makes the quartz ticks lean as a watch that gains. The
  estimate reads "≈ −1.7" instead of "~-1.7", which looked like two tildes.

- The last step of the guided measurement has Save session and Export
  report… besides Close. The first of them pressed closes the run into its
  tab, so that it is saved and reported as a closed run, and the window stays
  open with the evaluation until it is closed.

- The Export report dialog is reorganised. At the top, Compact (the first page
  alone), Complete (everything) or Custom, which any change below selects.
  Then what the first page shows: the owner, the notes of the project, the
  table of the runs, the positional evaluation and the comparison. Then the
  runs in the order recorded, with their length, each with Trends, Final state
  and a menu of its snapshots. At the bottom, colour or monochrome and the
  number of pages of the report. A run with none of its parts chosen still
  counts on the first page. The menu of the snapshots has Check all and Uncheck all and
  scrolls when there are many. Before and After offer only the runs checked,
  and never the same run on both sides. The comparison of two runs is no
  longer split between two pages.

- Pause no longer ends the run. It keeps the run open without recording
  readings, and Record goes on with the same run and Trend after the settling
  time; the Trend shows the pause as a gap. The new Stop button, next to
  Record/Pause, ends the run and moves it to its tab, as Pause did before. The
  real-time tab shows "Real time ❚❚ Run 2" while paused and "Real time ■
  stopped" when no run is open.
- Tools > Guided measurement… can be paused while a position settles or is
  measured, with Pause in its window or in the measurement bar: the time of the
  position stops and what was measured is kept. Continue, or Record, goes on
  with the same position after its settling time. Before, the countdown went on
  with whatever readings came during an interruption.
- New pictures of the watch positions, which can be told apart at a glance: in
  DU and DD the watch lies on a table, in the others it is upright. They are in
  the manual, in the position selector and in Tools > Guided measurement….
- The interface uses GTK 4 (4.8 or later). The Debian package depends on
  libgtk-4-1, and the Windows installer bundles GTK 4.
- New look of the main window: the menu bar, then a measurement bar that
  starts with Record/Pause, Take Snapshot and Listen LIVE; the readouts and
  the graphs in rounded black panels with their titles above them; the
  paper strip buttons in groups with icons.
- The tic and toc waveforms no longer jump sideways: 0 ms is the mean of the
  falls detected so far, and the amplitude scale starts there too. The
  measurements do not change.
- The tables of the Trend page take less height: their lines are closer and, if
  the window is wide enough, they are side by side. The graphs are taller.
- Export data asks for the CSV format in the file chooser.
- Audio settings and Import recording show one setting per row, in groups.
- The main action of a dialog is highlighted; Discard and Delete are shown
  in red.

## 0.14.0

### Added

- Tools > Positional evaluation… checks the positions of the Trend against
  the COSC criteria (ISO 3159), for orientation only. It is also in the PDF
  report.
- Tools > Guided measurement… leads through 2, 3, 5 or 6 positions in one
  run, with settling and timed measurement, and ends with the positional
  evaluation.
- Edit > Correct watch or lift angle… fixes runs and snapshots measured with
  the wrong watch or lift angle and recalculates their amplitudes.
- Edit > Delete selected range cuts a range out of the Trend: drag over the
  graphs and choose it. It removes the selected readings (or silence), joins
  the parts on either side and recomputes the statistics.

### Changed

- Menus are grouped by purpose: editing actions are in Edit, the notes panel
  is in View, and related measurement tools are separated in Tools.
- Calibration can also be stopped directly from its instructions panel,
  below the provisional estimate.
- The Trend keeps the tic and toc amplitudes of each position.
- The Trend page scrolls instead of hiding its graphs when they do not fit.
- The setting of BEAT that detects the beat rate is called `auto` in every
  language. `tg-expert-cli --bph` takes `auto` too; `guess` still works.
- B.E. and s/d are written the same in every language.
- Run tabs no longer show a position in their title; snapshots still do.
- New pictures of the watch positions, which can be told apart at a glance: in
  DU and DD the watch lies on a table, in the others it is upright. They are in
  the manual, in the position selector and in Tools > Guided measurement….
- The interface uses GTK 4 (4.8 or later). The Debian package depends on
  libgtk-4-1, and the Windows installer bundles GTK 4.
- New look of the main window: the menu bar, then a measurement bar that
  starts with Record/Pause, Take Snapshot and Listen LIVE; the readouts and
  the graphs in rounded black panels with their titles above them; the
  paper strip buttons in groups with icons.
- The tic and toc waveforms no longer jump sideways: 0 ms is the mean of the
  falls detected so far, and the amplitude scale starts there too. The
  measurements do not change.
- The tables of the Trend page take less height: their lines are closer and, if
  the window is wide enough, they are side by side. The graphs are taller.
- Export data asks for the CSV format in the file chooser.
- Audio settings and Import recording show one setting per row, in groups.
- The main action of a dialog is highlighted; Discard and Delete are shown
  in red.

### Fixed

- Tic and toc keep their polarity through brief signal loss and ambiguous
  phase estimates, preventing them from swapping places.
- In the PDF report, the amplitudes of tic and toc and the legend of the
  waveforms fit in their place.

### Development

- The source is reorganised into the analysis (`src/core`), the command line
  (`src/cli`), the window (`src/ui`) and its drawing (`src/ui/render`), with
  one header per module and the analysis free of window code.
- Quality tooling: a coding guide with `make format`, `make lint`,
  `make check-headers`, complexity metrics, coverage, AddressSanitizer and
  Valgrind runs, and a CI workflow that checks them all.
- `make screenshots` makes the screenshots of the manual in each language.
- More tests, including the audio devices on a simulated PortAudio, the
  settings file and the sessions. Memory errors found in reading damaged
  `.tgj` files were fixed.

### Compatibility

- `.tgj` files also store the tic and toc amplitudes of each reading. Older
  files open without them, and older versions ignore them.

## 0.13.0

### Added

- Import a WAV or FLAC recording with File > Import recording… and analyse it
  as live sound. Choose the channel, the watch (or its bph and lift angle)
  and the calibration of the sound card it was recorded with. A floating
  Recording player plays, pauses and restarts it, shows its progress and
  closes it. Max speed analyses it as fast as the computer allows, with the
  same results, and `--max-speed` does the same from the command line.
- A run made from a recording is named after the file, and its notes say
  which file it came from. Times in the run and the Trend are times in the
  recording.
- Delete runs and snapshots from the session, including those opened from a
  file, with Edit > Delete run or snapshot…, the delete button next to the
  name field, or the ✕ on the tab. tg-expert asks first and says how many
  snapshots go with a run.
- File > Open recent lists the last four sessions opened or saved.
- `tg-expert-cli` analyses a WAV or FLAC recording from the command line,
  without the window, an audio device or waiting for real time. It prints
  the mean, standard deviation, minimum and maximum of the rate, amplitude
  and beat error of the whole recording and how much of it had a good
  signal, using the same analysis and Trend rules as tg-expert and the
  settings of `tg-expert.ini`. `--tgj` also saves the recording as a session
  with one run. `--settling` overrides the settling time of the program,
  `--progress` and `-q` show or hide the progress line, and `--diagnose`
  says why cycles had no amplitude. It is installed on Windows, Linux and
  macOS, with a man page.
- The tic and toc amplitudes are shown separately: after the mean in the
  results bar and the PDF report, as `244° (246/242)`, as two rows under the
  amplitude in the Trend table and in the summary of `tg-expert-cli`, and in
  the title of the Trend amplitude graph.
- The tic and toc waveforms can show how the amplitude was measured: the
  smoothed waveform the detector uses (green), the last detection threshold
  tried, and an arrow over the lift time with its length in ms and the
  amplitude of that beat.
- Opening Algorithm configuration… shows the stages of the live analysis in
  the panel: raw audio, filters, noise suppression, envelope, folded
  waveform, amplitude smoothing, threshold, lift interval and
  autocorrelation, with a time window and a position slider. It replaces the
  Debug page of the waveforms.
- Four new amplitude settings: the smoothing strength (85 % by default) and,
  among the expert settings, the final pulse group threshold (75 %), and the
  silence after an isolated onset sound and the shortest onset sound, which
  decide when a sound before the beat is skipped.
- The manual, in English, Spanish and German, and the downloads are on the
  web at https://jefebus.github.io/tg-expert/.

### Changed

- The amplitude is measured more robustly. Amplitudes and beat errors can
  differ slightly from those of 0.12.0.
  - The lift time ends at the first maximum of the final pulse of the beat,
    not at the beat reference. tg-expert compares the strongest pulse groups
    of the tic and the toc that can end a lift time between the minimum
    amplitude and 360°, and uses the pair whose amplitudes agree best. This
    finds the amplitude when the final pulse is quieter than the impulse
    sound before it, as on some Patek Philippe 324 recordings, and when it
    has a double maximum.
  - The lift starts at the unlocking: a short unlocking sound is no longer
    merged with the impulse after it (less smoothing), and a short sound
    alone before the beat, followed by a silence, is no longer taken for the
    start of the lift. This also gives a more accurate beat error.
  - Noise before a beat is not taken for its final pulse, and lift pulses
    that would give an impossible beat error are refused.
- The ✕ on a run or snapshot tab now deletes it after asking, the same as the
  delete button. Runs and measurements opened from a file have it too.
  Nothing is renumbered, and the file on disk changes only when you save.
- The analysis of each cycle uses several processor cores, which shortens it
  for live input as well as for recordings.
- Each Trend reading analyses the sound that ends at an exact multiple of 2 s of
  the input, whatever the pace of the analysis. A recording gives the same
  Trend, value for value, played in real time, at maximum speed or with
  `tg-expert-cli`, and live readings no longer depend on the load of the
  computer. Maximum speed and `tg-expert-cli` analyse once per reading, about
  twice as fast as before.
- Beat error is shown with two decimals (0.05 ms) in the results bar, the
  Trend page and the PDF report.
- In Algorithm configuration, the help and the default value of a setting
  are shown when you hover over it or give it the focus.
- The disclaimer of the PDF report is in the footer of its first page.

### Compatibility

- New snapshots also save the smoothed waveform and the end of the lift
  time of each beat. Snapshots saved before do not show the green curve.
  Sessions with deleted runs or snapshots open in older versions as usual.
- The list of recent sessions is kept in a new `[recent]` group of
  `tg-expert.ini`. Older versions ignore it.

## 0.12.0

### Added

- Build a macOS packages for Macs.
- Record separate measurement runs in one session—for example, before and
  after an adjustment. Each run has its own Trend graphs. You can name runs
  and snapshots, and snapshots stay grouped with the run they came from.
- Keep a job reference, last service date and general notes with the session.
  Add separate notes to individual runs and snapshots.
- Export an A4 PDF report from File > Export report… (Ctrl+P). Choose which
  runs and snapshots to include, print in colour or monochrome, and include
  the owner's name only if you choose to.

### Changed

- Switching audio systems refreshes the available input devices and selects
  that system's default input and a supported sample rate.
- Save now keeps the whole session in one `.tgj` file, including watch
  details, runs, snapshots and notes. Reopened sessions start paused, and
  tg-expert warns you before discarding unsaved changes.
- A menu bar replaces the old menu button. Calibration is under Tools, and
  the user manual is under Help (F1).
- Graphs now show gaps where readings go off scale instead of plotting them
  at the edge. Narrow pulses are easier to see in the waveform display.

### Fixed

- Waveform folding now uses the fractional beat period to prevent timing
  drift. Fixed out-of-bounds reads when wrapping amplitude waveform indices.

### Compatibility

- Existing `.tgj` files still open. Older versions may show runs as ordinary
  snapshots and may lose new session details if you save the file again
  from an older version.

## 0.11.0

Changes since 0.10.0:

### Added

- Live input listening through a selected audio output.
- A beat-error graph alongside the rate and amplitude Trend graphs.
- Trend export to portable or localized CSV, including recorded positions, validity and measurement settings.
- A configurable settling period after a position change. 
- Correlation scatter plots for rate, amplitude and beat error
- An algorithm configuration dialog with defaults, advanced and expert controls.
- A provisional calibration estimate that can be explicitly accepted when stopping calibration early.

### Changed

- Added more detailed feedback about measurement detection status.

### Compatibility

- Existing `.tgj` files remain supported. New Trend data may include settling markers and whether the algorithm was customized; older versions ignore these fields.

## 0.10.0

Spanish and German localization, expanded documentation, and improvements to
the paperstrip and long-term statistics.

### Added

- Spanish and German translations of the interface, including menus, dialogs,
  tooltips, panel titles, paperstrip legends and the Trend page. The language
  follows the system settings.
- User manuals in Spanish and German. "User manual" opens the manual in the
  preferred language when available, falling back to English.
- Illustrated manual chapter on the Swiss lever escapement: its mechanical
  phases, acoustic pulses, and how tg-expert derives rate, beat error and
  amplitude. Includes guidance on measurement reliability and the limits of
  interpreting the waveform.
- Paperstrip wrapping: dots crossing either vertical margin reappear at the
  opposite margin. The wrap interval follows the current millisecond scale
  and zoom, with duplicate dots near the margins where needed. Center
  continues to put the newest beat in the middle.

### Changed

- The paperstrip Y mark increases and decreases by 1 s with + and -, and by
  10 s with the page keys. Finer values can still be entered manually.
- The Y mark and Y window labels now show their unit, seconds.
- Manuals share a redesigned layout with consistent colors, tables,
  headings, note boxes and page footers.
- Expanded documentation on sound-card calibration, installation, language
  selection, saving measurements and Trend behavior in automatic bph mode.
- Manual version numbers are taken automatically from the project version.
- The Windows installer includes all three manuals, each with its own Start
  menu shortcut, plus Spanish and German interface translations.
- With Typst available, `make manual` builds all three manuals and
  `make install` installs them.
- Added gettext translation build and maintenance support. Builds without
  `msgfmt` remain available in English; Windows installer builds require
  the translation catalogs.

### Fixed

- With bph set to "guess", short-lived changes in the detected beat rate no
  longer erase the Trend statistics, for example while turning the watch
  or during a weak signal. Those readings are excluded. A different guessed
  beat rate must persist for one minute before restarting the recording.

### Compatibility

- No changes to the snapshot or configuration file formats.
- Existing `.tgj` files from Tg, tg-timer and tg-expert remain supported.
- Numbers continue to use a point as the decimal separator in every
  language. Results-table headers, position codes and calibration status
  indicators remain in English.

## 0.9.0

First release under the name tg-expert.

### Added

- Audio settings dialog, with selection of the audio system (host API),
  input device and sample rate, and an input level meter.
- Saved watch presets (bph and lift angle), stored in the configuration file.
- Watch position of snapshots (DU, DD, CU, CD, CL, CR), selectable before or
  after taking the snapshot, shown in the tab title and saved in `.tgj` files.
  Older versions ignore the new field.
- Trend page with per-position statistics and positional error. Trend data is
  saved in `.tgj` files.
- Calibration: "Start/Stop calibration" menu item with a tooltip.
  Instructions replace the waveform panels while calibrating, and the
  settings and menu are locked until it ends.
- User manual (PDF), opened with "User manual" in the menu. The Windows
  installer includes it, with a Start menu shortcut. `make install` installs
  it in the documentation folder when Typst is available. Without the PDF,
  the menu item opens the releases page.
- Paperstrip Y mark and Y window settings.
- Ctrl+Space takes a snapshot.
- Tooltip for the light algorithm.
- Titles on all panels, and a ms time axis on the full-period panel.
- Audio status feedback, and a free bph estimate (marked with ~) when the
  selected bph doesn't match the signal.

### Changed

- Top bar grouped into watch (preset, bph, lift angle), audio (input, rate,
  cal) and snapshot controls.
- Results bar reworked to resemble hardware timegraphers.
- Color scheme and axis labels reworked for clarity.
- Paperstrip reworked: inverted direction, stable rate guide lines, legends,
  fixed width, new zoom levels, a shared ms and amplitude grid, and larger
  dots.
- Audio errors are reported as single, clear messages.
- The program, package, configuration file (`tg-expert.ini`), window title,
  man page (`tg-expert.1`) and Windows installer use the name tg-expert. The
  installer has its own identity and installs next to tg-timer.
- The configuration file starts fresh. Settings from `tg-timer.ini` are not
  imported.
- Removed the Travis CI configuration.

### Fixed

- Crash when capturing at 96 kHz.
- Slope of the rate lines on the paperstrip.
- The Trend statistics no longer reset when the watch is turned to another
  position.

### Compatibility

- `.tgj` files from Tg and tg-timer open unchanged.

## 0.8.0

Maintenance and backport release (tg-timer) focused on usability,
reliability and packaging.

- Added paperstrip zoom controls with improved centering and shift behavior.
- Added tic/toc-aware event rendering and amplitude history overlay.
- Added top-bar audio input device selector and sample-rate selector.
- Added automatic runtime fallback to 44.1 kHz when the selected rate is
  unsupported.
- Improved low-bph handling using a bph-aware period guard.
- Extended snapshot persistence for trace zoom, tic/toc metadata and
  amplitude history. Existing snapshots remain supported.
- The configuration persists `audio_device` and `audio_rate`.
- Hardened the Windows MSI packaging script with prerequisite checks and
  automatic WXS generation.
