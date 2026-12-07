#!/bin/sh
# Screenshot of the main window on Linux, for docs/design (DESIGN-GUIDE.md,
# phase 0 and the end of every phase). Runs the program under Xvfb with a
# window manager, a null ALSA device and a synthetic recording of a watch
# (tools/design/ticks.py), so that the readouts, the paper strip and the
# waveforms have something to show. Needs Xvfb, openbox, ImageMagick
# (import) and python3 with numpy.
#
#   tools/design/screenshot.sh ./tg-expert docs/design/after/main-window.png [seconds]
set -e
BIN=${1:?program}
OUT=${2:?output png}
WAIT=${3:-25}
HERE=$(cd "$(dirname "$0")" && pwd)
TMP=$(mktemp -d)
mkdir -p "$TMP/home/.config"
cat >"$TMP/home/.asoundrc" <<'EOF'
pcm.!default { type plug slave.pcm "nullpcm" }
pcm.nullpcm { type null }
EOF
python3 "$HERE/ticks.py" "$TMP/watch.wav"
Xvfb :97 -screen 0 1500x950x24 >/dev/null 2>&1 &
XVFB=$!
sleep 1
export DISPLAY=:97 HOME="$TMP/home" NO_AT_BRIDGE=1 GTK_THEME=${GTK_THEME:-Adwaita}
openbox >/dev/null 2>&1 &
"$BIN" "$TMP/watch.wav" >"$TMP/app.log" 2>&1 &
APP=$!
sleep "$WAIT"
import -window root "$OUT"
kill $APP 2>/dev/null || true
sleep 1
kill $XVFB 2>/dev/null || true
rm -rf "$TMP"
