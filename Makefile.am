SUBDIRS = icons po
bin_PROGRAMS = tg-expert tg-expert-cli
EXTRA_PROGRAMS = tg-expert-dbg \
		 tg-expert-cli-dbg \
		 tg-expert-prf \
		 tg-expert-vlg
MOSTLYCLEANFILES = $(EXTRA_PROGRAMS) $(RESOURCES_C)

# One header per module (docs/quality/PLAN.md, phase 3); src/tg.h includes them all.
# make check-headers compiles each one on its own.
TG_HDRS = src/tg.h \
	  src/core/algo.h \
	  src/core/algorithm_settings.h \
	  src/core/audio.h \
	  src/core/audio_buffer.h \
	  src/core/audio_clock.h \
	  src/core/audio_file.h \
	  src/ui/audio_settings.h \
	  src/core/input_level.h \
	  src/ui/input_volume.h \
	  src/core/beat_zero.h \
	  src/core/computer.h \
	  src/core/config_file.h \
	  src/ui/render/correlations.h \
	  src/core/debug.h \
	  src/core/format.h \
	  src/core/guided.h \
	  src/ui/guided_dialog.h \
	  src/core/reserve.h \
	  src/ui/reserve_dialog.h \
	  src/core/compare.h \
	  src/ui/compare_dialog.h \
	  src/ui/interface.h \
	  src/ui/interface_internal.h \
	  src/core/measurement.h \
	  src/ui/notes_panel.h \
	  src/ui/output_panel.h \
	  src/ui/render/paperstrip_render.h \
	  src/core/positional.h \
	  src/ui/positional_dialog.h \
	  src/ui/render/render.h \
	  src/ui/render/report.h \
	  src/ui/report_dialog.h \
	  src/ui/report_settings.h \
	  src/core/serializer.h \
	  src/core/session.h \
	  src/core/tg_alloc.h \
	  src/core/tg_config.h \
	  src/core/trend.h \
	  src/ui/render/trend_render.h \
	  src/core/watch_position.h \
	  src/ui/render/waveform_render.h \
	  src/ui/ui_dialog.h \
	  src/ui/ui_gtk.h \
	  src/ui/ui_style.h

# The program without its main() (src/ui/main.c): the tests of the window link it too
APP_SOURCES = src/core/algo.c \
		   src/ui/algorithm_dialog.c \
		   src/core/algorithm_settings.c \
		   src/core/audio.c \
		   src/core/audio_analysis.c \
		   src/core/audio_input.c \
		   src/core/audio_clock.c \
		   src/core/audio_file.c \
		   src/ui/audio_settings.c \
		   src/core/input_level.c \
		   src/ui/input_volume.c \
		   src/ui/input_volume_windows.c \
		   src/ui/input_volume_macos.c \
		   src/ui/input_volume_pulse.c \
		   src/core/beat_zero.c \
		   src/core/computer.c \
		   src/core/config.c \
		   src/ui/render/correlations.c \
		   src/core/guided.c \
		   src/ui/guided_dialog.c \
		   src/core/reserve.c \
		   src/ui/reserve_dialog.c \
		   src/core/compare.c \
		   src/ui/compare_dialog.c \
		   src/ui/interface.c \
		   src/ui/interface_file_player.c \
		   src/ui/interface_menu.c \
		   src/ui/interface_power.c \
		   src/ui/interface_marks.c \
		   src/ui/interface_combine.c \
		   src/ui/interface_runs.c \
		   src/ui/interface_session.c \
		   src/ui/interface_recovery.c \
		   src/ui/interface_tabs.c \
		   src/ui/interface_watch.c \
		   src/ui/notes_panel.c \
		   src/ui/output_panel.c \
		   src/ui/render/paperstrip_render.c \
		   src/core/positional.c \
		   src/ui/positional_dialog.c \
		   src/ui/render/render.c \
		   src/ui/render/report.c \
		   src/ui/report_dialog.c \
		   src/ui/report_settings.c \
		   src/core/serializer.c \
		   src/core/session.c \
		   src/core/trend.c \
		   src/ui/render/trend_render.c \
		   src/ui/render/waveform_render.c \
		   src/ui/ui_dialog.c \
		   src/ui/ui_style.c \
		   src/core/watch_position.c \
		   src/core/debug.c \
		   src/core/measurement.c \
		   src/core/error.c \
		   src/core/format.c

tg_expert_SOURCES = src/ui/main.c $(APP_SOURCES) $(TG_HDRS)

# dr_wav and dr_flac (mackron/dr_libs, public domain or MIT-0) read WAV and
# FLAC recordings in src/core/audio_file.c. They are not kept in the repository:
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
BUILT_SOURCES = $(DR_LIBS) $(RESOURCES_C)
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
tg_expert_cli_SOURCES = src/cli/cli.c \
		       src/core/algo.c \
		       src/core/algorithm_settings.c \
		       src/core/audio.c \
		       src/core/audio_analysis.c \
		       src/core/audio_input.c \
		       src/core/audio_clock.c \
		       src/core/audio_file.c \
		       src/core/beat_zero.c \
		       src/core/computer.c \
		       src/core/config.c \
		       src/core/serializer.c \
		       src/core/session.c \
		       src/core/trend.c \
		       src/core/debug.c \
		       src/core/error.c \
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

# The pictures of the positions of the watch, in the program and in the manual
POSITIONS_DIR = icons/positions
POSITIONS = $(POSITIONS_DIR)/position-du.svg $(POSITIONS_DIR)/position-dd.svg \
	    $(POSITIONS_DIR)/position-cu.svg $(POSITIONS_DIR)/position-cd.svg \
	    $(POSITIONS_DIR)/position-cl.svg $(POSITIONS_DIR)/position-cr.svg
# The stylesheet of the window and the pictures of the positions are compiled into
# the program: glib-compile-resources writes src/ui/resources.c from
# src/ui/tg-expert.gresource.xml, and ui_style.c loads it from there
RESOURCES_XML = src/ui/tg-expert.gresource.xml
RESOURCES_FILES = src/ui/style.css $(POSITIONS)
RESOURCES_C = src/ui/resources.c
$(RESOURCES_C): $(srcdir)/$(RESOURCES_XML) $(addprefix $(srcdir)/,$(RESOURCES_FILES))
	@mkdir -p src/ui
	$(GLIB_COMPILE_RESOURCES) --target=$@ --sourcedir=$(srcdir)/src/ui \
		--sourcedir=$(srcdir)/$(POSITIONS_DIR) --generate-source $(srcdir)/$(RESOURCES_XML)
nodist_tg_expert_SOURCES = $(RESOURCES_C)
nodist_tg_expert_dbg_SOURCES = $(RESOURCES_C)
nodist_tg_expert_prf_SOURCES = $(RESOURCES_C)
nodist_tg_expert_vlg_SOURCES = $(RESOURCES_C)

LIBS = $(GTK_LIBS) \
       $(CAIRO_PDF_LIBS) \
       $(GTHREAD_LIBS) \
       $(PORTAUDIO_LIBS) \
       $(FFTW_LIBS) \
       $(PULSE_LIBS) \
       $(INPUT_VOLUME_LIBS) \
       -lpthread \
       -lm

# Where the headers are (src/tg.h includes them all): a file includes "x.h" whatever
# the folder of x.h. The sources are in src/core (the analysis, no widgets), src/cli,
# src/ui (the window) and src/ui/render (drawing, from the data alone).
SRC_INCLUDES = -I$(srcdir)/src -I$(srcdir)/src/core -I$(srcdir)/src/cli -I$(srcdir)/src/ui \
	       -I$(srcdir)/src/ui/render
AM_CPPFLAGS = $(SRC_INCLUDES) -DPROGRAM_NAME=\"tg-expert\" -DVERSION=\"$(PACKAGE_VERSION)\" \
	      -DDOCDIR=\"$(docdir)\" -DLOCALEDIR=\"$(localedir)\" -DFONTDIR=\"$(fontsdir)\"
tg_expert_dbg_CPPFLAGS = $(AM_CPPFLAGS) -DDEBUG

AM_CFLAGS = $(GTK_CFLAGS) $(GTK_VERSION_DEFS) \
	    $(CAIRO_PDF_CFLAGS) \
	    $(GTHREAD_CFLAGS) \
	    $(PORTAUDIO_CFLAGS) \
	    $(PULSE_CFLAGS) \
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

# Inter, the font of the PDF report: the same files as the manual's, installed
# in share/tg-expert/fonts and registered by the program with fontconfig
# (src/ui/render/report.c). Nothing is installed in the system's fonts.
fontsdir = $(pkgdatadir)/fonts
dist_fonts_DATA = docs/manual/fonts/Inter-Regular.otf \
		  docs/manual/fonts/Inter-Bold.otf \
		  docs/manual/fonts/Inter-Italic.otf \
		  docs/manual/fonts/OFL.txt

# The user manual in English, Spanish and German, built with Typst when
# configure finds it. The program looks for tg-expert-manual-<lang>.pdf in
# $(docdir), then for the English tg-expert-manual.pdf.
if HAVE_TYPST
MANUALS = tg-expert-manual.pdf tg-expert-manual-es.pdf tg-expert-manual-de.pdf
doc_DATA = $(MANUALS)
CLEANFILES = $(MANUALS)
MANUAL_DIR = $(srcdir)/docs/manual
MANUAL_EN = $(srcdir)/version $(MANUAL_DIR)/main.typ $(MANUAL_DIR)/lib.typ \
	    $(MANUAL_DIR)/chapters/introduction.typ $(MANUAL_DIR)/chapters/quick-start.typ \
	    $(MANUAL_DIR)/chapters/installation.typ \
	    $(MANUAL_DIR)/chapters/first-start.typ $(MANUAL_DIR)/chapters/microphone.typ \
	    $(MANUAL_DIR)/chapters/main-window.typ $(MANUAL_DIR)/chapters/measuring.typ \
	    $(MANUAL_DIR)/chapters/algorithm.typ \
	    $(MANUAL_DIR)/chapters/trend.typ $(MANUAL_DIR)/chapters/calibration.typ \
	    $(MANUAL_DIR)/chapters/files.typ $(MANUAL_DIR)/chapters/recordings.typ $(MANUAL_DIR)/chapters/swiss_lever.typ \
	    $(MANUAL_DIR)/chapters/troubleshooting.typ \
	    $(MANUAL_DIR)/chapters/appendix.typ
MANUAL_ES = $(srcdir)/version $(MANUAL_DIR)/main-es.typ $(MANUAL_DIR)/lib.typ \
	    $(MANUAL_DIR)/es/introduction.typ $(MANUAL_DIR)/es/quick-start.typ \
	    $(MANUAL_DIR)/es/installation.typ \
	    $(MANUAL_DIR)/es/first-start.typ $(MANUAL_DIR)/es/microphone.typ \
	    $(MANUAL_DIR)/es/main-window.typ $(MANUAL_DIR)/es/measuring.typ \
	    $(MANUAL_DIR)/es/algorithm.typ \
	    $(MANUAL_DIR)/es/trend.typ $(MANUAL_DIR)/es/calibration.typ \
	    $(MANUAL_DIR)/es/files.typ $(MANUAL_DIR)/es/recordings.typ $(MANUAL_DIR)/es/swiss_lever.typ \
	    $(MANUAL_DIR)/es/troubleshooting.typ \
	    $(MANUAL_DIR)/es/appendix.typ
MANUAL_DE = $(srcdir)/version $(MANUAL_DIR)/main-de.typ $(MANUAL_DIR)/lib.typ \
	    $(MANUAL_DIR)/de/introduction.typ $(MANUAL_DIR)/de/quick-start.typ \
	    $(MANUAL_DIR)/de/installation.typ \
	    $(MANUAL_DIR)/de/first-start.typ $(MANUAL_DIR)/de/microphone.typ \
	    $(MANUAL_DIR)/de/main-window.typ $(MANUAL_DIR)/de/measuring.typ \
	    $(MANUAL_DIR)/de/algorithm.typ \
	    $(MANUAL_DIR)/de/trend.typ $(MANUAL_DIR)/de/calibration.typ \
	    $(MANUAL_DIR)/de/files.typ $(MANUAL_DIR)/de/recordings.typ $(MANUAL_DIR)/de/swiss_lever.typ \
	    $(MANUAL_DIR)/de/troubleshooting.typ \
	    $(MANUAL_DIR)/de/appendix.typ
TYPST_FLAGS = --root "$(srcdir)" --font-path "$(MANUAL_DIR)/fonts"
# The drawings of the manual are the same in every language
$(MANUALS) $(MANUAL_HTML): $(MANUAL_DIR)/diagrams.typ $(addprefix $(srcdir)/,$(POSITIONS))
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

# The screenshots of the manual, made by tests/manual_shots.c. They are in the
# repository, and no other target makes them: it takes about 15 minutes and
# needs a display. Each language can be made alone. The pictures are copied
# when all those of the language are done, made smaller by pngquant (to 256
# colours, which a screenshot hardly shows): a third of the size, in the
# repository and in the manual.
SCREENSHOTS = screenshots-en screenshots-es screenshots-de screenshots-common
screenshots: $(SCREENSHOTS)
$(SCREENSHOTS): tests/manual_shots$(EXEEXT) po/stamp-locale
	@set -e; \
	lang=$(@:screenshots-%=%); new=tmp/$@; \
	case $$lang in \
	en|common) images="$(MANUAL_DIR)/images";; \
	*) images="$(MANUAL_DIR)/images/$$lang";; \
	esac; \
	rm -rf $$new; $(MKDIR_P) $$new "$$images"; \
	./tests/manual_shots$(EXEEXT) $$lang $$new; \
	if test $$lang != common; then \
		cp "$(MANUAL_DIR)/report-page.typ" $$new; \
		$(TYPST) compile --ppi 200 $$new/report-page.typ $$new/pdf-export.png; \
	fi; \
	if test -n "$(PNGQUANT)"; then \
		$(PNGQUANT) --force --skip-if-larger --quality=70-95 --strip --ext .png $$new/*.png || \
			{ s=$$?; test $$s -eq 98 -o $$s -eq 99; }; \
	else \
		echo "$@: pngquant was not found: the pictures are not made smaller" >&2; \
	fi; \
	cp $$new/*.png "$$images"; \
	rm -rf $$new
else
manual:
	@echo "Typst was not found when configure ran. Install it (https://typst.app)" >&2
	@echo "and run ./configure again to build the user manual." >&2
	@exit 1
pages:
	@echo "Typst was not found when configure ran. Install it (https://typst.app)" >&2
	@echo "and run ./configure again to build web pages." >&2
	@exit 1
screenshots:
	@echo "Typst was not found when configure ran. Install it (https://typst.app)" >&2
	@echo "and run ./configure again to make the screenshots." >&2
	@exit 1
endif
.PHONY: manual pages screenshots $(SCREENSHOTS)

# The documentation of the source code (Doxyfile), for the web pages: in
# pages/api, which the Pages build of the CI publishes next to the manual.
if HAVE_DOXYGEN
api:
	rm -rf pages/api
	$(MKDIR_P) pages/api
	TG_VERSION="$(VERSION)" TG_SRCDIR="$(abs_srcdir)" TG_OUTPUT="$(abs_builddir)/pages/api" \
		$(DOXYGEN) $(srcdir)/Doxyfile
else
api:
	@echo "Doxygen was not found when configure ran. Install it and run ./configure" >&2
	@echo "again to build the documentation of the source code." >&2
	@exit 1
endif
.PHONY: api

clean-local:
	rm -rf pages/api

EXTRA_DIST = autogen.sh \
	     Doxyfile \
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
	     src/dr_flac.h \
	     $(RESOURCES_XML) \
	     $(RESOURCES_FILES)
# dr_wav.h and dr_flac.h go in the source tarball (they are downloaded before
# make dist, as BUILT_SOURCES), so that it builds without the network, as
# debuild does

.rc.o:
	$(WINDRES) $< -O coff -o $@

# Test programs in tests/, each with its own main(). "make test" builds them
# and the debug build; "make test-run" also runs them all, then the built-in
# tests of the debug build ("tg-expert-dbg test"), and fails if any fails.
# Some include the source file they test (#include "../src/x.c"), so that
# file is not linked again. Only the tests of the window (tests/ui_*.c) link the window;
# in the others tests/stubs_output.c stands in for the two combo boxes of the output panel
# that correlations.c calls.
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
		  tests/reserve \
		  tests/compare \
		  tests/input_level \
		  tests/audio_push \
		  tests/audio_device \
		  tests/measurement \
		  tests/beat_zero \
		  tests/config \
		  tests/trend_delete \
		  tests/ui_dialogs \
		  tests/ui_session \
		  tests/ui_runs \
		  tests/ui_recording \
		  tests/ui_panels \
		  tests/ui_tools \
		  tests/ui_letterhead \
		  tests/manual_shots

# What most tests link: the real error() and the names of the positions
TEST_COMMON = src/core/error.c src/core/watch_position.c
# The input of the audio and its analysis, without a sound card (beat_zero.c: for computer.c)
TEST_AUDIO = src/core/algo.c src/core/algorithm_settings.c src/core/audio.c \
	     src/core/audio_analysis.c src/core/audio_input.c src/core/audio_clock.c \
	     src/core/beat_zero.c

# Includes src/core/algorithm_settings.c and src/ui/algorithm_dialog.c, with
# their own error(), request_algorithm_restart() and algorithm_dialog_state_changed()
tests_algorithm_settings_SOURCES = tests/algorithm_settings.c
tests_algorithm_trace_SOURCES = tests/algorithm_trace.c src/ui/render/render.c \
		  src/ui/render/waveform_render.c
tests_algorithm_trace_CPPFLAGS = $(AM_CPPFLAGS) -DDEBUG
tests_algorithm_trace_release_SOURCES = $(tests_algorithm_trace_SOURCES)
tests_algorithm_trim_SOURCES = tests/algorithm_trim.c
tests_calibration_fallback_SOURCES = tests/calibration_fallback.c $(TEST_COMMON) $(TEST_AUDIO)
# The output panel (two combos of the window) is the only thing stubbed
tests_correlations_SOURCES = tests/correlations.c tests/stubs_output.c $(TEST_COMMON) \
		  src/core/algorithm_settings.c src/core/audio_clock.c src/core/format.c \
		  src/ui/render/render.c src/core/trend.c
# Includes src/ui/output_panel.c, whose questions use src/ui/ui_dialog.c
tests_detection_status_SOURCES = tests/detection_status.c $(TEST_COMMON) $(TEST_AUDIO) \
		  src/ui/ui_dialog.c src/core/computer.c src/ui/render/correlations.c src/core/format.c \
		  src/ui/render/paperstrip_render.c src/ui/render/render.c src/core/trend.c \
		  src/ui/render/trend_render.c src/ui/render/waveform_render.c
tests_detection_status_debug_SOURCES = $(tests_detection_status_SOURCES)
tests_detection_status_debug_CPPFLAGS = $(AM_CPPFLAGS) -DDEBUG
tests_rate_only_SOURCES = tests/rate_only.c $(TEST_COMMON) $(TEST_AUDIO) \
		  src/core/serializer.c src/core/trend.c
tests_render_preview_SOURCES = tests/render_preview.c src/core/audio_clock.c \
		  src/ui/render/correlations.c src/core/format.c src/ui/render/paperstrip_render.c \
		  src/core/positional.c src/core/compare.c src/ui/render/render.c src/ui/render/report.c \
		  src/core/serializer.c src/core/session.c src/core/trend.c \
		  src/ui/render/trend_render.c src/ui/render/waveform_render.c \
		  src/core/watch_position.c
tests_serializer_metadata_SOURCES = tests/serializer_metadata.c $(TEST_COMMON) $(TEST_AUDIO) \
		  src/core/serializer.c src/core/trend.c
tests_session_delete_SOURCES = tests/session_delete.c $(TEST_COMMON) $(TEST_AUDIO) \
		  src/core/serializer.c src/core/session.c src/core/trend.c
tests_session_file_SOURCES = tests/session_file.c
# TG-45: deleting a range of the Trend. Includes src/core/computer.c, like serializer_metadata
tests_trend_delete_SOURCES = tests/trend_delete.c $(TEST_COMMON) $(TEST_AUDIO) \
		  src/core/serializer.c src/core/trend.c
# Includes src/cli/cli.c; links what tg-expert-cli links
tests_cli_SOURCES = tests/cli.c $(TEST_AUDIO) \
		  src/core/audio_file.c src/core/computer.c src/core/config.c src/core/error.c \
		  src/core/serializer.c src/core/session.c src/core/trend.c
tests_trend_be_ranges_SOURCES = tests/trend_be_ranges.c $(TEST_COMMON) \
		  src/core/algorithm_settings.c src/core/audio_clock.c src/core/trend.c
tests_positional_SOURCES = tests/positional.c $(TEST_COMMON) \
		  src/core/algorithm_settings.c src/core/audio_clock.c src/core/positional.c \
		  src/core/trend.c
tests_guided_SOURCES = tests/guided.c tests/stubs_output.c $(TEST_COMMON) \
		  src/core/algorithm_settings.c src/core/audio_clock.c src/core/format.c \
		  src/core/guided.c src/core/positional.c src/core/trend.c
tests_reserve_SOURCES = tests/reserve.c tests/stubs_output.c $(TEST_COMMON) \
		  src/core/algorithm_settings.c src/core/audio_clock.c src/core/format.c \
		  src/core/reserve.c src/core/trend.c
tests_input_level_SOURCES = tests/input_level.c src/core/input_level.c src/ui/input_volume.c \
	src/ui/input_volume_windows.c src/ui/input_volume_macos.c src/ui/input_volume_pulse.c
tests_compare_SOURCES = tests/compare.c tests/stubs_output.c $(TEST_COMMON) \
		  src/core/algorithm_settings.c src/core/audio_clock.c src/core/format.c \
		  src/core/compare.c src/core/positional.c src/core/trend.c
# Includes src/core/audio.c (to reach its static functions), so it is not linked again
tests_audio_push_SOURCES = tests/audio_push.c $(TEST_COMMON) \
		  src/core/algo.c src/core/algorithm_settings.c src/core/audio_analysis.c \
		  src/core/audio_input.c src/core/audio_clock.c
tests_beat_zero_SOURCES = tests/beat_zero.c src/core/beat_zero.c src/ui/render/render.c \
		  src/ui/render/waveform_render.c
tests_measurement_SOURCES = tests/measurement.c src/core/measurement.c src/core/watch_position.c
# config.c needs the algorithm settings; the test defines error() and audio_file_is_open()
tests_config_SOURCES = tests/config.c src/core/config.c src/core/algorithm_settings.c
# The PortAudio side of audio.c on a fake PortAudio (tests/pa_fake.c), which
# replaces the library's functions: audio.c is linked, not included
tests_audio_device_SOURCES = tests/audio_device.c tests/pa_fake.c tests/pa_fake.h \
		  $(TEST_COMMON) $(TEST_AUDIO)
tests_trend_readings_SOURCES = tests/trend_readings.c $(TEST_COMMON) $(TEST_AUDIO) \
		  src/core/computer.c src/core/trend.c
# The window itself (tests/ui_harness.h): the whole program but its main(), on the fake
# PortAudio and with the dialogs answered by the test. They need a display.
TEST_UI = tests/ui_harness.c tests/ui_harness.h tests/pa_fake.c tests/pa_fake.h $(APP_SOURCES)
tests_ui_dialogs_SOURCES = tests/ui_dialogs.c $(TEST_UI)
tests_ui_session_SOURCES = tests/ui_session.c $(TEST_UI)
tests_ui_runs_SOURCES = tests/ui_runs.c $(TEST_UI)
tests_ui_recording_SOURCES = tests/ui_recording.c $(TEST_UI)
tests_ui_panels_SOURCES = tests/ui_panels.c $(TEST_UI)
tests_ui_tools_SOURCES = tests/ui_tools.c $(TEST_UI)
tests_ui_letterhead_SOURCES = tests/ui_letterhead.c $(TEST_UI)
# Not a test: it saves the screenshots of the manual (tests/manual_shots.c)
tests_manual_shots_SOURCES = tests/manual_shots.c $(TEST_UI)
# The stylesheet of the window, compiled in
nodist_tests_ui_dialogs_SOURCES = $(RESOURCES_C)
nodist_tests_ui_session_SOURCES = $(RESOURCES_C)
nodist_tests_ui_runs_SOURCES = $(RESOURCES_C)
nodist_tests_ui_recording_SOURCES = $(RESOURCES_C)
nodist_tests_ui_panels_SOURCES = $(RESOURCES_C)
nodist_tests_ui_tools_SOURCES = $(RESOURCES_C)
nodist_tests_ui_letterhead_SOURCES = $(RESOURCES_C)
nodist_tests_manual_shots_SOURCES = $(RESOURCES_C)
# Apart from TEST_RUN: test-valgrind leaves them out (GTK is slow there, with leaks of its own)
TEST_RUN_UI = tests/ui_dialogs$(EXEEXT) \
	      tests/ui_session$(EXEEXT) \
	      tests/ui_runs$(EXEEXT) \
	      tests/ui_recording$(EXEEXT) \
	      tests/ui_panels$(EXEEXT) \
	      tests/ui_tools$(EXEEXT) \
	      tests/ui_letterhead$(EXEEXT)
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
	   tests/reserve$(EXEEXT) \
	   tests/compare$(EXEEXT) \
	   tests/input_level$(EXEEXT) \
	   tests/audio_push$(EXEEXT) \
	   tests/audio_device$(EXEEXT) \
	   tests/measurement$(EXEEXT) \
	   tests/beat_zero$(EXEEXT) \
	   tests/config$(EXEEXT) \
	   tests/trend_delete$(EXEEXT)
# Not "..._PROGRAMS": automake would take it for programs to install
TEST_BUILD = $(TEST_RUN) $(TEST_RUN_UI) tests/render_preview$(EXEEXT)
MOSTLYCLEANFILES += render-preview.pdf report-preview.pdf

# BUILT_SOURCES (dr_wav.h, dr_flac.h) are only made before all, check and
# install, so "make test" on a tree without them would compile audio_file.c
# first. The sub-make starts after they are downloaded.
test: $(BUILT_SOURCES)
	$(MAKE) $(AM_MAKEFLAGS) test-build
test-build: $(TEST_BUILD) tg-expert-dbg$(EXEEXT)

test-run: test
	@failed=""; \
	for t in $(TEST_RUN) $(TEST_RUN_UI); do \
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
lint: lint-gcc lint-deprecated lint-cppcheck
lint-gcc: $(DR_LIBS)
	@status=0; for f in $(LINT_CFILES); do \
		$(CC) -fsyntax-only -Wall -Wextra $(LINTFLAGS) $(DEFS) $(tg_expert_dbg_CPPFLAGS) \
			$(AM_CFLAGS) -I$(srcdir)/src $(srcdir)/$$f || \
			{ echo "lint-gcc: $$f failed"; status=1; }; \
	done; exit $$status
# GTK's deprecated API hidden: what GTK 4 removed must not come back
# (docs/DESIGN-GUIDE.md, phase 2)
lint-deprecated: $(DR_LIBS)
	@status=0; for f in $(LINT_CFILES); do \
		$(CC) -fsyntax-only -Wall -Wextra $(LINTFLAGS) $(DEFS) $(tg_expert_dbg_CPPFLAGS) \
			-DGTK_DISABLE_DEPRECATED -DGDK_DISABLE_DEPRECATED \
			-DGDK_PIXBUF_DISABLE_DEPRECATED -DG_DISABLE_DEPRECATED \
			$(AM_CFLAGS) -I$(srcdir)/src $(srcdir)/$$f || \
			{ echo "lint-deprecated: $$f failed"; status=1; }; \
	done; exit $$status
lint-cppcheck:
	$(CPPCHECK) --enable=warning,performance,portability --inline-suppr --quiet \
		--suppressions-list=$(srcdir)/tools/quality/cppcheck-suppressions.txt \
		--include=$(srcdir)/tools/quality/cppcheck-defs.h \
		--template='{file}:{line}:{column}: {severity}: {message} [{id}]' \
		--error-exitcode=$(CPPCHECK_EXIT) $(SRC_INCLUDES) \
		$(addprefix $(srcdir)/,$(LINT_CFILES))
# make check-headers: every header compiles on its own (includes what it uses)
check-headers: $(DR_LIBS)
	@status=0; for h in $(TG_HDRS); do \
		echo "#include \"$$(basename $$h)\"" | \
		$(CC) -fsyntax-only -x c -Wall -Wextra $(LINTFLAGS) $(DEFS) $(tg_expert_dbg_CPPFLAGS) \
			$(AM_CFLAGS) -I$(srcdir)/src - || \
			{ echo "check-headers: $$h failed"; status=1; }; \
	done; exit $$status
.PHONY: metrics check-metrics coverage quality format format-check lint lint-gcc lint-deprecated lint-cppcheck check-headers

# Memory verification (docs/quality/PLAN.md, phase 2).
# make test-asan: a copy of the tree in build-asan/ built with AddressSanitizer
# and UBSan, and its tests (needs the CLANG64 shell on MSYS2; see
# tools/sanitize.sh; WITH_CORPUS=1 adds a corpus recording).
# make test-valgrind: the test programs under Valgrind (Linux), as test-run.
# make cli-valgrind: tg-expert-cli under Valgrind on a corpus recording (needs
# the corpus, which is not in the repository yet).
VALGRIND = valgrind
# Only the definite leaks are errors, so only those are shown
VALGRINDFLAGS = -q --error-exitcode=99 --leak-check=full --errors-for-leak-kinds=definite \
		--show-leak-kinds=definite --suppressions=$(srcdir)/.valgrind.supp
# GTK without OpenGL and Vulkan, whose drivers (Mesa) give thousands of reports, and
# without the accessibility bus. GTK 4.16 and later read GDK_DISABLE, older ones GDK_DEBUG.
VALGRIND_ENV = GSK_RENDERER=cairo GDK_DEBUG=gl-disable,vulkan-disable \
	       GDK_DISABLE=gl,vulkan GTK_A11Y=none
test-asan:
	sh $(srcdir)/tools/sanitize.sh
test-valgrind: test
	@failed=""; \
	for t in $(TEST_RUN); do \
		echo "== valgrind $$t"; \
		env $(VALGRIND_ENV) $(VALGRIND) $(VALGRINDFLAGS) ./$$t || failed="$$failed $$t"; \
	done; \
	if test -n "$$failed"; then echo "FAILED:$$failed"; exit 1; fi; \
	echo "All tests are clean under Valgrind"
cli-valgrind: $(BUILT_SOURCES)
	$(MAKE) $(AM_MAKEFLAGS) tg-expert-cli$(EXEEXT)
	sh $(srcdir)/tools/cli-valgrind.sh ./tg-expert-cli$(EXEEXT)
.PHONY: test-asan test-valgrind cli-valgrind
