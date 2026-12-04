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
set -eu

root=$(cd "$(dirname "$0")/.." && pwd)
work=${COVERAGE_DIR:-$root/build-cov}
jobs=${JOBS:-$(nproc 2>/dev/null || echo 2)}

rm -rf "$work"
mkdir -p "$work"
(cd "$root" && git ls-files -z --cached --others --exclude-standard) |
	(cd "$root" && xargs -0 tar --ignore-failed-read -cf -) |
	tar -xf - -C "$work"

cd "$work"
./autogen.sh
./configure CFLAGS="-O0 -g --coverage" LDFLAGS="--coverage"
# configure compiles its test programs with --coverage too, and leaves their
# .gcno here (a-conftest.gcno, without the source): gcovr stops on them
find . -maxdepth 1 -name '*conftest*' -delete
make -j"$jobs" test

# Keep the report even if a test fails; report the failure at the end
status=0
${RUN_PREFIX:-} make test-run || status=$?

mkdir -p coverage
gcovr --root . --filter 'src/' --exclude 'src/dr_.*' \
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
