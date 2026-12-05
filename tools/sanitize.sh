#!/bin/sh
# AddressSanitizer and UBSan run of the tests and of tg-expert-cli on corpus
# recordings (quality plan, docs/quality/PLAN.md, phase 2).
#
# Copies the working tree (tracked and untracked files that are not ignored)
# into build-asan/, builds it there with -fsanitize=address,undefined, runs
# "make test-run". With WITH_CORPUS=1 it also runs the regression of the
# corpus on a recording, with the sanitized tg-expert-cli (off by default:
# the corpus is not in the repository yet). The tree where you work is not
# touched.
#
# The compiler must have the sanitizers. On Linux, gcc and clang do. On
# MSYS2 the MINGW64 gcc has no ASan: use the CLANG64 shell, with the packages
#   pacman -S mingw-w64-clang-x86_64-{toolchain,gtk3,portaudio,fftw,pkgconf,gettext-tools} \
#             autoconf automake libtool make git python
# Leaks are not looked for here (LeakSanitizer does not exist on Windows and
# GTK leaks a lot at exit): that is the job of Valgrind, make test-valgrind.
#
# Variables: CC (default cc), RUN_PREFIX (e.g. "xvfb-run -a" without a
# display), WITH_CORPUS=1 (also the corpus), MEMCHECK_CORPUS (part of the URL
# of the recordings to analyse), CORPUS_ARGS (e.g. "--curl ..." behind a
# proxy).
set -eu

root=$(cd "$(dirname "$0")/.." && pwd)
work=${SANITIZE_DIR:-$root/build-asan}
jobs=${JOBS:-$(nproc 2>/dev/null || echo 2)}
cc=${CC:-cc}
flags="-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined"

# Does the compiler build and run a program with the sanitizers?
probe=$(mktemp -d)
echo 'int main(void) { return 0; }' >"$probe/p.c"
if ! $cc $flags "$probe/p.c" -o "$probe/p" 2>/dev/null || ! "$probe/p" 2>/dev/null; then
	rm -rf "$probe"
	echo "sanitize.sh: '$cc' cannot build and run a program with $flags." >&2
	echo "On MSYS2 use the CLANG64 shell; see the top of this script." >&2
	exit 2
fi
rm -rf "$probe"

rm -rf "$work"
mkdir -p "$work"
(cd "$root" && git ls-files -z --cached --others --exclude-standard) |
	(cd "$root" && xargs -0 tar --ignore-failed-read -cf -) |
	tar -xf - -C "$work"

cd "$work"
./autogen.sh
./configure CC="$cc" CFLAGS="-O1 -g $flags" LDFLAGS="$flags"
make -j"$jobs" test

# intercept_strndup=0: libcairo 1.18 reads a text it copied without a NUL with
# strndup() (see tools/quality/asan.supp); that check is left off altogether,
# so that the run does not depend on how the suppression matches the library
export ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0:strict_string_checks=1:intercept_strndup=0:suppressions=$root/tools/quality/asan.supp}
export UBSAN_OPTIONS=${UBSAN_OPTIONS:-print_stacktrace=1:halt_on_error=1}

status=0
${RUN_PREFIX:-} make test-run || status=$?

if [ "${WITH_CORPUS:-0}" = 1 ]; then
	py=${PYTHON:-$(command -v python3 || command -v python || true)}
	if [ -z "$py" ] || [ ! -f tests/corpus/regression.py ]; then
		echo "sanitize.sh: no Python or no tests/corpus/regression.py, the corpus is skipped" >&2
	else
		# A native Windows Python needs a Windows path (pwd -W on MSYS2)
		cli=$(pwd -W 2>/dev/null || pwd)/tg-expert-cli
		# CORPUS_ARGS is meant to be split into words
		# shellcheck disable=SC2086
		"$py" tests/corpus/regression.py --cli "$cli" \
			--only "${MEMCHECK_CORPUS:-eta2824_bare_DU_10min_g4/take_part01-001}" \
			--out asan-corpus-results --tag sanitizers ${CORPUS_ARGS:-} || status=$?
	fi
fi

exit "$status"
