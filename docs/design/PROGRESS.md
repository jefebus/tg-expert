# Design work: progress

The plan is in `docs/DESIGN-GUIDE.md`. This file records what each phase did,
what is left and the conflicts found on the way.

## Counts of the GTK 3 calls that the port changes

Occurrences in `src/ui` (`grep -oE '<call>\('`), the same count before and
after each phase.

| Call | Before phase 1 | After phase 1 |
|---|---:|---:|
| `gtk_dialog_run` | 30 | 30 |
| `gtk_menu*` | 57 | 59 |
| `gtk_box_pack_*` | 160 | 174 |
| `gtk_container_add` | 26 | 28 |
| `gtk_widget_show_all` | 23 | 23 |
| `gtk_widget_destroy` | 43 | 43 |
| `gtk_combo_box_text*` | 53 | 53 |

Phase 1 adds a few packing calls (the new groups and cards); phase 2 is the
one that brings these numbers down.

## Phase 0: baseline (done)

- `docs/design/before/main-window.png`: the main window before phase 1,
  on Linux (`tools/design/screenshot.sh`).
- `tools/design/ticks.py`: a synthetic recording of a 28800 bph watch
  (+5 s/d), so that screenshots have readings without a microphone.

## Phase 1: visual refresh on GTK 3 (done, except the points below)

Done:

1. One stylesheet, `src/ui/style.css`, compiled into the program as a
   GResource and loaded by `ui_style_init()`. The three inline CSS strings
   are gone. `ui_style.h`: spacing scale, class names and small helpers.
2. Header bar: Record/Pause (red while recording, accent colour while
   paused), Take Snapshot, Listen LIVE and the main menu (F10). The title
   names the session; the subtitle the watch, bph and lift angle.
   Shortcuts (Ctrl+N, O, S, Shift+S, E, P, Q, F1, Ctrl+Space) unchanged and
   tested; mnemonics work inside the main menu.
3. Measurement bar: the saved watch joined to its save and delete buttons,
   dimmed labels.
4. Readouts, paper strip, waveforms, Trend, correlations and the algorithm
   graphs in black rounded frames; titles as dimmed captions.
5. Waveforms / Trend / Correlations: they already were a stack switcher.
6. Paper strip buttons in three groups with icons and tooltips.
7. Dialogs: Audio settings and Import recording as cards of rows; Export
   report, Positional evaluation and Guided measurement with the new
   margins, headings and dimmed notes; main actions suggested, Discard and
   Delete destructive.
8. Literal drawing colours of `output_panel.c` named (values unchanged).
9. Screenshots in `docs/design/after-phase1/`; manual text (en, es, de)
   updated for the header bar, the measurement bar and the main menu;
   translations (es, de) of the 8 new strings.

Left for later (not blocking phase 2):

- Algorithm configuration keeps its notebook and grid layout: it is the
  largest dialog and is better rebuilt once, in GTK 4, as preference pages.
- Saved watch, Calibration, Correct watch or lift angle and the message
  dialogs keep their layout (they are short).
- The manual screenshots (`docs/manual/images`) are taken on Windows with
  `docs/manual/make_screenshots.py`; they must be taken again. The script
  now walks the main menu instead of the menu bar (F10, Home, Down to the
  menu, Right, Down to the item); this was checked on Linux with the same
  key sequence, not on Windows.
- Not tried on Windows or macOS: the header bar draws its own window frame
  there (client-side decorations). Check that the window moves, resizes,
  maximises and snaps as before.
- The regression corpus (`tests/corpus`) was not run: it needs the public
  recordings. No file of `src/core` or `src/cli` changed.

Checks run on Linux (GTK 3.24.41): `make`, `make test-run` (all pass),
`make format-check`, `make lint-gcc`, `make check-headers`,
`make check-metrics`. `make lint-cppcheck` (cppcheck 2.13) reports one
finding that is already on master (`algorithm_dialog.c:209`,
arrayIndexThenCheck); the CI's cppcheck may not.

## Conflicts with the guide

- Guide 4.1 asked for Listen LIVE as an icon-only toggle. It keeps its text
  next to the icon: the manual and users know it by that name.
- Guide 4.1 asked to move the audio device label out of the measurement
  bar. It stays, dimmed: it is also the button that opens the audio
  settings and it says when a recording is the input.
- Guide 3 asked for the named colours in `render.h`; they are at the top of
  `output_panel.c`, with the other colours of that file.
- Mnemonics of the old menu bar (Alt+F, Alt+E, ...) no longer open a menu
  directly: F10 opens the main menu and the mnemonics work inside it.
