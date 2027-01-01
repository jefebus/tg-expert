# tg-expert software quality plan

Status: in progress, paused after phase 4 (the CI blocks). Date: 2026-12-04. Branch: `quality/phase-0-baseline`.

## 0. Where we are

| Phase | What | State |
|---|---|---|
| 0 | Baseline: `tools/metrics.py`, thresholds, exception list | done |
| 1 | Coding guide, `.clang-format`, `make format`, the formatting commit | done |
| 1b | `make lint` clean (gcc `-Werror`, cppcheck) | done |
| 2 | ASan/UBSan, Valgrind, coverage in `quality.yml` | done; green in CI |
| 2b | Coverage by file (serializer, cli, render, audio) | partly done, see 0.2 |
| 3 | One header per module, `make check-headers` | done; glib is still in the core headers |
| 4 | Core, drawing and UI separated, in folders | done, see 0.1 |
| 5 | Comments and Doxygen | not started |
| 6 | Three components (lib, cli, ui) | not started |
| 7 | Gates in CI | partly done: no job has `continue-on-error`, see 0.1 |

Everything above was compiled, linted and run on MSYS2 (`make test-run`) except what
section 0.2 lists. The tables of phases 0 to 2 below say "written, not run": that was
true when they were written; they are kept as the record of what each phase built.

**The layout now** (phase 4):

| Folder | What | Notes |
|---|---|---|
| `src/core` | analysis, measurement data, files, settings, session logic | no widgets, but it still uses glib types and `struct main_window` in `config.c`, `algorithm_settings.c` and `session.c` |
| `src/core/audio.c` | the PortAudio adapter | still in the core; it goes out with the lib (phase 6) |
| `src/cli` | `cli.c` | links the core only |
| `src/ui` | the window, its dialogs, the output panel | `interface.c` is split in seven files (`interface_*.c`); what they share is in `interface_internal.h`. `main()` is alone in `main.c`, so that the tests link the rest |
| `src/ui/render` | drawing from the data alone, the PDF report | uses cairo, not GTK widgets, except `correlations.c` |
| `src/tg.h` | umbrella header | every `.c` still includes it |

**What phase 4 built:** `error()` with a handler, `format_duration()` and
`watch_position_*` in the core; `algorithm_settings.c` split (settings in the core,
dialog in the UI); `audio.c` split in three (`audio_analysis.c`, `audio_input.c`, and
the PortAudio adapter `audio.c`); the logic of runs, snapshots, sessions and watches
taken out of `interface.c` (`measurement.c`, `session.c`, `config.c`); the tests link the
real files and `tests/stubs.c` is gone. New tests: `audio_push`, `audio_device` (on a
fake PortAudio), `measurement`, `config`, and `test_state()` in `session_file`.
Then `interface.c` was split by topic into `interface_watch.c` (saved watches),
`interface_tabs.c` (the tabs), `interface_session.c` (new, open, save, recent files, CSV),
`interface_runs.c` (Record/Pause, delete, lift angle), `interface_file_player.c` (a
recording as the input) and `interface_menu.c` (menus, About, `init_main_window()`);
`interface.c` keeps the computing thread, the timers and the top-bar controls. The
functions that cross files lost their `static` and are declared in the internal
`interface_internal.h` (they keep their names: none exists elsewhere). `testing` and
`print_debug()` are defined once, in `src/core/debug.c`.

### 0.1 What is left, by phase

**Phase 4, loose ends**

1. Complexity: done. No function is over the thresholds and
   `tools/quality/complexity-exceptions.txt` is empty, see 0.4.
2. Tests that `#include` the `.c` of what they test (`algo`, `audio`, `computer`,
   `session`, `cli`, `correlations`, `output_panel`, `algorithm_settings`): make the
   functions they reach `extern` with a prefix, or test through the public interface.
3. `src/core/audio.c` to its own folder (`src/capture`) when phase 6 starts.
4. The functions of `interface_internal.h` are global names now (`watch_select`,
   `session_open`, `run_close`...). When the UI gets its own library, give them the
   prefix `interface_`.

**Phase 3, loose end:** remove glib from the headers of the core (`gint64` to `int64_t`,
`gchar` to `char`, `GQueue` and `GKeyFile` hidden behind the `.c`) and make each `.c`
include only the headers it uses, until `src/tg.h` can be removed.

**Phase 5: comments and Doxygen.** `Doxyfile`, `make doc`, `@brief`/`@param`/`@return`
on the headers of the core first (they were written for humans; many comments already
exist and need the format, not rewriting), then the CLI, then the UI. Target 15 to 25 %
comments in the core.

**Phase 6: three components.** `libtgcore.a` (static, internal) with `src/core` minus the
PortAudio adapter; `tg-expert-cli` links only the lib; `tg-expert` links the lib, the
adapter and the UI. Needs the glib types out of the core headers and `struct main_window`
out of `config.c`, `algorithm_settings.c` and `session.c` (they take the settings file or
the values, not the window). Update `.deb`, macOS and Windows packaging and `quality.yml`.

**Phase 7: gates in CI.** Done: `continue-on-error` removed from the lint step, ASan and
Valgrind; `check-metrics`, `format-check`, lint, coverage minimums and the memory jobs all
block. Left: the corpus steps (they need the corpus in the repository), a Doxygen job when
phase 5 has a `make doc`, and running the workflow on pushes to the default branch if
that is wanted (today: tags and by hand).

### 0.2 What is left of phase 2b (coverage)

| Item | State |
|---|---|
| `audio_file.c`: open, pause, position, read errors | needs a short FLAC fixture (only WAV is exercised) |
| `computer.c`: calibration path (`compute_update_cal`, `compute_events_cal`, `copy_calibration_estimate`) | **done**: `tests/ui_recording.c` plays a quartz clock and checks the value |
| `config.c`: `load_config()` | not tested: it reads the user's folder; make the path a parameter |
| The window and its dialogs | **done**: `tests/ui_*.c` run the whole program on a fake sound card and answer its dialogs (`tests/ui_harness.h`). `ui` went from 39.5 % to 96.7 % (MSYS2, 7 December 2026), no file under 90 %. Left, in `render`: the tooltip and the position selector of `correlations.c` (85 %) |
| Raise `min_coverage` in `tools/quality/thresholds.json` | raised to `core` 91, `render` 95, `ui` 95 and `cli` 92, one point under the measurement (92.9, 96.9, 96.8 and 93.6 %; MSYS2, 8 December 2026); to be checked in the next CI run |
| `audio.c` measured apart | `tests/audio_device` exists; check its number in the next coverage run |

### 0.3 Housekeeping before merging the branch

1. Regenerate `docs/quality/baseline.md` with `make metrics` (the file layout changed).
2. Done: the temporary `push: branches: quality/**` trigger and every `continue-on-error`
   are out of `quality.yml`. The workflow now runs on tags and by hand only: GitHub lists
   a `workflow_dispatch` workflow when it is on the default branch, so after merging,
   run it from Actions > Quality > Run workflow.
3. Corpus steps in CI (`WITH_CORPUS: 1`, `make cli-valgrind`) once the corpus is committed.
4. Delete the stray `lint.log` and `format-check.log`; set
   `git config blame.ignoreRevsFile .git-blame-ignore-revs` (the formatting commit and
   the move of phase 4 are in it).
5. `tools/setup-msys2.sh` (the list of packages) is still not written.
6. Check `make dist` and the `.deb` build: they use `TG_HDRS` and the new folders, and were
   not run after phase 4.

### 0.4 The complexity loop (2027-01-01, branch `quality/complexity-loop`)

| | Before | After |
|---|---|---|
| Functions over a threshold | 78 (82 entries in the exception list) | 0 (empty list) |
| Complexity over 15 | 58 | 0 |
| Complexity over 30 | 21 | 0 |
| Highest complexity | 108 | 15 |

The functions were split without changing what they do. Besides the tests, each part
was compared with the code it replaced:

| Part | Comparison | Result |
|---|---|---|
| `serializer.c` | the same mutated session files read by both (840000) | identical until the fix below |
| `algo.c` | amplitude of 80000 random waveforms, 320000 calibrations, every bit | identical |
| `tg-expert-cli` | 80 outputs on synthetic and real recordings | identical |
| `trend.c` | 5000 random runs | identical |
| `render/*.c` | pixels of random graphs; PDF bytes of 600 random reports | identical |
| `src/ui` | every widget, menu, action and shortcut of the window and its dialogs | identical |

Three faults found on the way, all older than the branch, were fixed in their own
commits, with tests and a line in `CHANGELOG.md`:

- the statistics of the Trend left out the beat error when there are no separate
  amplitudes of tic and toc;
- a damaged session file with lists of different lengths was read past the end of the
  shorter one;
- between two analyses of the live input, `track_beats()` looked for the latest beats
  in half a second of memory that had not been written (found by Valgrind).

Seen and left as they are:

- `eat_object()` (`serializer.c`) calls itself for each level of a nested object it
  does not know, without a limit: a file made on purpose could use up the stack.
- A reading of a session file that is not a number (rate, amplitude, beat error, lift
  angle) passes the checks of its range.
- `computing_thread()` reads `recompute` without its lock.
- The height reserved for the amplitude rows of the Trend looks only at the statistics,
  not at the reading of the moment.

## 1. Goals

1. Split the code better into `.c` files and separate the UI from the rest.
2. Several `.h` files, each with its own use.
3. A healthy ratio of comment lines to code lines.
4. One coding guide, applied the same way everywhere.
5. Measure test coverage.
6. Measure cyclomatic complexity, callers and callees per function.
7. Doxygen documentation of functions, arguments and return values.
8. Memory verification (leaks, invalid accesses, undefined behaviour).
9. Three components: lib (algorithms), cli and ui.

## 2. Decisions taken

| Topic | Decision |
|---|---|
| Lib | Internal: no public API and no stable ABI. Only `tg-expert` and `tg-expert-cli` use it. |
| Lib contents | Algorithms, no rendering. No GTK, no cairo, no PortAudio in its interface. |
| Rendering (cairo, PDF) | Lives in the GUI. The CLI does not render. |
| Main environment | Windows with MSYS2. Linux (WSL and CI) for what MSYS2 does not offer, such as Valgrind. |
| Complexity | Threshold of 15 per function. |
| Tracking | This document. |
| Language | Documents under `docs/quality/` and the coding guide are in English, like the rest of the repository documentation. |
| PortAudio capture | Stays out of the lib (the CLI already works without an audio device). |
| Lib linking | Static. |
| Heavy and Linux-only tools | Run in GitHub Actions, not in the development environment (section 10). |

## 3. Target architecture

```
libtgcore  (algorithms, no GUI, no rendering)
   ^   ^
   |   |
tg-expert-cli      tg-expert (GUI: GTK, cairo, rendering, PDF, dialogs)
```

Dependency rules:

- The lib does not include GTK, cairo or window headers. Its headers do not use glib types either (`gint64` becomes `int64_t`).
- The lib does not call the UI. The calls that used to need `tests/stubs.c` are gone (phase 4: `error_set_handler()`, `algorithm_settings_save()` returning `*changed`); only `tests/stubs_output.c` (two combo boxes of the output panel) is left.
- The CLI depends only on the lib.
- The UI depends on the lib and contains the rendering.

### File layout (the folders exist since phase 4; the lib is still a folder, not a library)

| Component | Directory | Current files |
|---|---|---|
| Lib | `src/core/` | `algo`, `algorithm_settings` (the settings part), `audio` (the analysis part), `audio_clock`, `audio_file`, `computer`, `config`, `trend`, `session`, `serializer`, `positional`, `guided` |
| CLI | `src/cli/` | `cli` |
| UI | `src/ui/` | `interface`, `*_dialog`, `notes_panel`, `output_panel`, `audio_settings`, the dialog part of `algorithm_settings` |
| UI (rendering) | `src/ui/render/` | `render`, `correlations`, `paperstrip_render`, `waveform_render`, `trend_render`, `report` |

Delicate points:

- `audio.c` mixes PortAudio capture and analysis. The analysis goes to the lib; the capture stays as an adapter outside it.
- `report.c`, `positional.c` and `guided.c` may mix calculation with drawing. Calculation goes to the lib, drawing to the UI.
- `interface.c` is the candidate to split by topic.

### Headers

`src/tg.h` is split and stays for a while as a compatibility header that includes the others.

| Header | Contents |
|---|---|
| `tg_config.h` | build constants, paths, BPH, lift angle and calibration ranges |
| `debug.h` | the `debug()` macro and `print_debug` |
| `algo.h` | algorithm parameters, `processing_buffers`, calibration, trace |
| `audio.h` | PortAudio: devices, monitor, capture |
| `audio_clock.h` | the signal clock |
| `audio_file.h` | WAV and FLAC reading |
| `trend.h`, `session.h`, `serializer.h`, `positional.h`, `guided.h` | one per module |

Rules: each `.c` includes only what it uses, and each header compiles on its own (`make check-headers`).

## 4. Tools and environment

| Need | Tool | Where |
|---|---|---|
| Coverage | `gcov` plus `gcovr` (HTML report and summary) | MSYS2 UCRT64 and CI |
| Complexity, length, parameters | `tools/metrics.py` (standard library only) | everywhere |
| Callers and callees | `tools/metrics.py` | everywhere |
| Formatting | `clang-format` | MSYS2 and CI |
| Static analysis | `cppcheck`, and later `clang-tidy` | MSYS2 and CI |
| Documentation | `doxygen` plus `graphviz` | MSYS2 and CI |
| Memory | see section 5 | MSYS2, WSL and CI |

The tools are installed with `pacman` in MSYS2. A `tools/setup-msys2.sh` script that lists the packages to reproduce the environment is planned and not written yet.

## 5. Memory verification

Valgrind does not work on Windows, so several tools are combined:

| Tool | What it detects | Environment | Use |
|---|---|---|---|
| AddressSanitizer and UBSan (`-fsanitize=address,undefined`) | overflows, use after free, undefined behaviour | MSYS2 CLANG64 (the MSYS2 gcc has no ASan) and Linux | `make test-asan`: tests and CLI on the corpus |
| Valgrind (`make valgrind` already exists) | leaks, uninitialised reads | WSL or Linux CI | tests and CLI with `.valgrind.supp`; the GUI is tried by hand |
| Dr. Memory | leaks and invalid accesses in the Windows executable | native Windows | optional, for the CLI and the tests |
| `-fanalyzer` and `cppcheck` | faults detectable without running | MSYS2 | part of `make lint` |

Rules:

- The tests of the core and the CLI must finish clean with ASan/UBSan and with Valgrind. This is a quality gate from phase 2.
- GTK and fontconfig leaks are documented in `.valgrind.supp` and do not hide leaks of our own.
- LeakSanitizer does not exist on Windows; leaks are looked at with Valgrind on Linux.
- It runs with the `tests/corpus` corpus, to exercise the algorithm with real audio.

## 6. Phases

Every phase ends with `make test-run` and the regression corpus green. Refactorings do not change behaviour.

### Phase 0. Baseline (without touching the code)

- `tools/metrics.py` producing a report with:
  - code, comment and blank lines, and the ratio, per file;
  - complexity, length and parameters per function;
  - callers and callees per function;
  - library coupling per file and calls between components;
  - the most complex function and the largest files.
- `make coverage` and `make metrics` targets.
- Cleaning generated files (`.o`, `.exe`, logs) from the tree and reviewing `.gitignore`.
- The first ASan/UBSan and Valgrind pass moves to phase 2, where the `make` targets to run them are.
- Result: `docs/quality/baseline.md`.
- The baseline is used to review the thresholds and the file layout of section 3.

**Status (branch `quality/phase-0-baseline`)**

| Deliverable | Status |
|---|---|
| `tools/metrics.py` (metrics, callers, coupling, `--check`) | done and run: `docs/quality/baseline.md` |
| `tools/quality/thresholds.json` and `complexity-exceptions.txt` (82 functions) | done |
| `make metrics`, `make check-metrics`, `make quality` | written; `check-metrics` needed a rename of a variable (automake reserves the `_PYTHON` suffix) |
| `tools/coverage.sh`, `make coverage` | written, not run (needs gcovr) |
| `.github/workflows/quality.yml` (metrics, coverage, windows-smoke) | written, not launched |
| ASan/UBSan and Valgrind | moved to phase 2 |

**Baseline findings that affect the plan**

- `algorithm_settings.c` is classified as `core` but it is a GTK dialog (223 GTK symbols) mixed with the loading and saving of settings. It has to be split: settings in the lib, dialog in the UI.
- The core depends on the UI in a few places: `error()`, `request_algorithm_restart()`, `algorithm_dialog_state_changed()`, `format_duration()` (in `output_panel.c`) and `watch_position_label()`. They are the list of callbacks of phase 4. `error()` is defined in both `cli.c` and `interface.c`.
- `tg.h` is included by all 26 files of `src/`. 10 tests include a `.c` of `src/`.
- Complexity: 61 functions exceed 15 and 82 exceed some threshold. The worst: `scan_snapshot` (104), `render_paperstrip` (95), `render_trend` (71), `start_portaudio` (65), `render_beat` (64).
- Comment ratio: 16 % overall; `serializer.c` at 5 % and `algorithm_settings.c` at 3 % are far below the rest of the core (`algo.c` 44 %).
- `interface.c` holds 3883 lines of code and 187 functions.

### Phase 1. Coding guide and automation

- `docs/CODING-STYLE.md`, written from what the code already does.
- `.clang-format`, `.editorconfig`.
- `make format`, `make format-check` and `make lint` (`gcc -Wall -Wextra` and `cppcheck`). `-fanalyzer` is added once the existing warnings are clean.
- Complete reformatting in a single isolated commit.
- Thresholds: complexity ≤ 15, function ≤ 100 lines, ≤ 6 parameters. Existing functions above them go in an exception list that can only shrink.

**Status (branch `quality/phase-0-baseline`, which carries on with phase 1)**

| Deliverable | Status |
|---|---|
| `docs/CODING-STYLE.md` | written |
| `.clang-format`, `.editorconfig` | written; clang-format runs with them on MSYS2 MINGW64 |
| `make format-check` | done: the first trial (column limit 100) gave 4298 differences in 30 files; the code was then formatted with `ColumnLimit: 0` |
| Reformatting commit `727e794` and `.git-blame-ignore-revs` | **done** |
| `audio_settings_open` | the formatting made it 101 lines (limit 100); added to the exception list, which now has 83 entries |
| `tests/correlations.c`, `tests/trend_be_ranges.c` | were stale (positional initializers of `struct trend_sample` after `tic_amp`/`toc_amp` were added); now use named fields. Unrelated to formatting |
| `make format`, `make lint`, `lint-gcc`, `lint-cppcheck` | written, not run |
| `format-lint` job in `quality.yml` | written; it reports, it does not block |
| `.gitignore` | fixed: it ignored `.github/`, `.clang-format` and `.editorconfig` (the `.*` rule) |
| Mass reformatting | **pending**: done by the maintainer on MSYS2, in an isolated commit |

Style decisions taken from what the code already does: tabs of 8, `if(` without a space, the function brace on its own line, `case` at the level of `switch`, `struct x` without `typedef`, translatable strings not split and comments not reflowed. The first trial with a column limit of 100 re-wrapped declarations, split hand-grouped enumerations into one value per line and broke macros with trailing comments, so the formatter does not wrap (`ColumnLimit: 0`): it keeps the author's line breaks and only normalises spaces, indentation and braces. About 100 columns remains the guideline for line breaks made by hand. The inherited code in `algo.c` and `audio.c` uses `if (`; the formatter unifies it to `if(`, the majority style (confirmed by the maintainer).

The differences found are almost all spacing in the inherited code (`a+1` to `a + 1`, `float* x` to `float *x`, `if (` to `if(`, spaces after commas and in initializer braces). The largest changes are in `interface.c`, `output_panel.c` and `algo.c`.

How to close the phase:

1. Commit the work in progress on its own, then the quality tooling on its own, so that the tree is clean.
2. Measure: `make format-check > format-check.log 2>&1; grep -c "error:" format-check.log` (clang-format reports each difference as `error:` because of `--Werror`).
3. `make format`, then `make test-run` and a full build. If behaviour changes, the formatting is the suspect.
4. Check that the translations do not break: the `TRANSLATORS` comments must stay right before their string (regenerate the `.pot`).
5. One commit, "Format all sources with clang-format", with nothing else.
6. Add its hash to `.git-blame-ignore-revs` and enable it with `git config blame.ignoreRevsFile .git-blame-ignore-revs`.
7. Remove `continue-on-error` from `format-check` in `quality.yml`.

### Phase 1b. Lint cleanup

Closes phase 1: `make lint` must be clean before the next phase, so that from then on any new warning is a regression and the job can block.

**Measured** (`make lint` on MSYS2 MINGW64, after the formatting commit):

| Source | Count | What it is |
|---|---|---|
| gcc `-Wall -Wextra` | 7 | 3 `-Wcast-function-type`, 2 `-Wunused-parameter`, 1 `-Wparentheses`, 1 `-Wunused-variable` |
| cppcheck, third party | 10 | `dr_wav.h` and `dr_flac.h`: **suppressed** (done) |
| cppcheck, tool configuration | 4 | 3 `syntaxError` (`GLIB_CHECK_VERSION`, `CAIRO_VERSION_ENCODE` unknown to cppcheck) and 1 `unknownMacro` (`VERSION`): **solved** with `tools/quality/cppcheck-defs.h` (done, to be confirmed by running `make lint`) |
| cppcheck, unchecked `malloc` | 163 | `nullPointerOutOfMemory` and `ctunullpointerOutOfMemory`. They come from only **4 allocation sites**, repeated once per use of the pointer: `pb_clone()` (`algo.c:295`), `snapshot_clone()` (`computer.c:37`), the main window (`interface.c:4289`) and `init_output_panel()` (`output_panel.c:1368`) |
| cppcheck, `alloca` | 2 | `interface.c:59` (`error()`) and `interface.c:1494` (`image_from_file()`) |
| cppcheck, `nullPointer` | 1 | `interface.c:1548`: `panel_to_close` used without the check the block above has |

`make lint` now prints one line per finding (`--template`), instead of the long call chains that made `lint.log` 113 KB.

**Steps**, one commit each, with `make test-run` green between them:

1. **Tool configuration** (done, confirmed by a second `make lint`): suppressions for `dr_*.h`, `cppcheck-defs.h`, short template. Only the items below remained.
2. **gcc warnings** (7, no behaviour change):
   - `cli.c:296`: add the parentheses that state the evaluation order already in force.
   - `cli.c:747`: `argc` and `argv` of `main()` are unused in the MSYS2 build; mark them with `UNUSED()`.
   - `interface.c:1352`: remove the unused variable `op`.
   - the 3 `(GtkCallback)gtk_widget_destroy` casts (`guided_dialog.c:454`, `interface.c:2861`, `positional_dialog.c:238`): calling a function through an incompatible pointer type is undefined behaviour in C. Replace them with one helper that empties a container (`gtk_container_foreach()` with a function of the right type), shared by the three.
3. **`alloca`** (2): `error()` uses `g_strdup_vprintf()`; `image_from_file()` uses `g_build_filename()`. Both free what they allocate.
4. **`nullPointer`** (1): `interface.c:1548`, add the missing `panel_to_close &&`. Check first that the case can happen; if it cannot, the guard still makes the code say so.
5. **Allocation failure policy** (the 163 findings): needs a decision, see below.
6. **Make it strict**: `CPPCHECK_EXIT=1` and `LINTFLAGS=-Werror` become the defaults of `make lint`. `continue-on-error` stays in the lint step of `quality.yml` until one run on Ubuntu is green.

**Status**: steps 2 to 6 are written and not yet compiled or run. Decision taken: option A.

| Step | What changed |
|---|---|
| 2 | `cli.c` (parentheses, `UNUSED(argc/argv)`), `interface.c` (unused `op`), new `container_clear()` in `interface.c` used by `interface.c`, `positional_dialog.c` and `guided_dialog.c` |
| 3 | `error()` uses `g_strdup_vprintf()`; `image_from_file()` uses `g_build_filename()` |
| 4 | `make_tab_label()`: `panel_to_close &&` added |
| 5 | `tg_malloc()`, `tg_calloc()`, `tg_strdup()` in `tg.h` (`static inline`, no new file). Used in `setup_buffers()`, `pb_clone()`, `setup_cal_data()` (`algo.c`), `snapshot_clone()` (`computer.c`), the main window (`interface.c`), `init_output_panel()` and `load_config()`. Left as they were on purpose: the checked allocations of `start_computer()`, `audio.c`, `serializer.c` and the CLI, the `fftwf_malloc()` calls and the optional `g_try_malloc()` ones |
| 6 | `make lint` strict by default, and it checks every file before failing |

**Decision needed for step 5.** The code is not uniform: `start_computer()`, `audio.c` and `main()` of the CLI check every allocation and recover, while `snapshot_clone()`, `pb_clone()`, the window constructors and most of `serializer.c` do not. The options:

| Option | What it means | For | Against |
|---|---|---|---|
| A. Abort on failure | One small function pair, `tg_malloc()` and `tg_strdup()`, that print a message and exit if the allocation fails; used in the 4 sites and in the other unchecked ones | Small, predictable, pairs with plain `free()`. Fits a GUI that cannot do anything useful when memory is gone. No glib needed, so it also fits the future lib | Not recoverable: a damaged recording file that asks for a huge size would abort instead of being refused. `serializer.c` must keep checking those (they already do in places) |
| B. Check and propagate | Every caller of `snapshot_clone()`, `pb_clone()`, `init_output_panel()` handles `NULL` | Fully recoverable | More than 20 call sites to change and test; most of them have nothing sensible to do |
| C. Suppress | Inline `cppcheck-suppress` at the 4 sites | Zero risk | Hides the problem; the list of unchecked sites keeps growing |

Recommendation: **A** for allocations of fixed, small size (structures), and **keep explicit checks** wherever the size comes from a file or the user (serializer, device lists). Document it in `docs/CODING-STYLE.md`. In the lib (phase 6) the wrappers live in the core, without glib.

Exit criteria: `make lint` prints nothing on MSYS2 and in CI, `make test-run` is green and `make check-metrics` passes.

### Phase 2. Memory verification and coverage in the workflow

- `make test-asan` and `make test-valgrind`.
- Fix what shows up. Each finding is fixed with its test.
- Coverage with an HTML report and a minimum per component, set from the baseline.

**What was built** (written, not yet run: nothing here has been compiled or executed)

| Deliverable | What it does |
|---|---|
| `make test-asan` (`tools/sanitize.sh`) | Copies the tree to `build-asan/`, builds it with `-fsanitize=address,undefined` (`-fno-sanitize-recover`, so undefined behaviour fails the test), runs `make test-run`. With `WITH_CORPUS=1` it then runs `tests/corpus/regression.py` on one recording with the sanitized `tg-expert-cli` (off by default: the corpus is not committed yet). It first checks that the compiler can build and run a sanitized program, and says so if not (MSYS2 MINGW64 cannot: use the CLANG64 shell) |
| `make test-valgrind` | Every program of `TEST_RUN` under Valgrind, with `.valgrind.supp`, definite leaks only, exit code 99 on any error; lists the ones that failed |
| `make cli-valgrind` (`tools/cli-valgrind.sh`), needs the corpus | `tests/corpus/regression.py` with a wrapper that starts `tg-expert-cli` under Valgrind, so the memory check also verifies the results against the references. Default recording: `eta2824_bare_DU_10min_g4/take_part01-001` (about 10 minutes of audio); `MEMCHECK_CORPUS` changes it |
| `tools/coverage_check.py` | Coverage per component (core, render, ui, cli) from the gcovr summary, against `min_coverage` in `thresholds.json`. `COVERAGE_UPDATE=1 sh tools/coverage.sh` raises the minimums to the measured whole percentages; a minimum never goes down |
| `quality.yml` | New jobs `sanitizers` and `memcheck-valgrind` (Ubuntu, informative: `continue-on-error`), on the test programs only for now, and a per-component coverage table in the job summary |

**Choices**

- Leaks are checked only with Valgrind. LeakSanitizer does not exist on Windows, and GTK and fontconfig leave allocations at exit that would bury the real findings in every test that opens GTK.
- Only definite leaks fail (`--errors-for-leak-kinds=definite`). GTK and fontconfig allocations that stay reachable are not leaks of ours.
- The corpus recordings are downloaded, so the CLI part needs the network. Behind a proxy, give `CORPUS_ARGS="--curl ..."` (see `regression.py`).
- Valgrind slows the analysis a lot and the speed of the CLI under it is not known yet: the first `make cli-valgrind` will tell if one recording of ten minutes is reasonable or if a shorter one is needed.
- The coverage minimums are not set yet: they need one real run on CI (Linux), because the numbers differ between platforms. Until then the table is only reported.

**Findings so far**

| Run | Finding | Decision |
|---|---|---|
| coverage (CI) | `make test` compiled before `BUILT_SOURCES` (`dr_wav.h`) existed on a clean tree | fixed in `Makefile.am` (`test` depends on `$(BUILT_SOURCES)`) |
| coverage (CI) | `gcovr` stopped on `a-conftest.gcno`, left by `configure` built with `--coverage` | fixed in `tools/coverage.sh` |
| ASan/UBSan (CI) | All tests pass, no UBSan report. One `heap-buffer-overflow` of one byte in `render_preview`, inside `libcairo` (`strndup` called from `cairo_surface_show_page`, memory from `cairo_show_text`): cairo 1.18 copies the text without a NUL and reads it back with `strndup()` | not ours: suppressed in `tools/quality/asan.supp` with `interceptor_via_lib:libcairo.so.2`, with the reason |

| ASan/UBSan (CI, second run) | All tests pass, `render_preview` included; no ASan or UBSan report | clean. Remove `continue-on-error` of `sanitizers` after one more green run |
| Valgrind `serializer_metadata` | `realloc(p, 0)` in `scan_snapshot_list()` when a file has no snapshots (not defined in C23, depends on the libc) | **fixed**: with nothing read, the arrays are freed and set to `NULL` |
| Valgrind, found while reading it | The snapshot count of a file was used as `i * sizeof(...)` without a bound: `2^61 * 8` wraps to 0, `malloc(0)` succeeds and the loop writes beyond the block (heap overflow with a crafted `.tgj`) | **fixed**: a count above `SNAPSHOT_LIST_MAX` (2^20) is refused; test `test_snapshot_count()` with 2^64-1, 2^61 and 2^20+1 |
| Valgrind, found while reading it | `scan_snapshot()` leaves its entry untouched when it skips an unknown object, and the loop read it: with `malloc` it was garbage | **fixed**: the three arrays are `calloc`ed |
| Valgrind `algorithm_trim` | 4000 bytes: `compute_amplitude()` allocates `smooth_waveform`, which `pb_destroy()` frees; the test never did | **fixed in the test** (`g_free`). Not a leak of the program |
| Valgrind `detection_status` (and `_debug`) | 732 bytes: a `GtkLabel` created without a parent; `gtk_widget_destroy()` does not free it | **fixed in the test** (`g_object_ref_sink()` and `g_object_unref()`) |
| Valgrind, fontconfig and the ATK bridge | Fonts and accessibility allocations that GTK, cairo and Pango leave until exit: all the "definitely lost" blocks of `algorithm_settings`, `algorithm_trace`, `algorithm_trace_release` and the rest of `detection_status` | **suppressed** in `.valgrind.supp`, only when the allocation is made by `libfontconfig` or `libatk-bridge` itself. Mesa ("possibly lost") does not fail the run |
| Found reading `serializer.c` | `scan_string()` with no limit (`max_l = 0`, as the "name" and "run_name" of a snapshot use it): a length of 2^64 - 1 makes `l + 1` wrap to 0, so `malloc(0)`, `fread` of 0 bytes and `(*s)[l] = 0` writes at 2^64 - 1 bytes from the block; a length that `malloc` cannot give returns `NULL` and `fread` writes into it | **fixed**: a length of 64 KiB or more is refused when the caller gives no limit (`SCAN_STRING_MAX`), and the result of `malloc` is checked |
| Found reading `serializer.c` | A second `name` label in a snapshot was read into the buffer of the first one (`scan_string()` reuses a non-NULL buffer): heap overflow if the second is longer. The other labels already refuse duplicates | **fixed**: `if(*name \|\| scan_string(...)) goto error` |
| Found reading `serializer.c` | `scan_float_array()`, `scan_uint64_t_array()` and `scan_bool_array()` used `malloc(l * sizeof)` with `l` up to `INT_MAX` without checking it (and without bound if the caller passed 0): a crafted file crashes the program by a null pointer | **fixed**: bound and check, like `scan_int_array()` already did. `scan_snapshot()` uses `tg_malloc()` for its two fixed-size structures and checks the `calloc` of `events_tictoc`, whose size comes from the file |
| Test | `test_scan_lengths()` in `serializer_metadata.c`: a control (the text unmodified loads) and five refusals (length 2^64 - 1, length 64 KiB, a repeated longer `name`, arrays of 2^31 and 2^64 - 1 elements). The `NULL` of `malloc` itself is not tested: it would need an allocation that fails, and under ASan a large one aborts the run | |

**How to close the phase**

1. Run `make test-valgrind` on WSL or let the CI do it (`Actions > Quality > Run workflow` on the branch). `make cli-valgrind` and `WITH_CORPUS=1` for the ASan run wait until the corpus is committed; then add `WITH_CORPUS: 1` to the `sanitizers` job and a `make cli-valgrind` step to `memcheck-valgrind`.
2. Run `make test-asan` in the CLANG64 shell (optional locally; the CI does it on Linux).
3. Fix each finding with its test; findings in GTK or other libraries go to `.valgrind.supp` with a comment.
4. When the coverage job has run on CI: `COVERAGE_UPDATE=1` on that environment, or copy the percentages into `min_coverage` of `thresholds.json`.
5. When the three memory runs are clean, remove their `continue-on-error`.

### Phase 2b. Coverage plan

**First measurement** (CI, Ubuntu, `tools/coverage.sh`; lines, tests of `make test-run` plus `tg-expert-dbg test`):

| Component | Lines | Covered | Coverage | Minimum now |
|---|---|---|---|---|
| core | 4422 | 3406 | 77.0 % | 76 |
| render | 2302 | 2050 | 89.1 % | 88 |
| ui | 5523 | 2006 | 36.3 % | 35 |
| cli | 408 | 341 | 83.6 % | 82 |
| all of `src/` | 12669 | 7814 | 61 % | |

The minimums are one point below the measurement, to absorb differences between runs, and they only go up (`tools/coverage_check.py --update`).

**Where the uncovered lines are.** There are 4855 of them, and:

- **72 % are in `ui`** (3517 lines): `interface.c` (1959, 132 of its 188 functions never run), `guided_dialog.c`, `report_dialog.c`, `positional_dialog.c` and `audio_settings.c` (all between 0 % and 7 %), `output_panel.c` (368).
- **`audio.c` is 56 % of what `core` lacks** (566 of 1016 lines, 30 % covered). Without it, `core` is at 87.5 %. Most of `audio.c` is PortAudio: listing devices, the listening monitor, `start_portaudio()`. It needs a sound card or a fake PortAudio, and phase 4 takes it out of the core as an adapter. What is not hardware is `push_frames()` (34 %): the light mode, stereo and listening paths of the analysis feed.
- The rest is small and specific, see the table below.

**What the numbers say about the effort.** Chasing the global 61 % would mean testing GTK dialogs line by line, which is the least valuable work. The plan separates three kinds of gap:

| Kind | What | Lines | Action |
|---|---|---|---|
| Logic without a test | `push_frames()` modes, calibration path of `computer.c` (`compute_update_cal`, `compute_events_cal`, `copy_calibration_estimate`, never called), watches in `config.c` (`list_watches`, `set_watch`, `delete_watch`, `watch_exists`, `save_on_change`), `write_trend_csv()` and `csv_write_number()` in `serializer.c`, `audio_file_open()` (36 %), `audio_file_pause/position`, CLI options `--diagnose`, `--progress` and the help/version paths, `trend_message()`, `render_message()`, `rounded_rect()`, `draw_logo()` | about 400 | Tests. Each is a straight-line function with a clear input and output. **Do this first** |
| Straight-line GUI building | The dialogs: `report_dialog_open`, `guided_window_open`, `positional_window_open`, `audio_settings_open`, the notes panel | about 1100 | A smoke test: open each dialog under `xvfb` and close it. Line coverage jumps because dialog code is a sequence of widget calls. Best done by extending the built-in GUI test (`tg-expert-dbg test`) so that it opens each one |
| Hardware and GUI behaviour | PortAudio devices and monitor, tab handling, file chooser, menu callbacks, recent files, delete confirmation, key presses | the rest | Not chased now. Phase 4 moves the logic that can be tested out of these functions (session handling, tab naming, watch matching) into the core; what stays is glue |

**Targets, in the order of the work** (the minimums in `thresholds.json` go up as each is reached):

| Step | Work | Target |
|---|---|---|
| 1 | Tests for the logic gaps above, in `tests/`: CLI options, CSV export, watches in `config.c`, calibration in `computer.c`, `audio_file` open/pause/position (a short FLAC fixture is needed: dr_flac is only exercised by WAV today), render messages | `cli` ≥ 92, `render` ≥ 94, `core` ≥ 82 |
| 2 | Smoke test of the dialogs in `tg-expert-dbg test` | `ui` ≥ 50 |
| 3 | Phase 4 splits `audio.c` into analysis and capture, `algorithm_settings.c` and `interface.c` into logic and GTK | measure the capture adapter apart; `core` (without it) ≥ 90 |
| 4 | Raise the minimums to what each step reached, one point under | |

**Order by file** (value of each test against its cost; tests that read untrusted files first):

| # | File | Uncovered | Work | Status |
|---|---|---|---|---|
| 1 | `serializer.c` | 114 | refused values of a `.tgj` (22 cases), values put right on reading, `write_trend_csv()` (both formats, empty, refusals), lengths and counts from the file | **done**: 84 % to 90 % (743 of 819 lines). What is left is mostly the failure of `fprintf` on write, and a few branches of `scan_trend()` |
| 2 | `cli.c` | 67 | `--name=value`, `--`, a missing value, `--progress`, `--diagnose` (with its output captured), invalid channel, stereo (all mixed, one channel, one that does not exist), `guess` without detection, an `.ini` with a settling time out of range or valid; the two stubs of the window excluded from the count | written in `tests/cli.c`, not run. Not covered on purpose: `main()` (the test calls `run()`), the wait loop of `cycle_trigger()` and the two failures after a successful probe (`audio_file_open()`, `start_computer()`) |
| 3 | `render.c`, `trend_render.c`, `paperstrip_render.c`, `report.c`, `correlations.c` | ~170 | In `tests/render_preview.c`, drawn on images and checked by their pixels: amplitude text, position symbols (apart by shape in monochrome), legends, centred and wrapped messages, the "no data" messages of the scatter plots and of the Trend page, Trend variants (positions, no amplitude, 100 h limit, tic and toc, fixed span), paper strip (guide, other tick labels, calibration, cannot be drawn), and the report written a second time with the logo it draws itself | written, not run. Left out: the GTK callbacks of `correlations.c` (tooltip, drawing on a widget), which are interface; and about 15 lines of `report.c` that are edge cases of the text layout |
| 4 | `config.c` | 51 | list, add and delete watches, save on change (a minimal `struct main_window` and a temporary `.ini`) | |
| 5 | `audio_file.c` | 83 | `audio_file_open()`, pause, position, read errors (needs a short FLAC fixture) | |
| 6 | `computer.c` | 95 | calibration path, end of the computing thread | |
| 7 | `audio.c` | 566 | New `tests/audio_push.c` (includes `audio.c`, no sound card): `push_frames()` in every mode (mono, stereo, past the end of the buffer, silence, light with its odd/even state, level), the copy that is heard (mean of channels, full ring), both device callbacks (`paudio_callback()`, `monitor_callback()` with its gain ramp, clipping, underrun, stop and the clock-drift correction), and the functions that only keep a setting. The light algorithm also goes through the CLI (`light_algorithm=1` in the `.ini`) | written, not run. What stays low until phase 4 is the PortAudio layer (`start_portaudio()`, lists of devices and APIs, the monitor stream), which needs a fake PortAudio: it becomes the adapter test once `audio.c` is split |
| 8 | the dialogs | ~1100 | used as a person would, with their results checked | **done**: `tests/ui_dialogs.c` (93 to 100 % each), see 0.2 |

Notes:

- `tg_out_of_memory()` is excluded from the count (`GCOVR_EXCL_START`); it cannot run without exhausting memory.
- Line coverage only. Branch coverage is in the HTML report and is not gated.
- A test that only runs a function without checking anything raises the number and proves little. Each new test states what it expects (a value, a file, an error message).

### Phase 3. Headers by responsibility

- Split `tg.h` as in section 3. **Done.** One header per module,
  listed in `TG_HDRS` in `Makefile.am`. `src/tg.h` stays as an umbrella that includes
  them all, so no `.c` changed; each `.c` moves to the headers it needs when it is
  touched in phase 4. Names: `tg_config.h` (constants), `debug.h`, `tg_alloc.h`,
  `algo.h`, `audio_clock.h`, `audio_file.h`, `audio.h`, `watch_position.h`,
  `computer.h`, `trend.h`, `positional.h`, `guided.h`, `serializer.h`, `session.h`;
  drawing: `render.h`, `correlations.h`, `trend_render.h`, `waveform_render.h`,
  `paperstrip_render.h`; interface: `output_panel.h`, `interface.h`,
  `config_file.h` (not `config.h`, which autoconf may claim), `algorithm_settings.h`,
  `audio_settings.h`, `notes_panel.h`, `positional_dialog.h`, `guided_dialog.h`,
  `report.h`, `report_dialog.h`.
- `make check-headers` compiles every header alone (`-Wall -Wextra -Werror`).
- Not done: removing glib from the headers of the core (`gint64`, `gchar`, `GQueue`,
  `GKeyFile` in `computer.h`, `trend.h`, `guided.h`, `session.h`, `audio*.h`). It is
  mechanical but touches the `.c` files, so it goes with phase 6 (the lib interface).

### Phase 4. Separate core, rendering and UI inside the same binary

Steps, each compiled and tested before the next. All done; the loose ends are in 0.1.

- **4.1 Calls from the core to the UI (done).** `error()` moved to
  `error.c` with `error_set_handler()`: `interface.c` registers the dialog,
  `cli.c` the stderr line. `format_duration()` moved to `format.c`,
  `watch_position_code/label()` to `watch_position.c` (all in `src/core` since 4.5).
  The tests linked their own copies until 4.6.
- **4.2 `algorithm_settings.c` split (done).** Core keeps the table
  (`algorithm_parameter_info`), validation, load, prune and the new
  `algorithm_settings_save()`, which no longer asks the window to restart: it returns
  `*changed` and the dialog calls `request_algorithm_restart()`. The dialog is in the
  new `algorithm_dialog.c` (UI). The CLI no longer needs its two empty callbacks.
  `tests/algorithm_settings.c` includes both files.
- 4.3 Split `audio.c` into analysis and PortAudio adapter, with a fake PortAudio test.
  - **4.3a (done):** the analysis cycles (`get_timestamp*`,
    `fill_buffers`, the step threads, `analyze_pa_data*`) moved verbatim to
    `audio_analysis.c`, with no PortAudio. The ring buffer they read
    (`pa_buffers`, `write_pointer`, `timestamp`, `audio_mutex`) stays defined in
    `audio.c` and is declared in the internal `audio_buffer.h`.
  - **4.3b (done):** the feed (`audio_input_push_frames`, formerly
    `push_frames`; `audio_push_frames`, the recording input, console mode, the level,
    `set_audio_light`, the ring buffer and the listening ring) moved to the core
    `audio_input.c`, declared in `audio_buffer.h`. `audio.c` keeps only what calls
    PortAudio (devices, APIs, streams, the input and monitor callbacks). The variable
    `info` became `audio_input_info`.
  - **4.3c (done):** `tests/pa_fake.c` (a fake PortAudio with two audio
  systems and four devices, which replaces the library's functions) and
  `tests/audio_device.c`: start and stop, automatic sample rate, open failures and the
  JACK fallback, choosing the device by name, the lists of devices and audio systems,
  the supported rates, listening (output device, stream, what is played, fade out) and a
  recording as the input. `audio.c` is linked, not included.
- 4.4 Split `interface.c` (logic out of GTK: session, tab titles, watch matching).
  - **4.4a (done):** the decisions about runs and snapshots that need
    no widget moved to the core `measurement.c`: tab titles, the order of the tabs, the
    number of the next snapshot, the bph a measurement fits and the lift angle
    comparison. `tests/measurement.c` tests them. The strings "Run %d", "Run" and
    "Snapshot" moved with them (`po/POTFILES.in`).
  - **4.4b (done):** the rest of what `interface.c` decided without
    needing a widget. To `session.c`: whether the session has content, whether the live
    Trend changed, the title of the window, the end of the last run, the pause that
    gets a notice, and a note put first in the notes of a run. To `config.c`: the
    remembered watch and whether a watch matches the settings. New `tests/config.c`
    (watches, saving, `save_on_change`, a failed write, on a temporary folder) and
    `test_state()` in `tests/session_file.c`. `load_config()` is still not tested: it
    reads the user's own folder.
  - What stays in `interface.c` is glue: tabs, dialogs, menus, timers. Splitting it into
    files by responsibility is the first loose end of phase 4 (section 0.1).
- **4.5 Files in folders (done).** `git mv` to `src/core` (analysis,
  measurement data, files; no widgets), `src/cli`, `src/ui` (the window and its dialogs)
  and `src/ui/render` (drawing from the data alone, and the report). `src/tg.h` and the
  downloaded `dr_wav.h`/`dr_flac.h` stay in `src/`. The paths were rewritten in
  `Makefile.am`, `po/POTFILES.in`, the complexity exceptions, the tests and
  `BUILDING.md`; `SRC_INCLUDES` in `Makefile.am` gives every compile, `make lint`,
  `make check-headers` and cppcheck the five include folders; `tools/metrics.py` walks
  `src/` recursively. `src/core/audio.c`, the PortAudio adapter, stays in the core for
  now: it leaves with the lib in phase 6 (a folder `src/capture`).
- **4.6 Tests link the real files (done).** `tests/stubs.c` is gone:
  `preset_bph` moved to `computer.c`, `error()` and `watch_position_*` are linked from
  `src/core` (`TEST_COMMON` in `Makefile.am`), `format_duration()` from `format.c`;
  `render_preview` lost its own copies. `tests/stubs_output.c` keeps only the two combo
  boxes of the output panel. Not done: tests still `#include` the `.c` of what they test
  when they need its `static` functions (`algo`, `audio`, `computer`, `session`, `cli`,
  `correlations`, `output_panel`, `algorithm_settings`).

### Phase 5. Comments and Doxygen

It starts in phase 1 and continues.

- `Doxyfile` and `make doc`, with warnings for missing documentation.
- Template per function: `@brief`, `@param`, `@return`, and preconditions, memory ownership and thread when they matter.
- Order: core headers, then the CLI, then the UI.
- Target comment-to-code ratio: 15-25 % in the core, without comments that only repeat the code.

### Phase 6. Three components

- `libtgcore` as an internal library (static; shared is evaluated only if it brings something).
- `tg-expert-cli` linked only with the lib.
- `tg-expert` linked with the lib, with the rendering inside.
- Update `Makefile.am`, `.deb`, macOS and Windows packaging, and the CI.
- As the lib is internal there is no ABI commitment, so no `TGE_API` and no symbol versioning are needed. `-fvisibility=hidden` is worth using if it is made shared.

### Phase 7. Quality gates in CI

Details in section 10.

- The CI fails if coverage drops, if a function exceeds the complexity without being in the exception list, if `format-check` fails or if Doxygen warns in the core.
- ASan/UBSan and Valgrind run on the tests and the corpus.
- Metrics report as an artifact.

## 7. Acceptance criteria

| Goal | Criterion |
|---|---|
| File layout | No file of the core or the CLI includes GTK or cairo; the CLI links without GTK |
| Headers | `make check-headers` passes; `tg.h` removed or reduced to compatibility |
| Comments | ratio within the agreed range in the core |
| Guide | `make format-check` and `make lint` without warnings |
| Coverage | report generated; minimum per component set and met |
| Complexity | no new function exceeds 15; the exception list shrinks |
| Doxygen | `make doc` without warnings in the core |
| Memory | tests and CLI clean with ASan/UBSan and Valgrind |
| Components | `libtgcore`, `tg-expert-cli` and `tg-expert` are built separately |

## 8. Risks

| Risk | Mitigation |
|---|---|
| Refactoring changes results | Regression corpus and small steps, no functional changes |
| Reformatting causes conflicts with open branches | Do it in an isolated commit, with the branches merged first |
| Tools missing or failing on MSYS2 | Check it in phase 0; use WSL or CI for what is missing (a company proxy can break `pacman` certificates: see `BUILDING.md` for the curl workaround) |
| ASan not available with the MSYS2 gcc | Use the CLANG64 environment for that task |
| Low coverage in real-time audio and UI | Thresholds per component, not a single global one |
| Hidden dependencies from the core to the UI | Phase 0 lists them and phase 4 removes them with callbacks |

## 9. Open questions

None at the moment.

## 10. Quality in GitHub Actions

### Principle

Local development on Windows/MSYS2 stays light: build, `make test-run` and format. Whatever needs Linux or takes long (Valgrind, full coverage, static analysis, Doxygen, metrics) runs on GitHub. The result comes back as a report and as a quality gate.

### Separate workflow

The existing workflow (`makefile.yml`) builds packages and is only launched by tags or by hand. It is not touched. `.github/workflows/quality.yml` is added:

- It runs only on tags and by hand (`workflow_dispatch`), like `makefile.yml`. There is no trigger by PR, by push or nightly. `workflow_dispatch` lets you pick the branch, so a working branch can be tried before the release.
- As it only runs on releases and on demand, every job can run in full (whole corpus, whole Valgrind), without subsets.
- "Blocks" means that the run fails and the release must not be published; there is no branch protection.
- `permissions: contents: read`.
- Cache of apt dependencies and of `ccache` (planned).
- The GUI is not tested in the quality CI beyond building; the tests of the core and the CLI need no display.

### Jobs

| Job | Runner | What it does | When | Blocks |
|---|---|---|---|---|
| `format-lint` | ubuntu | `clang-format --dry-run`, `cppcheck`, build with `-Wall -Wextra -Werror` and `-fanalyzer` | tag or manual | yes |
| `build-test` | ubuntu | full build and `make test-run` (today inside `coverage`) | tag or manual | yes |
| `coverage` | ubuntu | build with `--coverage`, tests and corpus, `gcovr` with HTML and a summary in the job summary | tag or manual | yes, if it drops below the component minimum |
| `metrics` | ubuntu | `tools/metrics.py`: complexity, length, parameters, callers and callees, comment ratio | tag or manual | yes, if a new function exceeds 15 or is not in the exception list |
| `memcheck-valgrind` | ubuntu | tests and CLI on the corpus with Valgrind and `.valgrind.supp`, `--error-exitcode=1` | tag or manual | yes |
| `sanitizers` | ubuntu | build with `-fsanitize=address,undefined`, tests and CLI on the corpus | tag or manual | yes |
| `docs` | ubuntu | `doxygen` with warnings as errors in the core, HTML published as an artifact | tag or manual | yes |
| `windows-smoke` | windows (MSYS2 UCRT64) | build and `make quality` in the main environment, so the Windows target does not break | tag or manual | yes |
| `corpus-regression` | ubuntu | `tests/corpus/regression.py` against the baseline results | tag or manual | yes |

The `windows-smoke` job matters: the quality tools run on Linux, but the main target is Windows, so every release must also build and pass the tests there.

`build-test`, `coverage`, `sanitizers` and `memcheck-valgrind` can be grouped in a matrix to share the dependency installation.

### Reports

- Coverage and metrics summary in `$GITHUB_STEP_SUMMARY`.
- No PR comments (there is no PR trigger). The comparison with the previous run is made against `docs/quality/baseline.md`, which is versioned.
- Artifacts: coverage HTML, Doxygen HTML, Valgrind report, metrics report (`baseline.md` regenerated). Short retention (14-30 days).
- Optional: publish the coverage and Doxygen HTML on GitHub Pages next to the manual. Not needed at first.

### How it blocks

- As the workflow runs on tags and by hand, the gate comes before the release: if it fails, it is not published. Before tagging, `make quality` runs locally what can run on MSYS2, and `workflow_dispatch` on the branch checks the rest.
- The thresholds live in versioned files, not in the YAML: `tools/quality/thresholds.json` (maximum complexity, function length and parameters; the minimum coverage per component and the comment ratio are added in phase 2) and `tools/quality/complexity-exceptions.txt`.
- A threshold can only go up. Lowering it needs an explicit, reviewed change.

### Local equivalence

Every job matches a `make` target (`make lint`, `make coverage`, `make metrics`, `make doc`, `make test-asan`, `make test-valgrind`). The CI only calls those targets. What fails on GitHub can then be reproduced on WSL or MSYS2 without translating commands, and the YAML stays short.

### Cost and limits

- The repository is public: the Actions minutes on standard runners are free. There is no need to cut the corpus or the duration.
- Valgrind on the whole corpus can be slow, but as it only runs on releases and on demand it gets in nobody's way.
- The macOS runners cost more and stay out of the quality workflow; they remain in `makefile.yml`.

### Specific risks

| Risk | Mitigation |
|---|---|
| A failure is found late, when tagging | Launch `workflow_dispatch` on the branch before the tag; local `make quality` |
| False positives from `cppcheck` or `-fanalyzer` | Versioned, commented suppressions, never global ones |
| Different results between Linux and Windows (for example floating point) | `windows-smoke` plus the corpus with defined tolerances |
| Noisy GTK leaks in Valgrind | `.valgrind.supp`; the tests of the core and the CLI do not load GTK |
| The CI getting in the way of exploratory work | The thresholds start at the phase 0 baseline and only go up |

### Changes by phase

- Phase 0: create `quality.yml` with the `windows-smoke` job and the reporting ones (`coverage` and `metrics`), not blocking.
- Phase 1: add `format-lint`; it becomes mandatory after the reformatting.
- Phase 2: add `sanitizers` and `memcheck-valgrind`.
- Phase 5: add `docs`.
- Phase 7: switch from "report" to "block" with the thresholds already set.
