#!/usr/bin/env python3
"""Static metrics of the tg-expert C sources (quality plan, phase 0).

Reports, with no dependency beyond the Python standard library:
  - code / comment / blank lines and the comment-to-code ratio, per file
    and per component;
  - per function: cyclomatic complexity, length, number of parameters,
    callers (fan-in) and callees (fan-out);
  - GUI / library coupling of every file;
  - calls that cross components (e.g. core -> ui), the ones phase 4 removes.

It is a lightweight parser, not a compiler: comments and strings are
stripped, preprocessor lines are ignored and functions are the top-level
blocks whose header ends in a parameter list. Calls through function
pointers and signal callbacks are not seen as calls; they are counted
separately as references (a function name used without a call).

Usage:
  python tools/metrics.py [--root DIR] [--out FILE] [--json FILE]
                          [--max-cc N] [--max-lines N] [--max-params N]
                          [--check] [--update-exceptions [--allow-new]]

Thresholds default to tools/quality/thresholds.json. --check exits with
status 1 if a function exceeds a threshold and is not listed in
tools/quality/complexity-exceptions.txt (one "file:function" per line);
without --out it prints no report.
"""

import argparse
import bisect
import json
import os
import re
import sys
from collections import defaultdict

# Third-party single-file libraries that are downloaded, not ours
THIRD_PARTY = {"dr_wav.h", "dr_flac.h"}

# Component of every file of src/ (phase 4 moves them into directories)
CORE = {"algo", "algorithm_settings", "audio", "audio_clock", "audio_file",
        "computer", "config", "trend", "session", "serializer", "positional",
        "guided", "debug", "tg_config", "tg_alloc", "watch_position",
        "config_file", "error", "format", "audio_analysis", "audio_buffer",
        "audio_input", "measurement"}
CLI = {"cli"}
RENDER = {"render", "correlations", "paperstrip_render", "waveform_render",
          "trend_render", "report"}

KEYWORDS = {"if", "for", "while", "switch", "return", "sizeof", "else", "do",
            "case", "defined", "typeof", "__attribute__", "alignof"}

DECISION_RE = re.compile(r"\b(?:if|for|while|case)\b|&&|\|\||\?")
FUNC_RE = re.compile(
    r"([A-Za-z_]\w*)\s*\(((?:[^()]|\([^()]*\))*)\)"
    r"\s*(?:__attribute__\s*\(\(.*\)\)\s*)?$", re.S)
TOKEN_RE = re.compile(r"([A-Za-z_]\w*)(\s*\()?")
INCLUDE_RE = re.compile(r'^\s*#\s*include\s*([<"])([^>"]+)[>"]', re.M)

COUPLING = [
    ("gtk", re.compile(r"\b(?:gtk_\w+|GTK_\w+|Gtk\w+|gdk_\w+|GDK_\w+|Gdk\w+)")),
    ("cairo", re.compile(r"\b(?:cairo_\w+|CAIRO_\w+|pango_\w+|Pango\w+)")),
    ("glib", re.compile(r"\b(?:g_\w+|G_\w+|gint\w*|guint\w*|gboolean|"
                        r"gchar|gpointer|GString|GList|GError|GThread)\b")),
    ("portaudio", re.compile(r"\b(?:Pa_\w+|Pa[A-Z]\w+)")),
    ("fftw", re.compile(r"\bfftw\w*")),
]


def component(name):
    """Component a source file belongs to."""
    base = os.path.splitext(os.path.basename(name))[0]
    if name.endswith("tg.h"):
        return "shared"
    if base in CORE:
        return "core"
    if base in CLI:
        return "cli"
    if base in RENDER:
        return "render"
    return "ui"


def scan(text):
    """Blank comments and string contents; classify every line.

    Returns (clean, has_code, has_comment): clean has the same length and
    line structure as text.
    """
    n = len(text)
    out = []
    has_code = [False]
    has_comment = [False]
    line = 0
    state = 0  # 0 code, 1 line comment, 2 block comment, 3 string, 4 char
    i = 0
    while i < n:
        c = text[i]
        nxt = text[i + 1] if i + 1 < n else ""
        if c == "\n":
            out.append("\n")
            line += 1
            has_code.append(False)
            has_comment.append(False)
            if state == 1:
                state = 0
            i += 1
            continue
        if state == 0:
            if c == "/" and nxt == "/":
                state = 1
                has_comment[line] = True
                out.append("  ")
                i += 2
                continue
            if c == "/" and nxt == "*":
                state = 2
                has_comment[line] = True
                out.append("  ")
                i += 2
                continue
            if c == '"':
                state = 3
                has_code[line] = True
                out.append('"')
            elif c == "'":
                state = 4
                has_code[line] = True
                out.append("'")
            else:
                if not c.isspace():
                    has_code[line] = True
                out.append(c)
        elif state == 1:
            has_comment[line] = True
            out.append(" ")
        elif state == 2:
            has_comment[line] = True
            if c == "*" and nxt == "/":
                state = 0
                out.append("  ")
                i += 2
                continue
            out.append(" ")
        else:
            has_code[line] = True
            quote = '"' if state == 3 else "'"
            if c == "\\" and nxt not in ("", "\n"):
                out.append("  ")
                i += 2
                continue
            if c == quote:
                state = 0
                out.append(quote)
            else:
                out.append(" ")
        i += 1
    if text.endswith("\n") and len(has_code) > 1:
        has_code.pop()
        has_comment.pop()
    return "".join(out), has_code, has_comment


def blank_preprocessor(clean):
    """Blank preprocessor directives (and their continuations)."""
    lines = clean.split("\n")
    cont = False
    for k, ln in enumerate(lines):
        if cont or ln.lstrip().startswith("#"):
            cont = ln.rstrip().endswith("\\")
            lines[k] = ""
        else:
            cont = False
    return "\n".join(lines)


def split_params(text):
    """Number of parameters of a parameter list."""
    text = text.strip()
    if text in ("", "void"):
        return 0
    depth = 0
    count = 1
    for ch in text:
        if ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
        elif ch == "," and depth == 0:
            count += 1
    return count


def find_functions(clean, path):
    """Functions defined in clean (top-level blocks with a parameter list)."""
    nl = [m.start() for m in re.finditer("\n", clean)]

    def line_of(pos):
        return bisect.bisect_right(nl, pos - 1) + 1

    funcs = []
    n = len(clean)
    seg = 0
    i = 0
    while i < n:
        c = clean[i]
        if c == ";":
            seg = i + 1
        elif c == "{":
            depth = 0
            j = i
            while j < n:
                if clean[j] == "{":
                    depth += 1
                elif clean[j] == "}":
                    depth -= 1
                    if depth == 0:
                        break
                j += 1
            header = clean[seg:i].rstrip()
            m = FUNC_RE.search(header)
            if (m and m.group(1) not in KEYWORDS
                    and "=" not in header[:m.start()]):
                name = m.group(1)
                start = seg + m.start(1)
                funcs.append({
                    "name": name,
                    "file": path,
                    "line": line_of(start),
                    "end": line_of(j),
                    "lines": line_of(j) - line_of(start) + 1,
                    "params": split_params(m.group(2)),
                    "cc": 1 + len(DECISION_RE.findall(clean[i:j + 1])),
                    "static": bool(re.search(r"\bstatic\b", header[:m.start()])),
                    "body": clean[i:j + 1],
                })
            seg = j + 1
            i = j
        i += 1
    return funcs


def analyse_file(root, rel):
    with open(os.path.join(root, rel), encoding="utf-8", errors="replace") as f:
        text = f.read()
    clean, has_code, has_comment = scan(text)
    total = len(has_code)
    code = sum(1 for c in has_code if c)
    comment = sum(1 for c in has_comment if c)
    comment_only = sum(1 for c, m in zip(has_code, has_comment) if m and not c)
    blank = sum(1 for c, m in zip(has_code, has_comment) if not c and not m)
    clean = blank_preprocessor(clean)
    coupling = {}
    for label, rx in COUPLING:
        count = len(rx.findall(clean))
        if count:
            coupling[label] = count
    includes = [(k, n) for k, n in INCLUDE_RE.findall(text)]
    return {
        "path": rel.replace("\\", "/"),
        "component": component(rel),
        "lines": total,
        "code": code,
        "comment": comment,
        "comment_only": comment_only,
        "blank": blank,
        "includes": includes,
        "coupling": coupling,
        "funcs": find_functions(clean, rel.replace("\\", "/")),
    }


def collect(root, include_tests):
    files = []
    for sub in ("src", "tests") if include_tests else ("src",):
        base = os.path.join(root, sub)
        if not os.path.isdir(base):
            continue
        # src/ has a folder per component (core, cli, ui, ui/render)
        for folder, dirs, names in os.walk(base):
            dirs.sort()
            for name in sorted(names):
                if name in THIRD_PARTY or not name.endswith((".c", ".h")):
                    continue
                files.append(os.path.relpath(os.path.join(folder, name), root))
    return files


def build_graph(infos):
    """Fill callers/callees/refs on every function of src/."""
    defs = defaultdict(list)
    for fi in infos:
        for fn in fi["funcs"]:
            fn["component"] = fi["component"]
            fn["callers"] = set()
            fn["callees"] = set()
            fn["refs"] = 0
            defs[fn["name"]].append(fn)

    def resolve(name, caller):
        cands = defs.get(name, [])
        same = [c for c in cands if c["file"] == caller["file"]]
        return same or ([c for c in cands if not c["static"]] or cands)

    for fi in infos:
        for fn in fi["funcs"]:
            for m in TOKEN_RE.finditer(fn["body"]):
                name, paren = m.group(1), m.group(2)
                if name in KEYWORDS or name not in defs:
                    continue
                for target in resolve(name, fn):
                    if paren:
                        if target is not fn:
                            fn["callees"].add((target["file"], name))
                            target["callers"].add((fn["file"], fn["name"]))
                    elif target is not fn:
                        target["refs"] += 1
    return defs


def pct(a, b):
    return 100.0 * a / b if b else 0.0


def load_exceptions(root):
    path = os.path.join(root, "tools", "quality", "complexity-exceptions.txt")
    result = set()
    if os.path.isfile(path):
        with open(path, encoding="utf-8") as f:
            for ln in f:
                ln = ln.split("#")[0].strip()
                if ln:
                    result.add(ln)
    return result


def load_thresholds(root):
    """Thresholds of tools/quality/thresholds.json, with the plan defaults."""
    limits = {"max_cc": 15, "max_lines": 100, "max_params": 6}
    path = os.path.join(root, "tools", "quality", "thresholds.json")
    if os.path.isfile(path):
        with open(path, encoding="utf-8") as f:
            limits.update({k: v for k, v in json.load(f).items()
                           if k in limits})
    return limits


def write_exceptions(root, over, allow_new):
    """Rewrite the exception list; by default it can only shrink."""
    path = os.path.join(root, "tools", "quality", "complexity-exceptions.txt")
    current = load_exceptions(root)
    now = {f"{fn['file']}:{fn['name']}" for fn in over}
    keep = now if allow_new or not current else (now & current)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("# Functions allowed to exceed the thresholds of "
                "thresholds.json (file:function).\n"
                "# The list may only shrink: refactor a function, then run\n"
                "#   python tools/metrics.py --update-exceptions\n"
                "# Adding an entry needs a reviewed reason in the commit.\n")
        for entry in sorted(keep):
            f.write(entry + "\n")
    return len(keep)


def table(headers, rows):
    out = ["| " + " | ".join(headers) + " |",
           "|" + "|".join("---" for _ in headers) + "|"]
    for r in rows:
        out.append("| " + " | ".join(str(c) for c in r) + " |")
    return "\n".join(out)


def report(infos, args):
    src = [f for f in infos if f["path"].startswith("src/")]
    tests = [f for f in infos if f["path"].startswith("tests/")]
    funcs = [fn for f in src for fn in f["funcs"]]
    out = []
    out.append("# Quality baseline (generated)\n")
    out.append("Generated by `tools/metrics.py`. Do not edit by hand: "
               "`python tools/metrics.py --out docs/quality/baseline.md`.\n")
    out.append("The metrics come from a lightweight parser, not from a "
               "compiler. Calls through function pointers and "
               "signal callbacks do not count as calls; they are counted "
               f"as references. Thresholds: complexity ≤ {args.max_cc}, "
               f"length ≤ {args.max_lines} lines, parameters ≤ "
               f"{args.max_params}.\n")

    # Components
    comps = defaultdict(lambda: defaultdict(int))
    comp_funcs = defaultdict(list)
    for f in src:
        c = comps[f["component"]]
        c["files"] += 1
        for k in ("lines", "code", "comment", "blank"):
            c[k] += f[k]
        comp_funcs[f["component"]].extend(f["funcs"])
    rows = []
    for name in ("core", "render", "ui", "cli", "shared"):
        if name not in comps:
            continue
        c = comps[name]
        fl = comp_funcs[name]
        rows.append([name, c["files"], c["code"], c["comment"],
                     c["blank"], f"{pct(c['comment'], c['code']):.0f} %",
                     len(fl),
                     f"{sum(x['cc'] for x in fl) / len(fl):.1f}" if fl else "-",
                     max((x["cc"] for x in fl), default="-"),
                     sum(1 for x in fl if x["cc"] > args.max_cc)])
    tot_code = sum(f["code"] for f in src)
    tot_comment = sum(f["comment"] for f in src)
    rows.append(["**total**", len(src), tot_code, tot_comment,
                 sum(f["blank"] for f in src),
                 f"{pct(tot_comment, tot_code):.0f} %", len(funcs),
                 f"{sum(x['cc'] for x in funcs) / len(funcs):.1f}" if funcs else "-",
                 max((x["cc"] for x in funcs), default="-"),
                 sum(1 for x in funcs if x["cc"] > args.max_cc)])
    out.append("## Summary by component (src/)\n")
    out.append("Comments = lines with any comment (includes "
               "trailing ones); ratio = comments / code.\n")
    out.append(table(["component", "files", "code", "comments",
                      "blank", "ratio", "functions", "CC mean", "CC max",
                      f"CC > {args.max_cc}"], rows))
    out.append("")
    if tests:
        out.append(f"Tests: {len(tests)} files, "
                   f"{sum(f['code'] for f in tests)} lines of code, "
                   f"{sum(f['comment'] for f in tests)} of comments.\n")

    # Files
    out.append("## Files (src/), largest first\n")
    rows = []
    for f in sorted(src, key=lambda x: -x["code"]):
        rows.append([f"`{f['path']}`", f["component"], f["code"],
                     f["comment"], f"{pct(f['comment'], f['code']):.0f} %",
                     len(f["funcs"]),
                     max((x["cc"] for x in f["funcs"]), default="-")])
    out.append(table(["file", "component", "code", "comments",
                      "ratio", "functions", "CC max"], rows))
    out.append("")

    # Over-threshold functions
    over = [fn for fn in funcs if fn["cc"] > args.max_cc
            or fn["lines"] > args.max_lines or fn["params"] > args.max_params]
    over.sort(key=lambda x: -x["cc"])
    out.append(f"## Functions over some threshold ({len(over)} of "
               f"{len(funcs)})\n")
    rows = [[f"`{fn['name']}`", f"`{fn['file']}:{fn['line']}`", fn["cc"],
             fn["lines"], fn["params"], len(fn["callers"]),
             len(fn["callees"])] for fn in over]
    out.append(table(["function", "location", "CC", "lines", "params",
                      "callers", "callees"], rows))
    out.append("")

    # Fan-in / fan-out
    out.append("## Highest fan-in (most called)\n")
    rows = [[f"`{fn['name']}`", f"`{fn['file']}`", len(fn["callers"]), fn["refs"]]
            for fn in sorted(funcs, key=lambda x: -len(x["callers"]))[:20]]
    out.append(table(["function", "file", "callers", "refs"], rows))
    out.append("")
    out.append("## Highest fan-out (calls the most)\n")
    rows = [[f"`{fn['name']}`", f"`{fn['file']}`", len(fn["callees"]), fn["cc"]]
            for fn in sorted(funcs, key=lambda x: -len(x["callees"]))[:20]]
    out.append(table(["function", "file", "callees", "CC"], rows))
    out.append("")

    # Unused static functions
    unused = [fn for fn in funcs if fn["static"] and not fn["callers"]
              and not fn["refs"]]
    out.append(f"## `static` functions with no calls or references "
               f"({len(unused)})\n")
    if unused:
        out.append(table(["function", "location"],
                          [[f"`{fn['name']}`", f"`{fn['file']}:{fn['line']}`"]
                           for fn in unused]))
    else:
        out.append("None.")
    out.append("")

    # Coupling
    out.append("## Library coupling per file\n")
    out.append("Number of symbols of each library that appear in the "
               "file (without comments or strings). `core` and `cli` "
               "should end up with no `gtk` or `cairo`.\n")
    rows = []
    for f in sorted(src, key=lambda x: (x["component"], x["path"])):
        if f["path"].endswith(".c"):
            cp = f["coupling"]
            rows.append([f"`{f['path']}`", f["component"],
                         cp.get("gtk", 0), cp.get("cairo", 0),
                         cp.get("glib", 0), cp.get("portaudio", 0),
                         cp.get("fftw", 0)])
    out.append(table(["file", "component", "gtk", "cairo", "glib",
                      "portaudio", "fftw"], rows))
    out.append("")
    bad = [f for f in src if f["component"] in ("core", "cli")
           and (f["coupling"].get("gtk") or f["coupling"].get("cairo"))]
    if bad:
        out.append("Files of `core`/`cli` with GTK or cairo:\n")
        for f in bad:
            out.append(f"- `{f['path']}`: {f['coupling']}")
        out.append("")

    # Cross-component edges
    byname = {}
    for fn in funcs:
        byname.setdefault(fn["name"], []).append(fn)
    edges = defaultdict(int)
    core_to_other = defaultdict(set)
    for fn in funcs:
        for (cf, cname) in fn["callees"]:
            target = next((t for t in byname.get(cname, [])
                           if t["file"] == cf), None)
            if target and target["component"] != fn["component"]:
                edges[(fn["component"], target["component"])] += 1
                if fn["component"] in ("core", "cli") and \
                        target["component"] not in ("core", "shared"):
                    core_to_other[(fn["file"], fn["name"])].add(
                        (target["component"], cname, cf))
    out.append("## Calls between components\n")
    rows = [[a, b, n] for (a, b), n in sorted(edges.items())]
    out.append(table(["from", "to", "calls"], rows))
    out.append("")
    out.append("### Calls from `core`/`cli` to render or ui\n")
    out.append("These are the dependencies that phase 4 replaces with "
               "callbacks. The symbols that the tests resolve with "
               "`tests/stubs.c` are usually here.\n")
    if core_to_other:
        rows = []
        for (f, name), tg in sorted(core_to_other.items()):
            for comp, cname, cf in sorted(tg):
                rows.append([f"`{f}`", f"`{name}`", comp, f"`{cname}`",
                             f"`{cf}`"])
        out.append(table(["file", "function", "to", "calls",
                          "defined in"], rows))
    else:
        out.append("None found.")
    out.append("")

    # Includes
    out.append("## Headers\n")
    rows = []
    for f in sorted(src + tests, key=lambda x: x["path"]):
        local = [n for k, n in f["includes"] if k == '"']
        if local:
            rows.append([f"`{f['path']}`", ", ".join(f"`{n}`" for n in local)])
    out.append("Project headers included by each file "
               "(`#include \"...\"`):\n")
    out.append(table(["file", "includes"], rows))
    out.append("")
    incl_c = [f["path"] for f in tests
              if any(n.endswith(".c") for k, n in f["includes"] if k == '"')]
    out.append(f"Tests that include a `.c` of `src/` ({len(incl_c)}): "
               + (", ".join(f"`{p}`" for p in incl_c) or "none") + ".\n")
    return "\n".join(out) + "\n"


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--root", default=os.path.join(os.path.dirname(
        os.path.abspath(__file__)), ".."))
    ap.add_argument("--out", help="Markdown report (default: stdout)")
    ap.add_argument("--json", help="machine-readable per-function data")
    ap.add_argument("--max-cc", type=int)
    ap.add_argument("--max-lines", type=int)
    ap.add_argument("--max-params", type=int)
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--update-exceptions", action="store_true",
                    help="rewrite tools/quality/complexity-exceptions.txt "
                         "with the functions over a threshold; it only "
                         "removes entries unless --allow-new is given")
    ap.add_argument("--allow-new", action="store_true")
    args = ap.parse_args()
    root = os.path.abspath(args.root)
    limits = load_thresholds(root)
    for key in ("max_cc", "max_lines", "max_params"):
        if getattr(args, key) is None:
            setattr(args, key, limits[key])

    infos = [analyse_file(root, rel) for rel in collect(root, True)]
    build_graph([f for f in infos if f["path"].startswith("src/")])
    text = report(infos, args)
    if args.out:
        with open(args.out, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
    elif not args.check:
        sys.stdout.write(text)

    funcs = [fn for f in infos if f["path"].startswith("src/")
             for fn in f["funcs"]]
    if args.json:
        data = [{k: (sorted(map(list, v)) if isinstance(v, set) else v)
                 for k, v in fn.items() if k != "body"} for fn in funcs]
        with open(args.json, "w", encoding="utf-8", newline="\n") as f:
            json.dump(data, f, indent=1)

    if args.update_exceptions:
        over = [fn for fn in funcs
                if fn["cc"] > args.max_cc or fn["lines"] > args.max_lines
                or fn["params"] > args.max_params]
        print(f"{write_exceptions(root, over, args.allow_new)} exceptions "
              "written", file=sys.stderr)

    if args.check:
        exc = load_exceptions(root)
        bad = [fn for fn in funcs
               if (fn["cc"] > args.max_cc or fn["lines"] > args.max_lines
                   or fn["params"] > args.max_params)
               and f"{fn['file']}:{fn['name']}" not in exc]
        for fn in bad:
            print(f"{fn['file']}:{fn['line']}: {fn['name']} cc={fn['cc']} "
                  f"lines={fn['lines']} params={fn['params']}",
                  file=sys.stderr)
        return 1 if bad else 0
    return 0


if __name__ == "__main__":
    sys.exit(main())
