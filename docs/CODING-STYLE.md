# Coding style

This is how tg-expert is written. It describes what the code already does,
so that all of it reads the same. The mechanical part (spaces, braces, line
breaks) is applied by `clang-format` from `.clang-format`; the rest is up to
the author and the reviewer. The plan behind this guide is in
`docs/quality/PLAN.md`.

Language: C99, plus what GLib, GTK 4 and the compilers of the three targets
(MSYS2 MinGW-w64, GCC on Linux, Clang on macOS) accept. The minimum GTK
version is 4.8; keep the code compatible with that API. The code, the comments
and the identifiers are in English.

## Tools

```
make format        # rewrite the sources with clang-format
make format-check  # list what format would change, change nothing
make lint          # compiler warnings as errors, deprecated API check, cppcheck
make metrics       # docs/quality/baseline.md: size, comments, complexity
make check-metrics # fail if a function exceeds a limit without an exception
make coverage      # line coverage per component (needs gcovr)
make test-valgrind # non-UI tests under Valgrind (Linux)
make test-asan     # the tests and the CLI with AddressSanitizer and UBSan
```

`clang-format` and `cppcheck` come from the MSYS2 packages
`mingw-w64-ucrt-x86_64-clang-tools-extra` and `mingw-w64-ucrt-x86_64-cppcheck`.
The formatting depends on the version of `clang-format`: the code is
formatted with 22.1.8, and the CI installs that exact one
(`pip install clang-format==22.1.8`). If `pacman` brings another and
`make format-check` reports differences in lines you did not touch, change
the version in `quality.yml` and in `.clang-format` together and format
again, in a commit of its own.
`.editorconfig` sets tabs and the encoding for editors that read it.

Format only what you changed, in its own commit. Do not mix a formatting
change with a change of behaviour: it makes the history of a line useless.

## Layout

- Indent with tabs of width 8. Continuation lines go one tab deeper.
- About 100 columns at most. `clang-format` does not wrap lines (its column
  limit is off): it keeps the line breaks you chose, so break long
  statements by hand, after a comma or an operator, with the continuation
  one tab deeper. Translatable strings and URLs may go over, since they
  cannot be split. Group enumerators and initializers in lines that mean
  something; the formatter leaves them as written.
- The brace of a function goes on its own line; every other brace stays on
  the line of its statement, and `else` goes after the closing brace:

```c
static int clamp(int x, int low, int high)
{
	if(x < low)
		return low;
	if(x > high) {
		debug("clamped from %d\n", x);
		return high;
	} else {
		return x;
	}
}
```

- No space between a keyword and its parenthesis: `if(`, `for(`, `while(`,
  `switch(`. A space after the commas and around binary operators.
- `case` labels are at the same level as `switch`.
- A single statement under `if`, `for` or `while` needs no braces. If one
  branch of an `if`/`else` has braces, so does the other.
- The `*` of a pointer goes with the name: `char *s`.
- Trailing comments are separated from the code by a tab.
- Do not leave trailing whitespace. Files end with a newline.

## Naming

- Functions, variables and fields: `lower_snake_case`. Names say what a thing
  is or does, not how: `trend_set_samples()`, not `do_stuff()`.
- Public functions start with the name of their module: `trend_`,
  `session_`, `audio_clock_`, `positional_`. A function used only in its
  file is `static` and may have a short name.
- Prefer `struct name` for project data types. Function pointer typedefs are
  used where a callback type needs a name.
- Constants, macros and enumerators: `UPPER_SNAKE_CASE`, with the prefix of
  their module (`ALG_`, `POS_`, `TREND_`). Prefer `enum` and `static const`
  to `#define` for values; macros are for what the compiler cannot do.
- Global variables are `static` whenever possible. A global shared between
  files is declared in a header, with `extern`, and has the prefix of its
  module.
- New core header guards use `TG_EXPERT_<NAME>_H_INCLUDED`; follow the
  existing guard when editing a header.

## Files and headers

- One file, one responsibility, described by the comment at its top (see
  below). When a file grows past what one person can keep in mind, split it
  by topic, not by size.
- Keep analysis, trend, sessions and files independent of GTK widgets and
  cairo. The rendering and the interface depend on the core, not the other
  way round; use callbacks when the core needs to notify the interface.
  Some existing dependencies remain to be removed: see `docs/quality/PLAN.md`.
- A header declares what other files use, and nothing else. It includes what
  it needs to compile on its own, and no more. A `.c` includes what it uses.
- Do not `#include` a `.c` file, except in a test of its `static` functions.
- Third-party code (`src/dr_wav.h`, `src/dr_flac.h`) is downloaded, never
  edited and never formatted.

Every file starts with the licence comment (GPL v2, as in the existing files),
then a block comment saying what the file is for, then the includes.

## Comments and documentation

- Comments say why, and what is not evident. They do not repeat the code.
- Every function that is not trivial has a comment before its definition:
  what it does, what its arguments are, what it returns, who owns the memory,
  which thread may call it and with what lock held, when that matters.
- Functions that other files call are documented with Doxygen, in the
  header or, for the ones in a single file, before the definition:

```c
/**
 * @brief Locate repeated events of one tic/toc polarity by template correlation.
 *
 * A half-cycle template is correlated against successive audio slices.
 *
 * @param events Output event candidates.
 * @param count Number of events to locate.
 * @return 0 on success, -1 if there are not enough samples.
 */
```

- `/* ... */` for blocks, `//` for a note at the end of a line or a short
  one on its own. Where a rule comes from a decision, say the decision in the
  comment. The `TG-nn` tickets already in the code are those of the former
  backlog; new code does not add them.
- A string that is translated and whose meaning is not obvious has a
  `/* TRANSLATORS: ... */` comment on the line before it, with nothing
  between them.
- Do not leave commented-out code. The history has it.
- A healthy file has about one line of comment for every five of code.
  Counted by `make metrics`; it is a guide, not a goal in itself.

## Writing functions

- A function does one thing. Keep it under 100 lines, with at most 6
  parameters and a cyclomatic complexity of 15 or less (`make check-metrics`).
  Older functions above these limits are listed in
  `tools/quality/complexity-exceptions.txt`; the list only gets shorter. If
  you touch one, leave it simpler than you found it.
- Return early on an error instead of nesting. Check what comes from outside
  (files, user input, audio devices) and never assume it is valid.
- Functions that can fail return a value that says so (0 on success or a
  negative value, a NULL pointer, or a count) and, when the reason matters
  to the user, an `error_message` the caller frees with `g_free()`.
- Every `malloc`, `g_malloc` or `g_strdup` has an owner that frees it.
  Say who owns what a function returns. On a failed path, free what was
  taken.
- Running out of memory is fatal for what has a size fixed by the program
  (structures, analysis buffers, copies of a snapshot): allocate it with
  `tg_malloc()`, `tg_calloc()` or `tg_strdup()` from `tg.h`. They print a
  message and abort, never return `NULL`, and what they return is freed with
  `free()`. Where the size comes from a file, the user or a device (the
  serializer, the lists of audio devices), use `malloc()` and check the
  result, so that a damaged file is refused instead of ending the program.
  Optional data (diagnostic traces) is allocated with `g_try_malloc()` and
  the program goes on without it.
- Do not use `alloca()` or variable length arrays for sizes that come from
  outside. Use `g_strdup_printf()`, `g_build_filename()` and similar, and
  free the result.
- A function pointer is called with its own type. To empty a widget, use
  `container_clear()` or `tg_remove_children()` rather than casting a
  function to an incompatible callback type.
- Use `size_t` for sizes and counts of memory, `int64_t`/`uint64_t` for
  sample positions and times, and `double` for physical quantities. Do not
  mix signed and unsigned in a comparison; cast on purpose.
- Mark an unused parameter with `UNUSED(x)`. New code must not add warnings
  with `-Wall -Wextra` (`make lint` treats them as errors).
- Use `debug(...)` for diagnostics, never `printf` to the console. It does
  nothing in a normal build.

## Threads

- The analysis runs in its own thread. Data shared with the interface is
  protected by the lock of its module (`lock_computer()`, the clock's mutex).
  Say in a comment which lock protects a global.
- GTK is used only from the main thread. A worker thread asks the main
  thread to do it (`g_idle_add()`, as `computer_quit()` does), and
  the data it hands over is a copy or is protected by its lock.
- The live snapshot (`w->active_snapshot`) can be freed while a dialog is
  open. A dialog copies what it needs, or takes its own reference.
- Dialogs do not block: use `tg_dialog_open()` and handle the response in
  a callback. Account for state changing while the dialog is open.

## Tests

- A change that fixes a bug comes with the test that would have caught it.
  A new module comes with a test in `tests/`, built by `Makefile.am`.
- Tests are programs with their own `main()`; they print what fails and
  return non-zero. `make test-run` runs all of them.
- A test of the core links the core, not the interface. If it needs a stub
  for something of the interface, that is a sign the core depends on the
  interface, which is a defect to fix, not to accept.

## What a review looks for

1. Does `make format-check`, `make lint` and `make check-metrics` pass?
2. Is the new code in the right component (core, rendering, interface)?
3. Is every function documented and every allocation owned?
4. Is there a test?
5. Is the manual (in the three languages), `CHANGELOG.md` and, if it
   applies, the translations updated?
