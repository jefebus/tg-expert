#!/bin/sh
# Test coverage of tg-expert (quality plan, docs/quality/PLAN.md).
#
# Copies the working tree (tracked and untracked files that are not ignored)
# into build-cov/, builds it with gcov instrumentation there, runs "make
# test-run" and writes the gcovr report in build-cov/coverage/. The tree
# where you work is not touched, so its own build stays valid.
#
# Needs: gcc, the build dependencies, gcovr, and git. On Linux without a
# display, run it under xvfb: RUN_PREFIX="xvfb-run -a" tools/coverage.sh
# Variables, all optional: GCOVR and GCOV (found by themselves, see below),
# RUN_PREFIX, COVERAGE_UPDATE=1.
set -eu

root=$(cd "$(dirname "$0")/.." && pwd)
work=${COVERAGE_DIR:-$root/build-cov}
jobs=${JOBS:-$(nproc 2>/dev/null || echo 2)}

# gcovr makes the report. It is looked for in this order: GCOVR, if given; gcovr in the
# PATH; on MSYS2, the one of the UCRT64 environment, because MSYS2 only packages it
# there (pacman -S mingw-w64-ucrt-x86_64-gcovr) and it can be used from the MINGW64
# shell. A gcovr of another environment needs the gcov of the compiler that built the
# code, which is the one next to gcc; GCOV gives another. Say so before the build,
# not after it.
gcovr=${GCOVR:-}
if [ -z "$gcovr" ]; then
	if command -v gcovr >/dev/null 2>&1; then
		gcovr=gcovr
	else
		for candidate in /ucrt64/bin/gcovr /c/msys64/ucrt64/bin/gcovr; do
			if [ -x "$candidate" ]; then
				gcovr=$candidate
				break
			fi
		done
		if [ -n "$gcovr" ] && [ -z "${GCOV:-}" ]; then
			GCOV=$(dirname "$(command -v gcc)")/gcov
		fi
	fi
fi
if [ -z "$gcovr" ] || ! command -v "$gcovr" >/dev/null 2>&1; then
	echo "coverage.sh: gcovr is not installed (or GCOVR is wrong)." >&2
	echo "  Ubuntu: sudo apt-get install gcovr" >&2
	echo "  MSYS2:  pacman -S mingw-w64-ucrt-x86_64-gcovr   (no package for MINGW64)" >&2
	exit 2
fi
echo "coverage.sh: gcovr: $gcovr${GCOV:+, gcov: $GCOV}"

rm -rf "$work"
mkdir -p "$work"
(cd "$root" && git ls-files -z --cached --others --exclude-standard) |
	(cd "$root" && xargs -0 tar --ignore-failed-read -cf -) |
	tar -xf - -C "$work"

cd "$work"
./autogen.sh
# -fprofile-update=atomic: the program has threads, and with the default (non-atomic)
# counters a race can leave a negative count, which gcovr refuses (gcc bug 68080)
./configure CFLAGS="-O0 -g --coverage -fprofile-update=atomic" LDFLAGS="--coverage"
# configure compiles its test programs with --coverage too, and leaves their
# .gcno here (a-conftest.gcno, without the source): gcovr stops on them
find . -maxdepth 1 -name '*conftest*' -delete
make -j"$jobs" test

# Keep the report even if a test fails; report the failure at the end
status=0
${RUN_PREFIX:-} make test-run || status=$?

mkdir -p coverage
# GCOV is empty or the gcov to use, and is meant to be split into words
# shellcheck disable=SC2086
"$gcovr" ${GCOV:+--gcov-executable "$GCOV"} --root . --filter 'src/' --exclude 'src/dr_.*' \
	--gcov-ignore-parse-errors=negative_hits.warn_once_per_file \
	--exclude-unreachable-branches --print-summary \
	--txt coverage/summary.txt \
	--json-summary coverage/summary.json \
	--html-details coverage/index.html \
	src tests
cat coverage/summary.txt

# Per component against the minimums of tools/quality/thresholds.json. The
# minimums are read from (and --update, with COVERAGE_UPDATE=1, written to) the
# tree where you work, not the copy.
py=${PYTHON:-$(command -v python3 || command -v python || true)}
if [ -n "$py" ]; then
	update=
	[ "${COVERAGE_UPDATE:-0}" = 1 ] && update=--update
	# $update is empty or one word
	# shellcheck disable=SC2086
	"$py" tools/coverage_check.py coverage/summary.json \
		--thresholds "$root/tools/quality/thresholds.json" $update \
		>coverage/components.md || status=$?
	cat coverage/components.md
fi

exit "$status"
