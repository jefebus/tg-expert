#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
arch=${1:-$(uname -m)}
case "$arch" in
    arm64|x86_64) ;;
    *) echo "Unsupported macOS architecture: $arch" >&2; exit 1 ;;
esac
if [[ $(uname -m) != "$arch" ]]; then
    echo "Expected runner architecture $arch, found $(uname -m)" >&2
    exit 1
fi
lipo tg-expert -verify_arch "$arch"
lipo tg-expert-cli -verify_arch "$arch"
app="$PWD/dist/tg-expert.app"
c="$app/Contents"
exe="$c/MacOS/tg-expert-bin"
# tg-expert-cli (TG-38), run from a terminal:
#   /Applications/tg-expert.app/Contents/MacOS/tg-expert-cli
cli="$c/MacOS/tg-expert-cli"
libs="$c/Frameworks"
res="$c/Resources"
share="$res/share"
rm -rf -- "$app"
mkdir -p "$c/MacOS" "$libs/pixbuf-loaders" "$share"
install -m 755 tg-expert "$exe"
install -m 755 tg-expert-cli "$cli"
install -m 644 LICENSE "$res/LICENSE"

NOTICES="packaging/third-party"
test -s "$NOTICES/THIRD-PARTY-NOTICES.txt" || {
    echo "Error: falta el catálogo de avisos en $NOTICES" >&2
    exit 1
}
mkdir -p "$res/third-party"
cp -R "$NOTICES"/. "$res/third-party/"

prefix=$(brew --prefix)
while IFS= read -r path || [[ -n "$path" ]]; do
    path=${path%$'\r'}
    path=${path//\\//}
    path=${path#\?} # copied if it exists, as on Windows
    case "$path" in
        */icon-theme.cache) continue ;;
        share/icons/*|share/locale/*) ;;
        *) continue ;;
    esac
    case "/$path/" in */../*|*/./*) exit 1 ;; esac
    if [[ ! -f "$prefix/$path" ]]; then
        printf 'Resource not found: %s\n' "$path" >&2
        continue
    fi
    mkdir -p "$(dirname "$res/$path")"
    cp -L "$prefix/$path" "$res/$path"
done < packaging/tg-expert_resources
for theme in Adwaita hicolor; do
    test -f "$share/icons/$theme/index.theme" || {
        echo "Missing icon theme: $theme" >&2; exit 1;
    }
done
for lang in es de; do
    dest="$share/locale/$lang/LC_MESSAGES"
    mkdir -p "$dest"
    install -m 644 "po/$lang.gmo" "$dest/tg-expert.mo"
done

# Inter, the font of the PDF report. The program registers it with fontconfig
# itself; the launcher's XDG_DATA_DIRS makes share/tg-expert/fonts findable.
mkdir -p "$share/tg-expert/fonts"
install -m 644 docs/manual/fonts/Inter-Regular.otf docs/manual/fonts/Inter-Bold.otf \
    docs/manual/fonts/Inter-Italic.otf docs/manual/fonts/OFL.txt "$share/tg-expert/fonts/"

rsvg_prefix=$(brew --prefix librsvg)
rsvg_libdir="$rsvg_prefix/lib"
rsvg_name=librsvg-2.2.dylib
if [[ ! -f "$rsvg_libdir/$rsvg_name" ]]; then
    printf 'Missing %s in %s\n' "$rsvg_name" "$rsvg_libdir" >&2
    ls -la "$rsvg_libdir" >&2
    exit 1
fi
query="$(brew --prefix gdk-pixbuf)/bin/gdk-pixbuf-query-loaders"
svg=$(find "$rsvg_prefix/" -type f \( -name '*pixbufloader*svg*.so' -o -name '*pixbufloader*svg*.dylib' \) -print | sed -n '1p')
[[ -n "$svg" ]] || { echo 'librsvg SVG loader not found' >&2; exit 1; }
module="$libs/pixbuf-loaders/$(basename "$svg")"
cp -L "$svg" "$module"
"$query" "$svg" | awk -v name="$(basename "$svg")" '
    /^#/ { next }
    /^".*"$/ && !seen { print "\"@TG_PIXBUF_MODULE@/" name "\""; seen=1; next }
    { print }
    END { if (!seen) exit 1 }
' > "$res/pixbuf-loaders.template"
grep -Fq 'image/svg+xml' "$res/pixbuf-loaders.template"

dylibbundler -of -b -s "$rsvg_libdir" -s "$prefix/lib" \
    -x "$exe" -x "$cli" -x "$module" -d "$libs/" \
    -p '@executable_path/../Frameworks/' <<< 'quit'

install_name_tool -id \
    "@executable_path/../Frameworks/pixbuf-loaders/$(basename "$module")" \
    "$module"

test -f "$libs/$rsvg_name"
otool -L "$module" | grep -F "@executable_path/../Frameworks/$rsvg_name"
for binary in "$exe" "$cli" "$module" "$libs"/*.dylib; do
    lipo "$binary" -verify_arch "$arch"
    refs=$(otool -L "$binary")
    printf '%s\n' "$refs"
    if grep -Eq '^[[:space:]]+(/opt/homebrew/|/usr/local/)' <<< "$refs"; then
        echo "Homebrew dependency remains in $binary" >&2; exit 1
    fi
done

cat > "$c/MacOS/tg-expert" <<'LAUNCHER'
#!/bin/bash
set -euo pipefail
contents=$(cd "$(dirname "$0")/.." && pwd -P)
res="$contents/Resources"
export XDG_DATA_DIRS="$res/share:${XDG_DATA_DIRS:-/usr/local/share:/usr/share}"
cache=$(mktemp -d "${TMPDIR:-/tmp}/tg-expert-pixbuf.XXXXXX")
trap 'rm -rf -- "$cache"' EXIT
module_dir="$contents/Frameworks/pixbuf-loaders"
module_dir=${module_dir//\\/\\\\}
module_dir=${module_dir//\"/\\\"}
while IFS= read -r line; do
    printf '%s\n' "${line//@TG_PIXBUF_MODULE@/$module_dir}"
done < "$res/pixbuf-loaders.template" > "$cache/loaders.cache"
export GDK_PIXBUF_MODULE_FILE="$cache/loaders.cache"
"$contents/MacOS/tg-expert-bin" "$@"
LAUNCHER
chmod 755 "$c/MacOS/tg-expert"
python3 - "$c/Info.plist" <<'PY'
import plistlib
import sys
from pathlib import Path

version = Path('version').read_text().strip()
with open(sys.argv[1], 'wb') as f:
    plistlib.dump(dict(
        CFBundleIdentifier='io.github.jefebus.tg-expert',
        CFBundleName='tg-expert',
        CFBundleExecutable='tg-expert',
        CFBundlePackageType='APPL',
        CFBundleVersion=version,
        CFBundleShortVersionString=version,
        NSMicrophoneUsageDescription='tg-expert uses audio input to measure mechanical watches.',
    ), f)
PY
plutil -lint "$c/Info.plist"
for binary in "$libs"/*.dylib "$module" "$exe" "$cli"; do
    codesign --force --sign - "$binary"
done
codesign --force --sign - "$app"
codesign --verify --deep --strict "$app"
zip="dist/tg-expert-macos-${arch}-preview.app.zip"
rm -f -- "$zip"
ditto -c -k --keepParent "$app" "$zip"
