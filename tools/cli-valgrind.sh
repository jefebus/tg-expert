#!/bin/sh
# tg-expert-cli under Valgrind on corpus recordings (quality plan, phase 2).
#
# Usage: sh tools/cli-valgrind.sh [path of tg-expert-cli]
#
# Runs tests/corpus/regression.py with a wrapper that starts the CLI under
# Valgrind, so besides memory errors the results are checked against the
# references of the corpus. Valgrind only exists on Linux (WSL or CI), and it
# slows the analysis down a lot: the default is one recording of about ten
# minutes. Valgrind errors make the wrapper exit with 99, which the
# regression reports as a failure.
#
# Variables: MEMCHECK_CORPUS (part of the URL of the recordings to analyse),
# CORPUS_ARGS (e.g. "--curl ..." behind a proxy), PYTHON, OUT.
set -eu

root=$(cd "$(dirname "$0")/.." && pwd)
if [ ! -f "$root/tests/corpus/regression.py" ]; then
	echo "cli-valgrind.sh: tests/corpus/regression.py is not here (the corpus is not in the" >&2
	echo "repository yet)." >&2
	exit 2
fi
given=${1:-$root/tg-expert-cli}
cli=$(cd "$(dirname "$given")" && pwd)/$(basename "$given")
only=${MEMCHECK_CORPUS:-eta2824_bare_DU_10min_g4/take_part01-001}
py=${PYTHON:-$(command -v python3 || command -v python)}

wrapper=$(mktemp)
trap 'rm -f "$wrapper"' EXIT
cat >"$wrapper" <<EOF
#!/bin/sh
exec valgrind -q --error-exitcode=99 --leak-check=full \\
	--errors-for-leak-kinds=definite --suppressions="$root/.valgrind.supp" "$cli" "\$@"
EOF
chmod +x "$wrapper"

# CORPUS_ARGS is meant to be split into words
# shellcheck disable=SC2086
"$py" "$root/tests/corpus/regression.py" --cli "$wrapper" --only "$only" \
	--out "${OUT:-cli-valgrind-results}" --tag valgrind ${CORPUS_ARGS:-}
