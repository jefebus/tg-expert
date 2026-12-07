# Design work: progress

The plan is in `docs/DESIGN-GUIDE.md`. This file records what each phase did,
what is left and the conflicts found on the way.

## Counts of the GTK 3 calls that the port changes

Occurrences in `src/ui` (`grep -oE '<call>\('`), the same count before and
after each phase.

| Call | Before phase 1 | After phase 1 | After phase 2 | After phase 3 |
|---|---:|---:|---:|---:|
| `gtk_dialog_run` | 30 | 30 | 0 | 0 |
| `gtk_menu*` (GtkMenu, GtkMenuItem) | 57 | 59 | 0 | 0 |
| `gtk_box_pack_*` | 160 | 174 | 174 | 0 (`tg_box_pack`) |
| `gtk_container_add` | 26 | 28 | 28 | 0 (`tg_container_add`) |
| `gtk_widget_show_all` | 23 | 23 | 0 (22 `tg_show_all`) | 0 |
| `gtk_widget_destroy` | 43 | 43 | 13 (windows only) | 0 (`gtk_window_destroy`) |
| `gtk_combo_box_text*` | 53 | 53 | 53 | 50 (kept, see phase 3) |
| `"draw"` handlers | 12 | 12 | 0 (`tg_set_draw_func`) | 0 |
| `GdkEvent*` in handlers | 10 | 10 | 10 (thin wrappers) | 0 (event controllers) |

Phase 1 adds a few packing calls (the new groups and cards). Phase 2 removes
what GTK 4 cannot do at all; the mechanical renames (`gtk_box_pack_*`,
`gtk_container_add`, `gtk_combo_box_text*`) are phase 3. `gtk_menu*` counts
only GtkMenu and GtkMenuItem; the 3 `gtk_menu_button_*` calls exist in GTK 4.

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

## Phase 2: prepare for GTK 4 on GTK 3 (done)

Branch `uiredesign-phase2`, from `uiredesign`.

1. No `gtk_dialog_run` left. `src/ui/ui_dialog.c`: `tg_dialog_open()` shows
   a dialog and calls back with the answer (and the dialog, to read its
   widgets); `tg_dialog_keep_open()` for a dialog that stays open when the
   input is not valid; `tg_message()` for messages. The application is held
   while a dialog is open. What a dialog acts on (a tab, the Save watch
   dialog) is held with a reference until the answer.
2. The chains of questions of the session answer in callbacks
   (`session_done`): unsaved changes, Save, Save as, the file chooser and
   the question before replacing a file, New session, Open session (also
   Open recent and the command line), the watch of a session with
   measurements, Export data and Export report, Quit and closing the window.
3. Menus: a GMenu model and window actions (`win.save`...), accelerators of
   the application. Disabled actions grey out their entry and shortcut.
   Ctrl+Space is `win.snapshot`, F10 `win.main-menu`. The menu looks as
   before (a GtkMenu built from the model).
4. `src/ui/ui_gtk.h`: what the port changes in one place
   (`tg_set_draw_func`, `tg_show_all`, `tg_keep_hidden`, `tg_remove`).
5. Drawing functions have the signature of GTK 4's draw functions.
6. Mouse and keyboard handlers only pass a position or a key on to plain
   functions.
7. `make lint` includes `lint-deprecated`: every file compiles with GTK's,
   GDK's and GLib's deprecated API hidden.
8. Fixed on the way (also on `uiredesign`): the title of the header bar
   showed "tg-expert" after opening a session.

Tested on Linux under Xvfb: quit with unsaved changes (Cancel, Save, Save
as), Save as over an existing file, Export data, Export report, New session
(Discard), Open session (dialog, command line, Open recent), Import
recording, Save watch (replace or not), Delete watch, change of watch with
measurements (Cancel), delete a snapshot from its tab, Edit > Correct
watch, choosing and clearing a range of the Trend, the notes panel from
View, calibration locks in the menu, Ctrl+Space, Ctrl+P, F10. `make
test-run`, `format-check`, `lint-gcc`, `lint-deprecated`, `check-headers`,
`check-metrics` pass.

Lost:

- The tooltips of some menu entries (Import recording, Export data, Export
  report, Delete run or snapshot, Correct watch, Start calibration, Guided
  measurement, Positional evaluation, User manual): GMenu entries have no
  tooltips, in GTK 3 or GTK 4. Their texts were removed from the
  translations. The calibration explanation is still in the calibration
  instructions panel.

For phase 3:

- `delete-event` handlers (`delete_event`, `window_delete`,
  `file_player_delete`) become `close-request`.
- `gtk_menu_button_set_use_popover(FALSE)` goes: GTK 4 shows the same model
  as a popover menu.
- Dialogs: GtkDialog is deprecated in GTK 4.10 but works; GtkMessageDialog
  too. `tg_dialog_open()` keeps working on the "response" signal.

## Menu bar instead of header bar (2026-12-07, on `uiredesign-phase2`)

Decision: most users are on Windows and expect a menu bar at the top. The
header bar and the main menu button of phase 1 are gone: the window has the
system title bar, then the menu bar (built from the same GMenu model, so
shortcuts, the calibration locks and Open recent are unchanged; Alt+letter
and F10 open the menus again), then the measurement bar, which starts with
Record/Pause, Take Snapshot and Listen LIVE. Edit > Delete selected range
follows the selection of the Trend with each refresh of the window.
`make_screenshots.py` walks the menu bar again, as on master. The manual is
updated at the end (its text still describes the header bar of phase 1).

## Phase 3: GTK 4 (2026-12-07, on `uiredesign-phase3`)

GTK 4.8 is the minimum, so that Debian 12 builds it: `configure.ac` sets
`GDK_VERSION_MIN_REQUIRED` and `GDK_VERSION_MAX_ALLOWED` to 4.8, and
`make lint-deprecated` keeps the code to that API. GtkComboBoxText, GtkDialog,
GtkMessageDialog, GtkFileChooserDialog and GtkInfoBar are deprecated in 4.10
but work in every GTK 4; replacing them (GtkDropDown, GtkAlertDialog,
GtkFileDialog) needs 4.10 and is left for a later step.

`ui_gtk.h` gives the GTK 3 idioms their GTK 4 equivalents, so most of the
port was a rename: `tg_box_pack` (expand and fill as before; expand is set
on the child explicitly, as GTK 4 propagates it), `tg_container_add`,
`tg_remove` (a notebook page is removed through the notebook), `tg_show_all`,
`tg_button_set_icon_label`, `tg_toggle_get`/`set` (radio buttons are grouped
check buttons), `tg_queue_draw_tree` (GTK 4 does not redraw the drawing areas
of a container queued for drawing).

Other changes: drag gestures for the Trend selection and the notes grip, a
key controller for Escape on the Trend; the menu bar is a
GtkPopoverMenuBar from the same model; the CSV format of Export data is a
choice of the file chooser; the recording player no longer takes the keyboard
from the main window (`present` of the main window); the About logo is a
texture; the manual opens with `g_app_info_launch_default_for_uri`.

Checked under Xvfb (Adwaita): main window and readouts, menus (F10, Alt+F),
Ctrl+Space, export report and data (PDF, CSV), audio settings, algorithm
configuration, calibration, guided measurement, positional evaluation,
Trend selection and Escape, notes panel and its grip, deleting a tab, save
and open sessions, save watch, quit with unsaved changes. Tests, format,
`lint-gcc`, `lint-deprecated`, `check-headers` and `check-metrics` pass;
`lint-cppcheck` has only the finding of master (`algorithm_dialog.c:209`).

Packaging: Debian (`libgtk-4-dev`, the .deb built and checked), Windows
(`tg-expert_resources` with the GTK 4 libraries; `make_msi_resources.sh` adds
the DLLs they load with `ldd`), macOS (`gtk4`), CI.

Left to check on the real systems:

- Windows: build the MSI in MSYS2 and run it; the list of icons and
  translations (`?` lines are optional). The third-party notices
  (`packaging/third-party`) still list GTK 3 and must be collected again
  with `collect_msi_notices.sh` for the GTK 4 runtime (graphene, gtk4...).
- macOS: the app bundle with Homebrew's gtk4.
- The measurement bar wraps to two rows below about 1500 px wide (GTK 4
  widgets are a little wider); it wrapped before too, at a smaller width.

## Conflicts with the guide

- Guide 4.1 asked for Listen LIVE as an icon-only toggle. It keeps its text
  next to the icon: the manual and users know it by that name.
- Guide 4.1 asked to move the audio device label out of the measurement
  bar. It stays, dimmed: it is also the button that opens the audio
  settings and it says when a recording is the input.
- Guide 3 asked for the named colours in `render.h`; they are at the top of
  `output_panel.c`, with the other colours of that file.
- (Phase 1 only) Mnemonics of the menu bar no longer opened a menu
  directly; solved by going back to a menu bar.
