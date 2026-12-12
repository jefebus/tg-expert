# Building tg-expert

## Dependencies

Runtime and build: GTK 4 (4.8 or later, as in Debian 12), GLib 2.0 with
`glib-compile-resources`, PortAudio, FFTW3 (single precision,
`fftw3f`), pthread, libm. The PDF report also needs Cairo with its PDF
backend (`cairo-pdf`) and PangoCairo (`pangocairo`). Both come with GTK 4 in
every package list below; `configure` checks for them and stops if the PDF
backend is missing.

The report and the manual use the Inter font, which is in `docs/manual/fonts/`.
`make install` and the packages put it in `share/tg-expert/fonts`, and the
program registers it with fontconfig for its own use; nothing is installed in
the system's fonts. If the files are not found, the report uses the system's sans-serif font.

Tools: a C99 compiler, autoconf, automake, libtool, make, pkg-config, git,
curl and `sha256sum`.

WAV and FLAC recordings are read with `dr_wav.h` and `dr_flac.h` from
[dr_libs](https://github.com/mackron/dr_libs) (public domain or MIT-0). They
are not in the repository: `make` downloads them into `src/` the first time,
at the commit fixed by `DR_LIBS_COMMIT` in `Makefile.am`, and stops if their
SHA-256 differs. If curl rejects the certificate of a company proxy (MSYS2's
curl does not use the Windows certificate store), use the Windows one:
`make CURL="/c/Windows/System32/curl.exe --ssl-no-revoke"`, or copy the two
files from that commit into `src/` yourself.

Translations: `msgfmt`, `msgmerge` and `xgettext` from GNU gettext (package
`gettext` in MSYS2, Debian, Fedora and Homebrew). Without them the program
builds in English only. The translations are in `po/`: after changing
translatable strings in the sources, run `make -C po update-po`, then edit
`po/<language>.po`. `po/GLOSSARY.md` lists the terms to use.

User manual: [Typst](https://typst.app). It's needed only to build the PDF
manual, which is also required for the Windows installer. Install it with
`winget install --id Typst.Typst` on Windows, `brew install typst` on macOS,
and on Linux from the distribution's packages where available, or as a binary
from the [Typst releases](https://github.com/typst/typst/releases).

Windows installer: the [WiX Toolset v3](https://wixtoolset.org) (`heat`,
`candle`, `light`) and `uuidgen`.

## Install the packages

### Windows (MSYS2 UCRT64)

Install [MSYS2](https://www.msys2.org), open the "MSYS2 UCRT64" shell and run:

```sh
pacman -S --needed mingw-w64-ucrt-x86_64-gcc make pkg-config mingw-w64-ucrt-x86_64-gtk4 \
  mingw-w64-ucrt-x86_64-portaudio mingw-w64-ucrt-x86_64-fftw git autoconf automake libtool
```

### Debian and Ubuntu

```sh
sudo apt-get install libgtk-4-dev libjack-jackd2-dev portaudio19-dev \
  libfftw3-dev git autoconf automake libtool
```

`libjack-jackd2-dev` works around an old Debian packaging bug.

### Fedora

```sh
sudo dnf install fftw-devel portaudio-devel gtk4-devel git autoconf automake libtool
```

### macOS (Homebrew)

```sh
brew install gtk4 portaudio fftw pkg-config autoconf automake libtool
```

The macOS package list is unverified. The program needs microphone
permission for the terminal or app that starts it.

## Build

```sh
git clone https://github.com/jefebus/tg-expert.git
cd tg-expert
./autogen.sh
./configure
make
```

This produces `tg-expert` (`tg-expert.exe` on Windows). Other targets:

- `make tg-expert-dbg`: debug build.
- `make tg-expert-prf`: profiling build.
- `make tg-expert-vlg`, `make valgrind`: build and run under Valgrind.
- `make test`: build the test programs in `tests/` and the debug build.
- `make test-run`: build and run them all, then the built-in tests of the
  debug build (`./tg-expert-dbg test`). It names the ones that failed and
  exits with an error if any did.

## Test programs

`tests/` holds small programs, each with its own `main`. `make test` builds
them as `tests/<name>` and `make test-run` runs them from the build folder.
They print nothing when they pass, and `line N: ...` or an assertion when a
check fails. `tests/render_preview` writes `render-preview.pdf` and
`report-preview.pdf` in the folder it runs in. `tests/detection_status`
and `tests/algorithm_settings` open GTK, so they need a desktop session (or
`xvfb-run`). The tests link the real files of
`src/core` (`error.c`, `watch_position.c`, `format.c`); the only stub left is
`tests/stubs_output.c`, the two combo boxes of `output_panel.c` that
`correlations.c` calls. `tests/audio_device` runs `src/core/audio.c` on a fake
PortAudio (`tests/pa_fake.c`), so it needs no sound card.

`tests/ui_dialogs`, `tests/ui_session`, `tests/ui_runs`, `tests/ui_recording`
(recordings and calibration) and `tests/ui_panels` run the whole program (all of
`src/` but `src/ui/main.c`) with its window, on the same fake PortAudio, and
need a display (`xvfb-run` on a Linux without one). Each test says which dialogs
come and how they are answered; any other dialog is a failure, so they never
wait for a person. The settings go to a temporary folder, not to yours. What
they share is in `tests/ui_harness.h`. `make test-valgrind` leaves them out.
They print the name of each test and `All passed` at the end.

The sources are in `src/core` (the analysis, no widgets), `src/cli`, `src/ui`
(the window) and `src/ui/render` (drawing from the data alone); `src/tg.h`
includes all the headers. A file includes `"x.h"` whatever the folder of `x.h`,
which needs these options:

```sh
INC="-Isrc -Isrc/core -Isrc/cli -Isrc/ui -Isrc/ui/render"
```

A single test can also be built by hand, for example the project metadata
and notes in .tgj files, or the proposed file names and the safe replacement of
a file (see the list of sources of each test in `Makefile.am`, `tests_<name>_SOURCES`):

```sh
gcc -g $INC -DPROGRAM_NAME='"tg-expert"' -DVERSION='"test"' -o session_file \
    tests/session_file.c $(pkg-config --cflags --libs gtk4)
./session_file

# The graphs in the three themes and a PDF report of synthetic data:
# writes render-preview.pdf and report-preview.pdf (add "mono" as a second
# argument for a monochrome report)
gcc -g $INC -DPROGRAM_NAME='"tg-expert"' -DVERSION='"test"' -o render_preview \
    tests/render_preview.c src/core/audio_clock.c src/core/format.c \
    src/core/positional.c src/core/serializer.c src/core/session.c src/core/trend.c \
    src/core/watch_position.c src/ui/render/*.c \
    $(pkg-config --cflags --libs gtk4 cairo-pdf pangocairo) -lm
./render_preview render-preview.pdf
```

(`src/ui/render/*.c` has `report.c` too, which `render_preview` needs.)

Write the `-D` options as above, each in its own quotes: kept in a shell
variable, the space in `"tg-expert"` splits them.

To find a crash, run the debug build under gdb (`pacman -S
mingw-w64-ucrt-x86_64-gdb` in MSYS2):

```sh
make tg-expert-dbg
gdb -batch -ex run -ex bt --args ./tg-expert-dbg
```
- `make install`: install the program, man page, desktop and MIME files.
- `make dist`: create the source tarball.

## Documentation of the source code

`make api` writes the documentation of the source code to `pages/api/`, with
Doxygen and the `Doxyfile` at the top of the repository, if `doxygen` is in the
PATH when `configure` runs. It is made from the `/** @brief ... */` comments of
the headers (see `docs/CODING-STYLE.md`); the code itself is not included.
The CI builds it with the web pages, and it is published at
<https://jefebus.github.io/tg-expert/api/>.

## User manual

The manual is written in Typst, in `docs/manual/`, in three languages:
`main.typ` with `chapters/` (English), `main-es.typ` with `es/` (Spanish) and
`main-de.typ` with `de/` (German). `lib.typ` and `images/` are shared. If
`typst` is in the PATH when `configure` runs:

- `make` also builds the manuals: `tg-expert-manual.pdf`,
  `tg-expert-manual-es.pdf` and `tg-expert-manual-de.pdf`;
- `make manual` builds only the manuals;
- `make install` installs them in the documentation folder. The
  "User manual" menu item opens the one in the language of the interface,
  or the English one.

Without Typst, `make manual` stops with a message. Run `./configure` again
after installing Typst.

To build the PDFs by hand, for example as release assets:

```sh
typst compile --root . --font-path docs/manual/fonts docs/manual/main.typ    tg-expert-manual.pdf
typst compile --root . --font-path docs/manual/fonts docs/manual/main-es.typ tg-expert-manual-es.pdf
typst compile --root . --font-path docs/manual/fonts docs/manual/main-de.typ tg-expert-manual-de.pdf
```

When a chapter changes in English, update the same file in `es/` and `de/`.
The terms are in `po/GLOSSARY.md`, and the names of buttons and menus must
match the translations in `po/es.po` and `po/de.po`.

### Screenshots

The screenshots are in the repository, in `docs/manual/images/` (English and
the pictures without text), `images/es/` and `images/de/`. `make` never makes
them. When the interface changes, make them again, look at them and commit them:

```sh
make -j4 screenshots    # all; without -j4, one language after another
make screenshots-es     # one: -en, -es, -de or -common
```

`tests/manual_shots.c` runs the real program with the sound of a synthetic watch
and invented data, and saves what GTK draws. It takes about 15 minutes, needs a
display (`xvfb-run` on a Linux without one) and Typst, and does not use your
settings or your sound card. You can go on using the computer. With
`pngquant` installed when `configure` runs (`pacman -S
mingw-w64-ucrt-x86_64-pngquant`, `apt-get install pngquant`, `brew install
pngquant`), the pictures are saved at about a third of the size; without it,
they are saved as they are and `make` says so. To try one scene
only, with the pictures in another folder:

```sh
make tests/manual_shots po/stamp-locale    # tests/manual_shots.exe on Windows
tests/manual_shots es /tmp/shots guided
```

The scenes are `measuring`, `guided`, `session`, `calibration` and `recording`.
The invented names and notes are in the table at the top of the file, in each
language. The drawings are not screenshots: they are in `docs/manual/diagrams.typ`.

On Windows, winget installs Typst outside the MSYS2 PATH. Add its folder to
the PATH in the UCRT64 shell, or build the PDF from PowerShell.

## Windows installer

Build the installer in the MSYS2 UCRT64 shell, from the source folder:

1. Put `typst` in the PATH, so `make_msi.sh` builds the three manuals. Without
   it, the script uses `tg-expert-manual-0.10.0.pdf`, `-0.10.0-es.pdf` and
   `-0.10.0-de.pdf` from the source folder (see above), and stops if one is
   missing. `msgfmt` is needed too: the installer includes the translations.
2. Collect the runtime files to bundle (GTK, PortAudio and FFTW DLLs, and
   their data files):

   ```sh
   packaging/make_msi_resources.sh
   ```

   This copies the files listed in `packaging/tg-expert_resources` from
   the UCRT64 environment of MSYS2 into `msi-resources/`, and every DLL they load
   (found with `ldd`), so the list names only the main libraries. A line
   starting with `?` is copied only if MSYS2 has the file. `make_msi.sh`
   checks again with `ldd` that the programs
   find all their DLLs and takes any missing one from MSYS2.
3. Build the MSI:

   ```sh
   packaging/make_msi.sh msi-resources
   ```

   This runs `configure` and `make`, then WiX. The result is
   `msi/tg-expert_0.9.0.msi`.
