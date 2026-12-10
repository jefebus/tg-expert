# Design guide

This guide describes the design of tg-expert and the direction for future
interface work. The application uses GTK 4.

It sits beside `docs/CODING-STYLE.md`, which still applies to every line.

---

## 1. Goals and non-goals

Goals:

- A cleaner, calmer main window: fewer visible controls, clear grouping,
  consistent spacing, rounded panels and a menu bar.
- Dialogs that read as lists of settings, not grids of labels and combos.
- Follow the system light/dark theme for the chrome.
- Support GTK 4.8 and later; libadwaita is not a current dependency.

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
- Borders: 1 px, theme colour `@borders`. No drop shadows on panels.

### Colour

Chrome (windows, menu bar, lists, buttons) uses theme colours:

The GTK 4 stylesheet currently uses `@theme_bg_color`, `@theme_base_color`,
`@borders` and `@theme_selected_bg_color`. Do not assume that libadwaita
colour names are available.

Instrument drawings (`src/ui/render/`, `output_panel.c`) keep their current
palette, including the black background. Use the named `COL_` constants
in `output_panel.c` where applicable, without changing their values in a
visual refresh.

Recording state colour: red (`@error_color` / `destructive-action`) on the
Record/Pause button only.

### Typography

- Readout values: keep the current drawn fonts and sizes.
- Panel captions ("Paper strip: beat timing over time", "Tic: averaged
  sound…"): style class `dim-label`, normal size, sentence case.
- Section headings in dialogs: the `.tg-heading` class.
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
  GMenu model with window actions, shown with
  `gtk_popover_menu_bar_new_from_model()`.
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
- **Tabs**: Waveforms / Trend / Correlations use a `GtkStackSwitcher`.
  Run and snapshot tabs stay a `GtkNotebook` with close buttons.
- **Paper strip buttons** (`<`, Clear, Center, −, 1x, +, `>`): one linked
  group of flat icon buttons with tooltips; Clear separated with `md` gap.

### 4.2 Dialogs

All settings dialogs (Audio settings, Algorithm, Calibration, Export
report, Guided measurement, Import recording, Positional):

- Content margin `lg`; rows grouped in a card with separators, one setting
  per row: label left, control right (`GtkListBox` with `.tg-boxed-list`).
- Explanatory text below the group, `dim-label`, wrapped, max ~70 chars wide.
- One primary action, styled `suggested-action`; Close/Cancel plain.
  Destructive confirmations ("Discard unsaved session?") use
  `destructive-action` on the destructive button.
- Settings that apply immediately need no OK button: only Close.
- Dialogs are non-blocking: use `tg_dialog_open()` and handle the answer in
  a callback. Keep any needed data alive while the dialog is open.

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
- Custom classes are prefixed `tg-` (`.tg-card`, `.tg-heading`,
  `.tg-boxed-list`, `.tg-instrument`); keep existing class names consistent.

---

## 6. GTK 4 compatibility

The application has been visually refreshed and ported to GTK 4. Some
design goals above remain future work; libadwaita has not been adopted.

- GTK 4.8 is the minimum: `configure.ac` and `make lint-deprecated` check
  against that API. Do not use APIs added in GTK 4.10, such as
  `GtkFileDialog`, without first raising the minimum and updating packaging.
- Existing `GtkDialog`, `GtkFileChooserDialog` and `GtkComboBoxText` uses
  remain compatible with 4.8, although later GTK releases deprecate them.
- `src/ui/ui_gtk.h` provides GTK 4 helpers for packing, removing children,
  drawing and other operations. Use a function with the correct callback
  signature; remove a child from its parent rather than destroying it as
  a window.
- Use drawing-area draw functions and GTK 4 event controllers for new
  drawing and input handling.

---

## 7. Working on the interface

- Read this file, `docs/CODING-STYLE.md` and `docs/quality/PLAN.md` first.
- Keep formatting changes separate from changes of behaviour.
- Run the relevant tests and checks (`make test-run`, `make format-check`,
  `make lint`, `make check-metrics`); use the regression corpus when available.
- A visual change should not alter the behaviour of `src/core/`, `src/cli/`
  or the instrument drawings.
- Every new user-visible string goes through `_()` and into `po/`.
- Keep keyboard shortcuts, menu item names and the manual in step; when a
  control moves, update the three manual languages.
- Do not invent icons or depend on icons not present in the Windows/macOS
  bundles.
- Check visual changes with screenshots and update the manual images when
  appropriate.

## 8. Review checklist

- [ ] Relevant tests and quality checks pass.
- [ ] Affected dialogs, menus and shortcuts work.
- [ ] Light and dark themes and supported platforms are checked as appropriate.
- [ ] Manual, translations and changelog are updated where needed.
