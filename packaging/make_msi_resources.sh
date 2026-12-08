#!/bin/bash

set -euo pipefail

DIR=$(cd "$(dirname "${BASH_SOURCE[0]}")"; pwd)
ROOT=$(cd "$DIR/.."; pwd)
LIST="$ROOT/packaging/tg-expert_resources"
# The MSYS2 environment of the shell, /ucrt64
SOURCE=${MINGW_PREFIX:?Run this script from the UCRT64 shell}
TARGET="$ROOT/msi-resources"

if test ! -f "$LIST"
then
	echo "Error: file list not found: $LIST" >&2
	exit 1
fi

if test -L "$TARGET" || { test -e "$TARGET" && test ! -d "$TARGET"; }
then
	echo "Error: resources target must be a directory, not a symbolic link: $TARGET" >&2
	exit 1
fi

files=()
while IFS= read -r file || test -n "$file"
do
	file=${file%$'\r'}
	file=${file//\\//}
	test -n "$file" || continue
	case "$file" in \#*) continue ;; esac
	# ?path: copied only if it exists (files that some versions do not have)
	optional=
	case "$file" in \?*) optional=1; file=${file#\?} ;; esac

	case "$file" in
		/*|*:*|.|..|./*|../*|*/./*|*/../*|*/.|*/..)
			echo "Error: expected a relative file path without traversal: $file" >&2
			exit 1
			;;
	esac

	if test ! -f "$SOURCE/$file"
	then
		test -n "$optional" && { echo "Skipped (not installed): $file"; continue; }
		echo "Error: source file not found: $SOURCE/$file" >&2
		exit 1
	fi
	files+=("$file")
done < "$LIST"

# Every DLL of MSYS2 that the listed programs and libraries load, and the
# ones these load in turn: the list needs to name only the main libraries
declare -A listed
for file in "${files[@]}"; do listed[$file]=1; done
pending=("${files[@]}")
while test "${#pending[@]}" -gt 0
do
	file=${pending[0]}
	pending=("${pending[@]:1}")
	case "$file" in *.dll|*.exe) ;; *) continue ;; esac
	while read -r dll
	do
		dep="bin/$dll"
		test -z "${listed[$dep]:-}" || continue
		test -f "$SOURCE/$dep" || continue
		listed[$dep]=1
		files+=("$dep")
		pending+=("$dep")
		echo "Added (needed by $file): $dep"
	done < <(ldd "$SOURCE/$file" | sed -n "s|.*=> .*${SOURCE##*/}/bin/\([^ ]*\.dll\).*|\1|Ip")
done

if test "${#files[@]}" -eq 0
then
	echo "Error: file list is empty: $LIST" >&2
	exit 1
fi

# Validate the whole list before removing the previous resources.
rm -rf -- "$TARGET"
mkdir -p -- "$TARGET"

for file in "${files[@]}"
do
	destination="$file"
	case "$file" in
		bin/*) destination=${file#bin/} ;;
	esac
	mkdir -p -- "$(dirname "$TARGET/$destination")"
	cp -- "$SOURCE/$file" "$TARGET/$destination"
done

echo "Copied ${#files[@]} files to: $TARGET"
