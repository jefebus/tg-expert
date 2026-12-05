SUBDIRS = icons po
bin_PROGRAMS = tg-expert tg-expert-cli
EXTRA_PROGRAMS = tg-expert-dbg \
		 tg-expert-cli-dbg \
		 tg-expert-prf \
		 tg-expert-vlg
MOSTLYCLEANFILES = $(EXTRA_PROGRAMS)

# One header per module (docs/quality/PLAN.md, phase 3); src/tg.h includes them all.
# make check-headers compiles each one on its own.
TG_HDRS = src/tg.h \
	  src/algo.h \
	  src/algorithm_settings.h \
	  src/audio.h \
	  src/audio_clock.h \
	  src/audio_file.h \
	  src/audio_settings.h \
	  src/computer.h \
	  src/config_file.h \
	  src/correlations.h \
	  src/debug.h \
	  src/guided.h \
	  src/guided_dialog.h \
	  src/interface.h \
	  src/notes_panel.h \
	  src/output_panel.h \
	  src/paperstrip_render.h \
	  src/positional.h \
	  src/positional_dialog.h \
	  src/render.h \
	  src/report.h \
	  src/report_dialog.h \
	  src/serializer.h \
	  src/session.h \
	  src/tg_alloc.h \
	  src/tg_config.h \
	  src/trend.h \
	  src/trend_render.h \
	  src/watch_position.h \
	  src/waveform_render.h

tg_expert_SOURCES = src/algo.c \
		   src/algorithm_settings.c \
		   src/audio.c \
		   src/audio_clock.c \
		   src/audio_file.c \
		   src/audio_settings.c \
		   src/computer.c \
		   src/config.c \
		   src/correlations.c \
		   src/guided.c \
		   src/guided_dialog.c \
		   src/interface.c \
		   src/notes_panel.c \
		   src/output_panel.c \
		   src/paperstrip_render.c \
		   src/positional.c \
		   src/positional_dialog.c \
		   src/render.c \
		   src/report.c \
		   src/report_dialog.c \
		   src/serializer.c \
		   src/session.c \
		   src/trend.c \
		   src/trend_render.c \
		   src/waveform_render.c \
		   $(TG_HDRS)

# dr_wav and dr_flac (mackron/dr_libs, public domain or MIT-0) read WAV and
# FLAC recordings in src/audio_file.c. They are not kept in the repository:
# make downloads them once into src/, at a fixed commit so that their
# interface does not change, and checks their SHA-256. To update them, change
# the commit and the checksums together. If curl cannot verify the
# certificate of a proxy, use another curl, for example on Windows:
#   make CURL="/c/Windows/System32/curl.exe --ssl-no-revoke"
DR_LIBS_COMMIT = dfbebc36e7a17a0f9511798c1bd77d96f0e74413
DR_LIBS_URL = https://raw.githubusercontent.com/mackron/dr_libs/$(DR_LIBS_COMMIT)
DR_WAV_SHA256 = b5e762adf507b1d7ed02bc479475b5520a80522f32fa8e25701c4279e50f5969
DR_FLAC_SHA256 = bd569c910a7c465e481fd50af84e2871e81e2154e30ac510d98f953cc0d5a546
DR_LIBS = $(srcdir)/src/dr_wav.h $(srcdir)/src/dr_flac.h
CURL = curl
BUILT_SOURCES = $(DR_LIBS)
MAINTAINERCLEANFILES = $(DR_LIBS)
# The SHA-256 of file $(1), lowercase hex: sha256sum (GNU coreutils on Linux and
# MSYS2) or shasum (macOS, whose BSD sha256sum has no --status); only the hash is
# taken from their output, whose format differs
SHA256_OF = { sha256sum "$(1)" 2>/dev/null || shasum -a 256 "$(1)"; } | \
	    grep -Eo '[0-9a-fA-F]{64}' | head -n 1 | tr 'A-F' 'a-f'

$(srcdir)/src/dr_wav.h:
	$(CURL) -fsSL -o $@.tmp $(DR_LIBS_URL)/dr_wav.h || { rm -f $@.tmp; exit 1; }
	test "`$(call SHA256_OF,$@.tmp)`" = "$(DR_WAV_SHA256)" || \
	  { echo "$@: SHA-256 does not match" >&2; rm -f $@.tmp; exit 1; }
	mv -f $@.tmp $@

$(srcdir)/src/dr_flac.h:
	$(CURL) -fsSL -o $@.tmp $(DR_LIBS_URL)/dr_flac.h || { rm -f $@.tmp; exit 1; }
	test "`$(call SHA256_OF,$@.tmp)`" = "$(DR_FLAC_SHA256)" || \
	  { echo "$@: SHA-256 does not match" >&2; rm -f $@.tmp; exit 1; }
	mv -f $@.tmp $@

# tg-expert-cli (TG-38): a recording analysed from the command line, with the
# engine of the program and without its window (no interface, no audio device)
tg_expert_cli_SOURCES = src/cli.c \
		       src/algo.c \
		       src/algorithm_settings.c \
		       src/audio.c \
		       src/audio_clock.c \
		       src/audio_file.c \
		       src/computer.c \
		       src/config.c \
		       src/serializer.c \
		       src/session.c \
		       src/trend.c \
		       $(TG_HDRS)

# make tg-expert-cli-dbg: the same with the debug messages of the analysis
# on stderr (very many: redirect them, 2> debug.log)
tg_expert_cli_dbg_SOURCES = $(tg_expert_cli_SOURCES)
tg_expert_cli_dbg_CPPFLAGS = $(AM_CPPFLAGS) -DDEBUG
tg_expert_cli_dbg_CFLAGS = $(AM_CFLAGS) -ggdb
tg_expert_cli_dbg_LDFLAGS = $(AM_LDFLAGS)

tg_expert_dbg_SOURCES = $(tg_expert_SOURCES)
tg_expert_prf_SOURCES = $(tg_expert_SOURCES)
tg_expert_vlg_SOURCES = $(tg_expert_SOURCES)

LIBS = $(GTK_LIBS) \
       $(CAIRO_PDF_LIBS) \
       $(GTHREAD_LIBS) \
       $(PORTAUDIO_LIBS) \
       $(FFTW_LIBS) \
       -lpthread \
       -lm

AM_CPPFLAGS = -DPROGRAM_NAME=\"tg-expert\" -DVERSION=\"$(PACKAGE_VERSION)\" \
	      -DDOCDIR=\"$(docdir)\" -DLOCALEDIR=\"$(localedir)\"
tg_expert_dbg_CPPFLAGS = $(AM_CPPFLAGS) -DDEBUG

AM_CFLAGS = $(GTK_CFLAGS) \
	    $(CAIRO_PDF_CFLAGS) \
	    $(GTHREAD_CFLAGS) \
	    $(PORTAUDIO_CFLAGS) \
	    $(FFTW_CFLAGS)
tg_expert_dbg_CFLAGS = $(AM_CFLAGS) -ggdb
tg_expert_prf_CFLAGS = $(AM_CFLAGS) -pg
tg_expert_vlg_CFLAGS = $(AM_CFLAGS) -g

tg_expert_LDFLAGS = $(AM_LDFLAGS)
tg_expert_cli_LDFLAGS = $(AM_LDFLAGS)
tg_expert_dbg_LDFLAGS = $(AM_LDFLAGS)
tg_expert_prf_LDFLAGS = $(AM_LDFLAGS)
tg_expert_vlg_LDFLAGS = $(AM_LDFLAGS)

if HAVE_MSGFMT
tg_expert_dbg_DEPENDENCIES = po/stamp-locale
po/stamp-locale: $(srcdir)/po/es.po $(srcdir)/po/de.po
	$(MAKE) -C po
endif

if BE_WINDOWS
if HAVE_WINDRES
tg_expert_SOURCES += icons/tg-timer.rc
endif
tg_expert_LDFLAGS += -mwindows
tg_expert_cli_LDFLAGS += -mconsole
tg_expert_cli_dbg_LDFLAGS += -mconsole
tg_expert_dbg_LDFLAGS += -mconsole
tg_expert_prf_LDFLAGS += -mconsole
tg_expert_vlg_LDFLAGS += -mconsole
endif

desktopdir = $(datadir)/applications
dist_desktop_DATA = icons/tg-timer.desktop

mimedir = $(datadir)/mime/packages
dist_mime_DATA = icons/tg-timer.xml

dist_man_MANS = docs/tg-expert.1 docs/tg-expert-cli.1

# The user manual in English, Spanish and German, built with Typst when
# configure finds it. The program looks for tg-expert-manual-<lang>.pdf in
# $(docdir), then for the English tg-expert-manual.pdf.
if HAVE_TYPST
MANUALS = tg-expert-manual.pdf tg-expert-manual-es.pdf tg-expert-manual-de.pdf
doc_DATA = $(MANUALS)
CLEANFILES = $(MANUALS)
MANUAL_DIR = $(srcdir)/docs/manual
MANUAL_EN = $(srcdir)/version $(MANUAL_DIR)/main.typ $(MANUAL_DIR)/lib.typ \
	    $(MANUAL_DIR)/chapters/introduction.typ $(MANUAL_DIR)/chapters/installation.typ \
	    $(MANUAL_DIR)/chapters/first-start.typ $(MANUAL_DIR)/chapters/microphone.typ \
	    $(MANUAL_DIR)/chapters/main-window.typ $(MANUAL_DIR)/chapters/measuring.typ \
	    $(MANUAL_DIR)/chapters/algorithm.typ \
	    $(MANUAL_DIR)/chapters/trend.typ $(MANUAL_DIR)/chapters/calibration.typ \
	    $(MANUAL_DIR)/chapters/files.typ $(MANUAL_DIR)/chapters/recordings.typ $(MANUAL_DIR)/chapters/swiss_lever.typ \
	    $(MANUAL_DIR)/chapters/troubleshooting.typ \
	    $(MANUAL_DIR)/chapters/appendix.typ
MANUAL_ES = $(srcdir)/version $(MANUAL_DIR)/main-es.typ $(MANUAL_DIR)/lib.typ \
	    $(MANUAL_DIR)/es/introduction.typ $(MANUAL_DIR)/es/installation.typ \
	    $(MANUAL_DIR)/es/first-start.typ $(MANUAL_DIR)/es/microphone.typ \
	    $(MANUAL_DIR)/es/main-window.typ $(MANUAL_DIR)/es/measuring.typ \
	    $(MANUAL_DIR)/es/algorithm.typ \
	    $(MANUAL_DIR)/es/trend.typ $(MANUAL_DIR)/es/calibration.typ \
	    $(MANUAL_DIR)/es/files.typ $(MANUAL_DIR)/es/recordings.typ $(MANUAL_DIR)/es/swiss_lever.typ \
	    $(MANUAL_DIR)/es/troubleshooting.typ \
	    $(MANUAL_DIR)/es/appendix.typ
MANUAL_DE = $(srcdir)/version $(MANUAL_DIR)/main-de.typ $(MANUAL_DIR)/lib.typ \
	    $(MANUAL_DIR)/de/introduction.typ $(MANUAL_DIR)/de/installation.typ \
	    $(MANUAL_DIR)/de/first-start.typ $(MANUAL_DIR)/de/microphone.typ \
	    $(MANUAL_DIR)/de/main-window.typ $(MANUAL_DIR)/de/measuring.typ \
	    $(MANUAL_DIR)/de/algorithm.typ \
	    $(MANUAL_DIR)/de/trend.typ $(MANUAL_DIR)/de/calibration.typ \
	    $(MANUAL_DIR)/de/files.typ $(MANUAL_DIR)/de/recordings.typ $(MANUAL_DIR)/de/swiss_lever.typ \
	    $(MANUAL_DIR)/de/troubleshooting.typ \
	    $(MANUAL_DIR)/de/appendix.typ
TYPST_FLAGS = --root "$(srcdir)"
tg-expert-manual.pdf: $(MANUAL_EN)
	$(TYPST) compile $(TYPST_FLAGS) $(MANUAL_DIR)/main.typ $@
tg-expert-manual-es.pdf: $(MANUAL_ES)
	$(TYPST) compile $(TYPST_FLAGS) $(MANUAL_DIR)/main-es.typ $@
tg-expert-manual-de.pdf: $(MANUAL_DE)
	$(TYPST) compile $(TYPST_FLAGS) $(MANUAL_DIR)/main-de.typ $@
manual: $(MANUALS)

# Generated web files go into pages/ in the build tree.
PAGES_DIR = $(srcdir)/pages
PAGES_SRC = $(wildcard $(PAGES_DIR)/*.typ)
PAGES_HTML = $(patsubst $(PAGES_DIR)/%.typ,pages/%.html,$(PAGES_SRC))

MANUAL_HTML = pages/tg-expert-manual.html \
              pages/tg-expert-manual-es.html \
              pages/tg-expert-manual-de.html

CLEANFILES += $(PAGES_HTML) $(MANUAL_HTML)

TYPST_HTML_FLAGS = $(TYPST_FLAGS) --features html --format html

pages/%.html: $(PAGES_DIR)/%.typ
	$(MKDIR_P) "$(@D)"
	$(TYPST) compile $(TYPST_HTML_FLAGS) "$<" "$@"

pages/tg-expert-manual.html: $(MANUAL_EN)
	$(MKDIR_P) "$(@D)"
	$(TYPST) compile $(TYPST_HTML_FLAGS) "$(MANUAL_DIR)/main.typ" "$@"

pages/tg-expert-manual-es.html: $(MANUAL_ES)
	$(MKDIR_P) "$(@D)"
	$(TYPST) compile $(TYPST_HTML_FLAGS) "$(MANUAL_DIR)/main-es.typ" "$@"

pages/tg-expert-manual-de.html: $(MANUAL_DE)
	$(MKDIR_P) "$(@D)"
	$(TYPST) compile $(TYPST_HTML_FLAGS) "$(MANUAL_DIR)/main-de.typ" "$@"

pages: $(PAGES_HTML) $(MANUAL_HTML)
else
manual:
	@echo "Typst was not found when configure ran. Install it (https://typst.app)" >&2
	@echo "and run ./configure again to build the user manual." >&2
	@exit 1
pages:
	@echo "Typst was not found when configure ran. Install it (https://typst.app)" >&2
	@echo "and run ./configure again to build web pages." >&2
	@exit 1
endif
.PHONY: manual pages

EXTRA_DIST = autogen.sh \
	     icons \
	     packaging \
	     docs/manual \
	     docs/quality \
	     tools \
	     version \
	     LICENSE \
	     README.md \
	     BUILDING.md \
	     CHANGELOG.md \
	     src/dr_wav.h \
	     src/dr_flac.h
# dr_wav.h and dr_flac.h go in the source tarball (they are downloaded before
# make dist, as BUILT_SOURCES), so that it builds without the network, as
# debuild does

.rc.o:
	$(WINDRES) $< -O coff -o $@

# Test programs in tests/, each with its own main(). "make test" builds them
# and the debug build; "make test-run" also runs them all, then the built-in
# tests of the debug build ("tg-expert-dbg test"), and fails if any fails.
# Some include the source file they test (#include "../src/x.c"), so that
# file is not linked again; tests/stubs.c and tests/stubs_output.c stand in
# for the parts of interface.c and output_panel.c they do not link.
EXTRA_PROGRAMS += tests/algorithm_settings \
		  tests/algorithm_trace \
		  tests/algorithm_trace_release \
		  tests/algorithm_trim \
		  tests/calibration_fallback \
		  tests/correlations \
		  tests/detection_status \
		  tests/detection_status_debug \
		  tests/rate_only \
		  tests/render_preview \
		  tests/serializer_metadata \
		  tests/session_delete \
		  tests/cli \
		  tests/session_file \
		  tests/trend_be_ranges \
		  tests/trend_readings \
		  tests/positional \
		  tests/guided \
		  tests/audio_push

tests_algorithm_settings_SOURCES = tests/algorithm_settings.c
tests_algorithm_trace_SOURCES = tests/algorithm_trace.c src/render.c src/waveform_render.c
tests_algorithm_trace_CPPFLAGS = $(AM_CPPFLAGS) -DDEBUG
tests_algorithm_trace_release_SOURCES = $(tests_algorithm_trace_SOURCES)
tests_algorithm_trim_SOURCES = tests/algorithm_trim.c
tests_calibration_fallback_SOURCES = tests/calibration_fallback.c tests/stubs.c \
		  src/algo.c src/algorithm_settings.c src/audio.c src/audio_clock.c
tests_correlations_SOURCES = tests/correlations.c tests/stubs.c tests/stubs_output.c \
		  src/algorithm_settings.c src/audio_clock.c src/render.c src/trend.c
tests_detection_status_SOURCES = tests/detection_status.c tests/stubs.c \
		  src/algo.c src/algorithm_settings.c src/audio.c src/audio_clock.c src/computer.c \
		  src/correlations.c src/paperstrip_render.c src/render.c src/trend.c \
		  src/trend_render.c src/waveform_render.c
tests_detection_status_debug_SOURCES = $(tests_detection_status_SOURCES)
tests_detection_status_debug_CPPFLAGS = $(AM_CPPFLAGS) -DDEBUG
tests_rate_only_SOURCES = tests/rate_only.c tests/stubs.c \
		  src/algo.c src/algorithm_settings.c src/audio.c src/audio_clock.c \
		  src/serializer.c src/trend.c
tests_render_preview_SOURCES = tests/render_preview.c \
		  src/audio_clock.c src/correlations.c src/paperstrip_render.c src/positional.c src/render.c \
		  src/report.c src/serializer.c src/session.c src/trend.c src/trend_render.c \
		  src/waveform_render.c
tests_serializer_metadata_SOURCES = tests/serializer_metadata.c tests/stubs.c \
		  src/algo.c src/algorithm_settings.c src/audio.c src/audio_clock.c \
		  src/serializer.c src/trend.c
tests_session_delete_SOURCES = tests/session_delete.c tests/stubs.c \
		  src/algo.c src/algorithm_settings.c src/audio.c src/audio_clock.c \
		  src/serializer.c src/session.c src/trend.c
tests_session_file_SOURCES = tests/session_file.c
# Includes src/cli.c; links what tg-expert-cli links, without stubs.c (cli.c
# has its own error() and preset_bph)
tests_cli_SOURCES = tests/cli.c \
		  src/algo.c src/algorithm_settings.c src/audio.c src/audio_clock.c \
		  src/audio_file.c src/computer.c src/config.c src/serializer.c src/session.c \
		  src/trend.c
tests_trend_be_ranges_SOURCES = tests/trend_be_ranges.c tests/stubs.c \
		  src/algorithm_settings.c src/audio_clock.c src/trend.c
tests_positional_SOURCES = tests/positional.c tests/stubs.c \
		  src/algorithm_settings.c src/audio_clock.c src/positional.c src/trend.c
tests_guided_SOURCES = tests/guided.c tests/stubs.c tests/stubs_output.c \
		  src/algorithm_settings.c src/audio_clock.c src/guided.c src/positional.c src/trend.c
# Includes src/audio.c (to reach its static functions), so it is not linked again
tests_audio_push_SOURCES = tests/audio_push.c tests/stubs.c \
		  src/algo.c src/algorithm_settings.c src/audio_clock.c
tests_trend_readings_SOURCES = tests/trend_readings.c tests/stubs.c \
		  src/algo.c src/algorithm_settings.c src/audio.c src/audio_clock.c \
		  src/computer.c src/trend.c

# Run without arguments; render_preview is run apart, it writes two PDFs
TEST_RUN = tests/algorithm_settings$(EXEEXT) \
	   tests/algorithm_trace$(EXEEXT) \
	   tests/algorithm_trace_release$(EXEEXT) \
	   tests/algorithm_trim$(EXEEXT) \
	   tests/calibration_fallback$(EXEEXT) \
	   tests/correlations$(EXEEXT) \
	   tests/detection_status$(EXEEXT) \
	   tests/detection_status_debug$(EXEEXT) \
	   tests/rate_only$(EXEEXT) \
	   tests/serializer_metadata$(EXEEXT) \
	   tests/session_delete$(EXEEXT) \
	   tests/cli$(EXEEXT) \
	   tests/session_file$(EXEEXT) \
	   tests/trend_be_ranges$(EXEEXT) \
	   tests/trend_readings$(EXEEXT) \
	   tests/positional$(EXEEXT) \
	   tests/guided$(EXEEXT) \
	   tests/audio_push$(EXEEXT)
# Not "..._PROGRAMS": automake would take it for programs to install
TEST_BUILD = $(TEST_RUN) tests/render_preview$(EXEEXT)
MOSTLYCLEANFILES += render-preview.pdf report-preview.pdf

# BUILT_SOURCES (dr_wav.h, dr_flac.h) are only made before all, check and
# install, so "make test" on a tree without them would compile audio_file.c
# first. The sub-make starts after they are downloaded.
test: $(BUILT_SOURCES)
	$(MAKE) $(AM_MAKEFLAGS) test-build
test-build: $(TEST_BUILD) tg-expert-dbg$(EXEEXT)

test-run: test
	@failed=""; \
	for t in $(TEST_RUN); do \
		echo "== $$t"; \
		./$$t || failed="$$failed $$t"; \
	done; \
	echo "== tests/render_preview$(EXEEXT) (writes render-preview.pdf and report-preview.pdf)"; \
	./tests/render_preview$(EXEEXT) render-preview.pdf || failed="$$failed tests/render_preview$(EXEEXT)"; \
	echo "== tg-expert-dbg test"; \
	./tg-expert-dbg$(EXEEXT) test || failed="$$failed tg-expert-dbg"; \
	if test -n "$$failed"; then \
		echo "FAILED:$$failed"; exit 1; \
	fi; \
	echo "All tests passed"
.PHONY: test test-build test-run

valgrind: tg-expert-vlg
	valgrind --leak-check=full -v --num-callers=99 --suppressions=.valgrind.supp ./$^
.PHONY: valgrind

# Software quality (docs/quality/PLAN.md). Python is only needed for these.
PYINTERP = $(shell command -v python3 || command -v python)

# make metrics: rewrite docs/quality/baseline.md (size, comments, complexity,
# callers, coupling). make check-metrics: fail if a function over a threshold
# of tools/quality/thresholds.json is not in complexity-exceptions.txt.
metrics:
	$(PYINTERP) $(srcdir)/tools/metrics.py --root $(srcdir) \
		--out $(srcdir)/docs/quality/baseline.md
check-metrics:
	$(PYINTERP) $(srcdir)/tools/metrics.py --root $(srcdir) --check

# make coverage: builds a copy of the tree in build-cov/ with gcov
# instrumentation, runs the tests and writes build-cov/coverage/ (needs gcovr)
coverage:
	sh $(srcdir)/tools/coverage.sh

# make quality: the checks that can run here, before tagging a release
quality: check-metrics test-run

# Code style (docs/CODING-STYLE.md). The files are the ones git tracks, so the
# downloaded src/dr_*.h are left out. make format rewrites them with
# clang-format; make format-check only lists what it would change.
CLANG_FORMAT = clang-format
FORMAT_FILES = $(shell cd $(srcdir) && git ls-files 'src/*.c' 'src/*.h' 'tests/*.c' 2>/dev/null)
format:
	cd $(srcdir) && $(CLANG_FORMAT) -i $(FORMAT_FILES)
format-check:
	cd $(srcdir) && $(CLANG_FORMAT) --dry-run --Werror $(FORMAT_FILES)

# make lint: compiler warnings (-Wall -Wextra) and cppcheck. Any finding makes
# it fail; the code has none (phase 1b of the plan). To only list them:
# make lint LINTFLAGS= CPPCHECK_EXIT=0
LINTFLAGS = -Werror
CPPCHECK = cppcheck
CPPCHECK_EXIT = 1
LINT_CFILES = $(sort $(filter %.c,$(tg_expert_SOURCES) $(tg_expert_cli_SOURCES)))
lint: lint-gcc lint-cppcheck
lint-gcc: $(DR_LIBS)
	@status=0; for f in $(LINT_CFILES); do \
		$(CC) -fsyntax-only -Wall -Wextra $(LINTFLAGS) $(DEFS) $(tg_expert_dbg_CPPFLAGS) \
			$(AM_CFLAGS) -I$(srcdir)/src $(srcdir)/$$f || \
			{ echo "lint-gcc: $$f failed"; status=1; }; \
	done; exit $$status
lint-cppcheck:
	$(CPPCHECK) --enable=warning,performance,portability --inline-suppr --quiet \
		--suppressions-list=$(srcdir)/tools/quality/cppcheck-suppressions.txt \
		--include=$(srcdir)/tools/quality/cppcheck-defs.h \
		--template='{file}:{line}:{column}: {severity}: {message} [{id}]' \
		--error-exitcode=$(CPPCHECK_EXIT) -I $(srcdir)/src \
		$(addprefix $(srcdir)/,$(LINT_CFILES))
# make check-headers: every header compiles on its own (includes what it uses)
check-headers: $(DR_LIBS)
	@status=0; for h in $(TG_HDRS); do \
		echo "#include \"$$(basename $$h)\"" | \
		$(CC) -fsyntax-only -x c -Wall -Wextra $(LINTFLAGS) $(DEFS) $(tg_expert_dbg_CPPFLAGS) \
			$(AM_CFLAGS) -I$(srcdir)/src - || \
			{ echo "check-headers: $$h failed"; status=1; }; \
	done; exit $$status
.PHONY: metrics check-metrics coverage quality format format-check lint lint-gcc lint-cppcheck check-headers

# Memory verification (docs/quality/PLAN.md, phase 2).
# make test-asan: a copy of the tree in build-asan/ built with AddressSanitizer
# and UBSan, and its tests (needs the CLANG64 shell on MSYS2; see
# tools/sanitize.sh; WITH_CORPUS=1 adds a corpus recording).
# make test-valgrind: the test programs under Valgrind (Linux), as test-run.
# make cli-valgrind: tg-expert-cli under Valgrind on a corpus recording (needs
# the corpus, which is not in the repository yet).
VALGRIND = valgrind
VALGRINDFLAGS = -q --error-exitcode=99 --leak-check=full --errors-for-leak-kinds=definite \
		--suppressions=$(srcdir)/.valgrind.supp
test-asan:
	sh $(srcdir)/tools/sanitize.sh
test-valgrind: test
	@failed=""; \
	for t in $(TEST_RUN); do \
		echo "== valgrind $$t"; \
		$(VALGRIND) $(VALGRINDFLAGS) ./$$t || failed="$$failed $$t"; \
	done; \
	if test -n "$$failed"; then echo "FAILED:$$failed"; exit 1; fi; \
	echo "All tests are clean under Valgrind"
cli-valgrind: $(BUILT_SOURCES)
	$(MAKE) $(AM_MAKEFLAGS) tg-expert-cli$(EXEEXT)
	sh $(srcdir)/tools/cli-valgrind.sh ./tg-expert-cli$(EXEEXT)
.PHONY: test-asan test-valgrind cli-valgrind
