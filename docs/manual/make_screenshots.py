#!/usr/bin/env python3
"""Regenerate the tg-expert screenshots of the user manual.

Launches tg-expert once per UI language with a given session (.tgj), drives
the interface with the keyboard, crops the wanted window and saves it as PNG:

    docs/manual/images/<name>.png       English
    docs/manual/images/es/<name>.png    Spanish
    docs/manual/images/de/<name>.png    German

Windows only (uses the Win32 API through ctypes); needs Pillow. Run it by hand
from an interactive desktop session and do not touch the mouse or keyboard
while it works: the app is driven with real key presses.

    python docs/manual/make_screenshots.py --tgj "path/to/session.tgj"
    python docs/manual/make_screenshots.py --tgj s.tgj --lang es --shot audio-settings

Close any running tg-expert first.
"""

import argparse
import ctypes
import os
import subprocess
import sys
import time
from ctypes import wintypes
from pathlib import Path

try:
    from PIL import ImageGrab
except ImportError:
    sys.exit("Pillow is required: python -m pip install pillow")

if sys.platform != "win32":
    sys.exit("This script only runs on Windows.")

ROOT = Path(__file__).resolve().parents[2]
IMAGES = ROOT / "docs" / "manual" / "images"
LANGS = ("en", "es", "de")

# Main window placement, so every language gets the same geometry
MAIN_RECT = (40, 40, 1480, 860)  # x, y, width, height in physical pixels

user32 = ctypes.WinDLL("user32", use_last_error=True)
dwmapi = ctypes.WinDLL("dwmapi")
shcore = ctypes.WinDLL("shcore")

# Physical pixels everywhere, so window rects match the grabbed image
try:
    shcore.SetProcessDpiAwareness(2)  # per-monitor DPI aware
except OSError:
    user32.SetProcessDPIAware()

WNDENUMPROC = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
user32.EnumWindows.argtypes = [WNDENUMPROC, wintypes.LPARAM]
user32.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
user32.GetWindowTextLengthW.argtypes = [wintypes.HWND]
user32.GetWindowTextW.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
user32.IsWindowVisible.argtypes = [wintypes.HWND]
user32.GetWindowLongW.argtypes = [wintypes.HWND, ctypes.c_int]
user32.SetForegroundWindow.argtypes = [wintypes.HWND]
user32.ShowWindow.argtypes = [wintypes.HWND, ctypes.c_int]
user32.MoveWindow.argtypes = [wintypes.HWND, ctypes.c_int, ctypes.c_int,
                              ctypes.c_int, ctypes.c_int, wintypes.BOOL]
user32.PostMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
user32.GetForegroundWindow.restype = wintypes.HWND
user32.keybd_event.argtypes = [wintypes.BYTE, wintypes.BYTE, wintypes.DWORD, ctypes.c_size_t]
dwmapi.DwmGetWindowAttribute.argtypes = [wintypes.HWND, wintypes.DWORD,
                                         ctypes.c_void_p, wintypes.DWORD]

GWL_STYLE = -16
WS_CAPTION = 0x00C00000
SW_RESTORE = 9
WM_CLOSE = 0x0010
KEYEVENTF_KEYUP = 0x0002
DWMWA_EXTENDED_FRAME_BOUNDS = 9
VK = {"alt": 0x12, "enter": 0x0D, "esc": 0x1B, "home": 0x24, "right": 0x27,
      "down": 0x28, "f10": 0x79}


def window_title(hwnd):
    n = user32.GetWindowTextLengthW(hwnd)
    buf = ctypes.create_unicode_buffer(n + 1)
    user32.GetWindowTextW(hwnd, buf, n + 1)
    return buf.value


def process_windows(pid):
    """Visible, titled top-level windows of a process, in z-order."""
    found = []

    def callback(hwnd, _):
        owner = wintypes.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(owner))
        if owner.value == pid and user32.IsWindowVisible(hwnd) and window_title(hwnd):
            found.append(hwnd)
        return True

    user32.EnumWindows(WNDENUMPROC(callback), 0)
    return found


def window_rect(hwnd):
    """Visible frame of a window, without the invisible resize borders."""
    r = wintypes.RECT()
    dwmapi.DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS,
                                 ctypes.byref(r), ctypes.sizeof(r))
    return r.left, r.top, r.right, r.bottom


def wait_for(predicate, timeout, what):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        value = predicate()
        if value:
            return value
        time.sleep(0.2)
    raise TimeoutError(f"timed out waiting for {what}")


def press(*keys, delay=0.25):
    for key in keys:
        vk = VK[key]
        user32.keybd_event(vk, 0, 0, 0)
        user32.keybd_event(vk, 0, KEYEVENTF_KEYUP, 0)
        time.sleep(delay)


def menu_item(app, menu, item, tries=3):
    """Activate item `item` of menu `menu` of the main menu (both from 0) and
    return the dialog it opens. Keyboard only, so independent of the language:
    F10 opens the main menu of the header bar, Home selects its first entry,
    Down moves to the menu, Right opens it with its first item selected, and
    Down selects the item (insensitive items are skipped)."""
    before = process_windows(app.proc.pid)
    for _ in range(tries):
        focus(app.main)
        press("f10", "home", *["down"] * menu, "right", "home", *["down"] * item, "enter")
        try:
            return app.new_window(before, timeout=4)
        except TimeoutError:
            press("esc", "esc", "esc")
    raise TimeoutError(f"menu {menu}, item {item} did not open a window")


def focus(hwnd):
    user32.ShowWindow(hwnd, SW_RESTORE)
    # A tap on Alt lets this process move another window to the foreground
    user32.keybd_event(VK["alt"], 0, 0, 0)
    user32.keybd_event(VK["alt"], 0, KEYEVENTF_KEYUP, 0)
    user32.SetForegroundWindow(hwnd)
    wait_for(lambda: user32.GetForegroundWindow() == hwnd, 5, "window focus")


def grab(rect, path):
    user32.SetCursorPos(0, 0)  # keep tooltips and hover effects out of the shot
    time.sleep(0.3)
    path.parent.mkdir(parents=True, exist_ok=True)
    ImageGrab.grab(bbox=rect, all_screens=True).save(path)
    print(f"  saved {path.relative_to(ROOT)}  ({rect[2] - rect[0]}x{rect[3] - rect[1]})")


class App:
    """One tg-expert process in a given UI language."""

    def __init__(self, exe, lang, tgj, mingw):
        env = dict(os.environ)
        # gettext: LANGUAGE picks the catalogue; "en" has none, so English
        # falls back to the untranslated strings.
        env["LANGUAGE"] = lang
        env["LANG"] = {"en": "en_US", "es": "es_ES", "de": "de_DE"}[lang] + ".UTF-8"
        if mingw:
            # A source-tree build needs the MinGW DLLs, and its LOCALEDIR is an
            # MSYS path, so the catalogues are found through the data dirs
            # (po/locale) instead; mingw64/share keeps icons and schemas.
            env["PATH"] = str(mingw / "bin") + os.pathsep + env.get("PATH", "")
            env["XDG_DATA_DIRS"] = os.pathsep.join([str(ROOT / "po"), str(mingw / "share")])
        args = [str(exe)] + ([str(tgj)] if tgj else [])
        self.proc = subprocess.Popen(args, cwd=ROOT, env=env)

        def main_window():
            if self.proc.poll() is not None:
                raise RuntimeError(f"{exe.name} exited with code {self.proc.returncode:#x}"
                                   " (0xc0000135: DLLs not found, see --mingw)")
            return process_windows(self.proc.pid)

        self.main = wait_for(main_window, 30, "main window")[0]
        user32.MoveWindow(self.main, *MAIN_RECT, True)
        focus(self.main)
        time.sleep(2)  # let the session load and the panels draw

    def new_window(self, before, timeout=10):
        """The first captioned window (a dialog, not a popup menu or tooltip)
        of the app that was not in `before`."""
        def find():
            return [h for h in process_windows(self.proc.pid)
                    if h not in before
                    and user32.GetWindowLongW(h, GWL_STYLE) & WS_CAPTION == WS_CAPTION]
        return wait_for(find, timeout, "new window")[0]

    def close(self):
        for hwnd in process_windows(self.proc.pid):
            user32.PostMessageW(hwnd, WM_CLOSE, 0, 0)
        try:
            self.proc.wait(10)
        except subprocess.TimeoutExpired:
            self.proc.kill()
            self.proc.wait()


# Screenshots ---------------------------------------------------------------
# Each takes the running App and the output path. Menus are reached with
# menu_item(), so nothing depends on the language.

def shot_audio_settings(app, out):
    dialog = menu_item(app, 1, 0)  # Settings > Audio settings…
    time.sleep(1.5)  # let the input level meter settle
    grab(window_rect(dialog), out)
    user32.PostMessageW(dialog, WM_CLOSE, 0, 0)


SHOTS = {
    "audio-settings": shot_audio_settings,
}


def output_path(lang, name):
    return (IMAGES if lang == "en" else IMAGES / lang) / f"{name}.png"


def find_exe(given):
    if given:
        return Path(given)
    for name in ("tg-expert-dbg.exe", "tg-expert.exe"):
        if (ROOT / name).exists():
            return ROOT / name
    sys.exit("tg-expert executable not found; pass --exe")


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--tgj", type=Path, help="session file to open")
    p.add_argument("--exe", help="tg-expert executable (default: the one in the source tree)")
    p.add_argument("--mingw", type=Path, default=Path(r"C:\msys64\mingw64"),
                   help="MinGW prefix with the GTK DLLs, for source-tree builds "
                        "(default: %(default)s; ignored if missing)")
    p.add_argument("--lang", action="append", choices=LANGS,
                   help="language to shoot; repeatable (default: all)")
    p.add_argument("--shot", action="append", choices=sorted(SHOTS),
                   help="screenshot to take; repeatable (default: all)")
    args = p.parse_args()

    if args.tgj and not args.tgj.is_file():
        sys.exit(f"not found: {args.tgj}")
    exe = find_exe(args.exe)
    mingw = args.mingw if (args.mingw / "bin").is_dir() else None
    running = subprocess.run(["tasklist", "/FI", f"IMAGENAME eq {exe.name}", "/NH"],
                             capture_output=True, text=True).stdout
    if exe.name.lower() in running.lower():
        sys.exit(f"{exe.name} is already running; close it first.")

    for lang in args.lang or LANGS:
        print(f"[{lang}]")
        app = App(exe, lang, args.tgj, mingw)
        try:
            for name in args.shot or SHOTS:
                SHOTS[name](app, output_path(lang, name))
        finally:
            app.close()


if __name__ == "__main__":
    main()
