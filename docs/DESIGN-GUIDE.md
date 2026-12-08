# Design guide and modernisation plan

This guide says how tg-expert should look and the order in which to get
there. It is written for whoever does the work, person or Claude Code: read
it whole before the first change, then work one phase at a time.

It sits beside `docs/CODING-STYLE.md`, which still applies to every line.

---

## 1. Goals and non-goals

Goals:

- A cleaner, calmer main window: fewer visible controls, clear grouping,
  consistent spacing, rounded panels, a modern header bar.
- Dialogs that read as lists of settings, not grids of labels and combos.
- Follow the system light/dark theme for the chrome.
- End state: GTK 4, optionally libadwaita, without a big-bang rewrite.

Non-goals:

- No change to measurement, analysis, files (TGJ, CSV, PDF) or the CLI.
  `src/core/`, `src/cli/` and `src/ui/render/` keep their behaviour.
- No new features hidden inside a visual change.
- The instrument displays stay instruments: the black, high-contrast
  readouts, paper strip and waveforms keep their look and colours.

## 2. Design principles

1. **Instrument first.** The numbers and the paper strip are the product.
   Everything else gets quieter so they stand out.
2. **Show what is used during a measurement; tuck away the rest.** Watch,
   beat and lift angle are set once per watch; Record, Pause and Snapshot are
   used all the time. Lay out by frequency of use.
3. **One spacing scale, one radius, theme colours.** No ad-hoc pixel values,
   no hard-coded chrome colours (the drawings are the exception).
4. **Native before custom.** Prefer a standard widget or style class to new
   CSS; prefer new CSS to custom drawing.
5. **Every change is reversible and visible.** Each step ends with before and
   after screenshots.

## 3. Design tokens

### Spacing

| Token | Value | Use |
|---|---|---|
| `xs` | 3 px | Between linked controls (spin + its unit label) |
| `sm` | 6 px | Inside a group, between rows of a list |
| `md` | 12 px | Between groups, window and panel margins |
| `lg` | 18 px | Dialog content margins |
| `xl` | 24 px | Empty states, around large headings |

Define them as `#define TG_SPACE_SM 6` etc. in one header
(`src/ui/ui_style.h`) and use the names, never literals, in new or touched
code.

### Shape

- Corner radius: **8 px** for panels and cards, **6 px** for buttons and
  entries (GTK default is fine), **12 px** for dialog cards.
- Borders: 1 px, theme colour `@borders` (GTK 3) / `alpha(currentColor, .15)`
  (GTK 4). No drop shadows on panels.

### Colour

Chrome (windows, header bar, lists, buttons) uses theme colours only:

| Meaning | GTK 3 name | GTK 4 / libadwaita name |
|---|---|---|
| Window background | `@theme_bg_color` | `@window_bg_color` |
| Card / list background | `@theme_base_color` | `@card_bg_color` |
| Text | `@theme_fg_color` | `@window_fg_color` |
| Accent / selection | `@theme_selected_bg_color` | `@accent_bg_color` |
| Destructive | `@error_color` | `@destructive_bg_color` |

Instrument drawings (`src/ui/render/`, `output_panel.c`) keep their current
palette exactly, including the black background. Name the literal
`cairo_set_source_rgb(...)` values in `output_panel.c` (`COL_` constants
at its top, beside the existing ones), without changing any value.

Recording state colour: red (`@error_color` / `destructive-action`) on the
Record/Pause button only.

### Typography

- Readout values: keep the current drawn fonts and sizes.
- Panel captions ("Paper strip: beat timing over time", "Tic: averaged
  sound…"): style class `dim-label`, normal size, sentence case.
- Section headings in dialogs: `heading` class (GTK 4) or bold via CSS
  class `.tg-heading` (GTK 3).
- Labels in sentence case. Abbreviations stay as they are today
  (bph, L.A., B.E.) where the manual uses them.

### Icons

Symbolic icons only (`*-symbolic`), from the theme's standard names
(`media-record-symbolic`, `media-playback-pause-symbolic`,
`camera-photo-symbolic`, `open-menu-symbolic`, `audio-input-microphone-symbolic`,
`document-save-symbolic`). Check each one is shipped in the Windows and
macOS bundles (Adwaita icon theme) before using it. Icon-only buttons always
have a tooltip and an accessible name.

## 4. Component specifications

### 4.1 Main window

Target layout, top to bottom:

```
┌ Title bar of the system ─────────────────────────────────────────┐
│ File  Edit  View  Settings  Tools  Help                          │
├ Measurement bar (grouped, md spacing) ───────────────────────────┤
│ [● Pause] [Take Snapshot] [Listen LIVE] │ Watch [▾] BEAT L.A. │  │
│ Recording: … cal [±] │ Position [▾]                              │
├ Readouts (unchanged drawing, 8 px radius, md margin) ────────────┤
├ Paper strip panel │ [Waveforms | Trend | Correlations] panel ────┤
└──────────────────────────────────────────────────────────────────┘
```

- **Menu bar** (decision of 2026-12-07, replacing the header bar and the
  main menu button of the first version of this guide): most users are on
  Windows, where a menu bar at the top is what they expect; Alt+letter and
  F10 open its menus. The window keeps the system title bar. The menu is a
  GMenu model with window actions (phase 2), shown with
  `gtk_menu_bar_new_from_model()` (GTK 4:
  `gtk_popover_menu_bar_new_from_model()`).
- **Measurement bar**: first the recording group, the buttons used all the
  time: Record/Pause (`destructive-action` while recording,
  `suggested-action` while paused), Take snapshot, Listen LIVE. Then the
  controls of today's toolbar, grouped with `linked` boxes and short
  labels; the audio device label stays, dimmed (it opens the audio
  settings).
- **Readouts**: same drawing, inside a frame with 8 px radius and
  `md` margins.
- **Panels**: paper strip and the tab area become cards (`.tg-card`: base
  background, 1 px border, 8 px radius, `sm` padding). Their captions use
  `dim-label`.
- **Tabs**: Waveforms / Trend / Correlations use a `GtkStackSwitcher`
  (GTK 3 and 4) or `AdwViewSwitcher` (libadwaita). Run and snapshot tabs
  stay a `GtkNotebook` with close buttons, as today.
- **Paper strip buttons** (`<`, Clear, Center, −, 1x, +, `>`): one linked
  group of flat icon buttons with tooltips; Clear separated with `md` gap.

### 4.2 Dialogs

All settings dialogs (Audio settings, Algorithm, Calibration, Export
report, Guided measurement, Import recording, Positional):

- Content margin `lg`; rows grouped in a card with separators, one setting
  per row: label left, control right (GTK 3: `GtkListBox` with
  `.tg-boxed-list`; GTK 4 + libadwaita: `AdwPreferencesGroup` with
  `AdwComboRow`, `AdwSpinRow`, `AdwSwitchRow`, `AdwActionRow`).
- Explanatory text below the group, `dim-label`, wrapped, max ~70 chars wide.
- One primary action, styled `suggested-action`; Close/Cancel plain.
  Destructive confirmations ("Discard unsaved session?") use
  `destructive-action` on the destructive button.
- Settings that apply immediately need no OK button: only Close.

### 4.3 Notices and errors

- Non-blocking notices (saved, exported, break longer than 10 min) become
  in-window toasts or an info bar, not modal dialogs.
- Errors that need a decision stay modal, with the message first and the
  technical detail in a secondary line.

### 4.4 Notes panel

Keep the overlay behaviour; give it the card style and the `md` padding;
the grip uses `@borders` and the accent colour on hover (as today).

### 4.5 Empty and waiting states

When there is no signal, show a centered status message over the readouts
area ("Waiting for a ticking watch" + one line of advice), `xl` spacing,
instead of empty numbers.

## 5. Where styles live

- One stylesheet: `src/ui/style.css`, compiled into a GResource
  (`src/ui/tg-expert.gresource.xml`) and loaded once at start-up by a single
  function `ui_style_init()` in `src/ui/ui_style.c`.
- Move the three inline CSS strings there (`interface_menu.c`
  `apply_compact_css`, `notes_panel.c` `apply_panel_css`,
  `algorithm_dialog.c` highlight provider) and delete the inline versions.
- Custom classes are prefixed `tg-` (`.tg-card`, `.tg-heading`,
  `.tg-boxed-list`, `.tg-readouts`).
- If the GResource step complicates the Windows build, embed the file as a
  C string generated at build time; do not hand-copy CSS into C.

---

## 6. Plan

Work in phases. Each phase is one branch and one pull request, made of
small commits that each build and pass the tests. Do not start a phase
before the previous one is merged.

### Phase 0 — Baseline (½ day)

1. Capture the main window, every dialog and every tab and save them under
   `docs/design/before/`. On Windows use `docs/manual/make_screenshots.py`;
   on Linux, `tools/design/screenshot.sh` runs the program under Xvfb with a
   synthetic recording (`tools/design/ticks.py`).
2. Record the current counts in `docs/design/PROGRESS.md`:
   `gtk_dialog_run` (30), `gtk_menu*` (57), `gtk_box_pack*` (146),
   `gtk_container_add` (24), `gtk_widget_show_all` (23),
   `gtk_widget_destroy` (45), `gtk_combo_box_text*` (50).
   Update the table at the end of every later phase.

### Phase 1 — Visual refresh on GTK 3 (1–2 weeks)

Goal: most of the visual gain with no port.

1. Add `ui_style.h` (tokens), `ui_style.c` and `style.css`; move the inline
   CSS there (section 5).
2. Header bar and primary menu (4.1). Keep every accelerator; check
   them all by hand.
3. Measurement bar regrouping; move the device label (4.1).
4. Cards around readouts, paper strip and tab area; captions `dim-label`.
5. Stack switcher for Waveforms / Trend / Correlations.
6. Paper strip button row.
7. Dialogs, one commit per dialog, starting with Audio settings (4.2).
8. Name the literal drawing colours in `output_panel.c` (no value changes).
9. Screenshots into `docs/design/after-phase1/`; update the manual images
   that changed and the text that names moved controls (EN, ES, DE).

### Phase 2 — Prepare for GTK 4 while still on GTK 3 (1–2 weeks) — done

See `docs/design/PROGRESS.md` for what was done and what phase 3 inherits.

These changes work on GTK 3 and are the hard part of the port, so they are
done and tested first, while the app still builds as today.

1. **Replace every `gtk_dialog_run`** (30) with a non-blocking dialog:
   `gtk_window_present` + a `"response"` handler. Code after the old call
   moves into the handler. One commit per call site or per file, starting
   with `interface_session.c` (14). Watch for code that relied on the
   blocking call (state changing while the dialog is open, unsaved-changes
   flows): add a test where `tests/` can reach it.
2. **Menus to `GMenu` + `GAction`** (57 `gtk_menu*`): actions in the
   `app.`/`win.` groups, accelerators via `gtk_application_set_accels_for_action`,
   context menus via `gtk_popover_new_from_model`.
3. **Stop relying on `gtk_widget_show_all`**: show widgets explicitly where
   they are created (in GTK 4 widgets are visible by default).
4. **Destroy with `gtk_widget_destroy` only on toplevels**; for children,
   remove them from the parent.
5. **Drawing**: keep the `"draw"` handlers thin wrappers that call a
   function `(GtkWidget*, cairo_t*, int width, int height, gpointer)`, the
   signature of GTK 4's draw func.
6. **Events**: isolate the `button-press`/`key-press`/`motion-notify`
   handlers so each one only translates the event and calls a plain function.
7. Compile with `-DGDK_DISABLE_DEPRECATED -DGTK_DISABLE_DEPRECATED` in a
   CI job and fix what it reports.

### Phase 3 — Switch to GTK 4 (1–2 weeks)

1. `configure.ac`: `gtk4` instead of `gtk+-3.0`; BUILDING.md, CI, Debian,
   MSI (`mingw-w64-ucrt-x86_64-gtk4`) and macOS (`brew install gtk4`) packaging.
2. Mechanical renames: `gtk_box_pack_*` → `gtk_box_append` (+ `hexpand`/
   `vexpand`/`halign`), `gtk_container_add` → type-specific setters,
   `gtk_window_set_position` removed, `gdk_screen` → `gdk_display`.
3. Drawing areas: `gtk_drawing_area_set_draw_func` calling the Phase 2
   functions.
4. Events: `GtkGestureClick`, `GtkEventControllerKey`,
   `GtkEventControllerMotion`.
5. File choosers: `GtkFileDialog` (async).
6. Combo boxes: `GtkDropDown` with a `GtkStringList`.
7. Stylesheet: rename theme colours (section 3) and load with
   `gtk_style_context_add_provider_for_display`.
8. Run every dialog and flow by hand on Windows, Linux and macOS; compare
   with the Phase 1 screenshots; regression corpus must still pass.

### Phase 4 — libadwaita (optional, 1 week)

Decide first: libadwaita gives the GNOME look on every platform, including
Windows and macOS, and adds a dependency to all three packages. If that is
accepted:

1. `AdwApplication`, `AdwApplicationWindow`, `AdwViewSwitcher`. Whether
   libadwaita keeps the menu bar (it can: `AdwToolbarView` with a
   `GtkPopoverMenuBar` as top bar) is to be decided then.
2. Dialogs to `AdwPreferencesDialog` / `AdwAlertDialog`; notices to
   `AdwToast`.
3. Readouts and panels keep their drawings; cards use `.card`.
4. Dark mode via `AdwStyleManager` (follow system, with a choice in
   Settings).

---

## 7. Rules for Claude Code

- Read this file, `docs/CODING-STYLE.md` and `docs/quality/PLAN.md` first.
- Work on a branch named `design/phase-N-short-name`; never commit to the
  default branch.
- One logical change per commit. Formatting changes in their own commit.
- After every commit: `make`, `make test-run`, `make format-check`,
  `make lint`. Before the pull request also `make check-metrics` and the
  regression corpus in `tests/corpus`.
- Do not change `src/core/`, `src/cli/` or the output of `src/ui/render/`.
  If a visual change seems to need it, stop and ask.
- Every new user-visible string goes through `_()` and into `po/`.
- Keep keyboard shortcuts, menu item names and the manual in step; when a
  control moves, update the three manual languages.
- Do not invent icons or depend on icons not present in the Windows/macOS
  bundles.
- If something in this guide conflicts with what the code needs, follow the
  code, note the conflict in `docs/design/PROGRESS.md` and ask.
- End each phase with screenshots and the updated counts table.

## 8. Definition of done (per phase)

- [ ] Builds on Windows (MSYS2), Linux and macOS.
- [ ] `make test-run`, lint, format and metrics pass; regression corpus
      unchanged (99 pass, 4 FAIL (ref), 0 fail).
- [ ] Every dialog opened and closed; every menu item and shortcut tried.
- [ ] Light and dark system themes checked.
- [ ] Screenshots before/after committed; manual updated where needed.
- [ ] `CHANGELOG.md` entry.
