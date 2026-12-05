#!/usr/bin/env python3
"""Regression of tg-expert-cli against the timegrapher corpus (TG-38).

Corpus: https://github.com/peterhudson/timegrapher-corpus. The recordings
(FLAC) are the assets of its releases; each release is named after a folder
of takes/, whose README.md gives the values of two other programs on the same
files: tg (tg-mod) and timegrapher.

The recordings and those values are in a CSV table (by default corpus.csv
next to this script), one row per recording:

    recording_url,lift_angle,bph,target_be,target_amp,target_rate,
        timegrapher_be,timegrapher_amp,timegrapher_rate

target_* are tg's values, timegrapher_* timegrapher's (these columns may be
left out). Lines starting with '#' are comments; an empty value is not
compared. The values are written by hand from the READMEs, not read from
them.

For each row the recording is downloaded (or taken from --local-dir),
analysed with tg-expert-cli at the bph and lift angle of the table, settling
0 and cal 0 (the corpus gives rates on the sound card clock), and deleted
again unless it came from --local-dir or --keep is given. A metric FAILS
when tg-expert is farther than its tolerance from every reference given for
it (tg and timegrapher): it passes when it agrees with at least one. The
results go to --out (default results/ next to this script):

    results_TAG.csv   one row per recording, values, differences and status
    summary_TAG.md    the same as a table, with the tolerances
    raw_TAG/          the output of tg-expert-cli for each recording

TAG is the version of tg-expert-cli (v0.13.0), or --tag, so that runs of
different versions or settings can be kept side by side. The two files are
written again after every recording, with those done so far (the summary says
how many), so that a long run can be followed. A file that cannot be written
(open in another program) is skipped until it can; at the end it is written
with the time in its name instead.

A metric listed in the column ref_suspect of a row (its references are not
trusted, for the reason given in corpus.csv) does not fail: outside the
tolerance it gives the status "FAIL (ref)", which is reported apart.

Exit status: 0 all within tolerance (or outside it only with a suspect
reference), 1 some metric outside it, 2 some recording could not be
downloaded or analysed.

Examples (from the root of the repository):

    python tests/corpus/regression.py
    python tests/corpus/regression.py -j 4
    python tests/corpus/regression.py --local-dir tests/take_1
    python tests/corpus/regression.py --only 20min_newstand --keep

-j N analyses N recordings at a time (downloads included). tg-expert-cli
already uses several cores for each recording, so a few jobs are enough;
with more than one, the progress lines are not shown.

Behind a proxy that inspects HTTPS (certificate not trusted), in this
order of preference:

    pip install truststore        (the system certificate store is used)
    --ca-file proxy-ca.pem        (the proxy's certificate)
    --curl "C:/Windows/System32/curl.exe --ssl-no-revoke"
    --insecure                    (no check at all)
"""

import argparse
import concurrent.futures
import csv
import datetime
import os
import re
import shlex
import shutil
import ssl
import subprocess
import sys
import threading
import time
import urllib.error
import urllib.parse
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))

# Allowed difference |tg-expert - reference|. The CLI prints the rate with one
# decimal and the beat error with two, which limits the comparison.
TOLERANCE = {"rate": 2.0, "amp": 10.0, "be": 0.2}

METRICS = ("rate", "amp", "be")
# Outside the tolerance only for metrics whose references are not trusted (ref_suspect)
REF_FAIL = "FAIL (ref)"
STATUSES = ("PASS", REF_FAIL, "FAIL", "ERROR")
# The references: name in the results, prefix of the CSV columns
REFERENCES = (("tg", "target_"), ("timegrapher", "timegrapher_"))
COLUMNS = ["recording_url", "lift_angle", "bph", "target_be", "target_amp", "target_rate"]

# The rows of the summary table of tg-expert-cli
ROWS = {"rate": "Rate (s/d)", "amp": "Amplitude (deg)", "be": "Beat error (ms)"}

print_lock = threading.Lock()


def say(text):
    with print_lock:
        print(text, flush=True)


def on_terminal():
    """The error output is a terminal. The terminals of MSYS2 and Cygwin
    (mintty) are pipes for a Windows Python, so isatty() is false there; they
    set TERM, as tg-expert-cli also checks."""
    if sys.stderr.isatty():
        return True
    if os.name == "nt":
        term = os.environ.get("TERM", "")
        return bool(term) and term != "dumb"
    return False


def default_cli():
    for name in ("tg-expert-cli.exe", "tg-expert-cli"):
        path = os.path.join(ROOT, name)
        if os.path.isfile(path):
            return path
    return os.path.join(ROOT, "tg-expert-cli")


def read_table(path):
    """The rows of the CSV, without comments"""
    rows = []
    with open(path, newline="", encoding="utf-8") as f:
        lines = [l for l in f if l.strip() and not l.lstrip().startswith("#")]
    reader = csv.DictReader(lines)
    missing = [c for c in COLUMNS if c not in (reader.fieldnames or [])]
    if missing:
        sys.exit("%s: missing columns: %s" % (path, ", ".join(missing)))
    for n, row in enumerate(reader, 2):
        row = {k: (v or "").strip() for k, v in row.items() if k}
        if not row["recording_url"]:
            continue
        row["line"] = n
        rows.append(row)
    return rows


def recording_name(url):
    """'<release>/<file>' from a release download URL, else the file name"""
    parts = urllib.parse.urlparse(url).path.split("/")
    name = urllib.parse.unquote(parts[-1])
    if "download" in parts:
        i = parts.index("download")
        if i + 2 < len(parts):
            return urllib.parse.unquote(parts[i + 1]) + "/" + name
    return name


def ssl_context(ca_file, insecure):
    """The certificates to trust. A proxy that inspects HTTPS presents its own
    certificate, which is in the system store but not in Python's: the
    system store is used when the 'truststore' package is installed
    (pip install truststore), or give the proxy's CA with --ca-file. Only
    as a last resort, --insecure does not check certificates at all."""
    if insecure:
        print("warning: --insecure: HTTPS certificates are not checked", file=sys.stderr)
        return ssl._create_unverified_context()
    if ca_file:
        return ssl.create_default_context(cafile=ca_file)
    try:
        import truststore
        return truststore.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
    except ImportError:
        return ssl.create_default_context()


def download(url, dest, args, show):
    tmp = dest + ".part"
    os.makedirs(os.path.dirname(dest), exist_ok=True)
    if args.curl:
        # An external curl, which may use the system certificate store
        # (on Windows: --curl "C:/Windows/System32/curl.exe --ssl-no-revoke")
        cmd = shlex.split(args.curl, posix=os.name != "nt") + ["-fL", "--retry", "2", "-o", tmp, url]
        if not show:
            cmd.insert(1, "-s")
        if subprocess.run(cmd).returncode:
            if os.path.exists(tmp):
                os.remove(tmp)
            raise RuntimeError("curl could not download %s" % url)
        os.replace(tmp, dest)
        return
    req = urllib.request.Request(url, headers={"User-Agent": "tg-expert-regression"})
    try:
        r = urllib.request.urlopen(req, timeout=60, context=args.ssl_context)
    except urllib.error.URLError as e:
        if isinstance(e.reason, ssl.SSLCertVerificationError):
            raise RuntimeError("certificate not trusted (%s). Try: pip install truststore, "
                               "--ca-file PROXY_CA.pem, or --curl" % e.reason.verify_message)
        raise
    with r, open(tmp, "wb") as f:
        total = int(r.headers.get("Content-Length") or 0)
        done = 0
        while True:
            block = r.read(1 << 20)
            if not block:
                break
            f.write(block)
            done += len(block)
            if show and total:
                sys.stderr.write("\r  downloading %3d%%" % (100 * done // total))
                sys.stderr.flush()
    if show:
        sys.stderr.write("\r" + " " * 24 + "\r")
    os.replace(tmp, dest)


def run_cli(cmd, show):
    """Run tg-expert-cli; its error output is passed on as it comes when show
    (the progress line, written over itself), and kept without the progress
    lines. Returns an object with returncode, stdout and stderr."""
    proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    err = bytearray()

    def relay():
        fd = proc.stderr.fileno()
        while True:
            block = os.read(fd, 256)
            if not block:
                break
            err.extend(block)
            if show:
                sys.stderr.write(block.decode("utf-8", "replace"))
                sys.stderr.flush()

    thread = threading.Thread(target=relay, daemon=True)
    thread.start()
    out = proc.stdout.read()
    proc.wait()
    thread.join()
    if show:
        sys.stderr.write("\r" + " " * 72 + "\r")
        sys.stderr.flush()
    # Without the progress: the text after the last '\r' of each line
    lines = [l.split("\r")[-1].rstrip() for l in err.decode("utf-8", "replace").split("\n")]
    return subprocess.CompletedProcess(cmd, proc.returncode,
                                       out.decode("utf-8", "replace"),
                                       "\n".join(l for l in lines if l))


def parse_output(text):
    """The means of the table, the share with signal and the speed"""
    out = {"rate": None, "amp": None, "be": None, "signal": None, "speed": None,
           "analysis_s": None}
    for key, label in ROWS.items():
        m = re.search(r"^%s\s+([+-]?\d+(?:\.\d+)?)" % re.escape(label), text, re.M)
        if m:
            out[key] = float(m.group(1))
    m = re.search(r"^Summarised:.*?(\d+)% with signal", text, re.M)
    if m:
        out["signal"] = float(m.group(1))
    m = re.search(r"^Analysed in ([\d.]+) s(?: \(([\d.]+)x real time\))?", text, re.M)
    if m:
        out["analysis_s"] = float(m.group(1))
        if m.group(2):
            out["speed"] = float(m.group(2))
    return out


def number(s):
    try:
        return float(s) if s not in ("", None) else None
    except ValueError:
        return None


def fmt(v, digits):
    return "" if v is None else "%.*f" % (digits, v)


def compare(res, row, tolerance):
    """For each metric, the difference with each reference; a metric fails
    when it is outside the tolerance of every reference it has. Returns the
    failures, as text, and those of the metrics whose references are marked
    as not trusted (column ref_suspect), apart."""
    suspect = set((row.get("ref_suspect") or "").replace(",", " ").split())
    fails, ref_fails = [], []
    for key in METRICS:
        refs = []
        for ref, prefix in REFERENCES:
            target = number(row.get(prefix + key))
            res["%s_%s" % (ref, key)] = target
            diff = None
            if target is not None and res.get(key) is not None:
                diff = res[key] - target
            res["diff_%s_%s" % (ref, key)] = diff
            if target is not None:
                refs.append((ref, diff))
        if not refs:
            continue
        if res.get(key) is None:
            fails.append(key + " no data")
            continue
        if all(abs(d) > tolerance[key] + 1e-9 for _, d in refs):
            text = "%s %s" % (key, ", ".join("%+g vs %s" % (round(d, 2), r) for r, d in refs))
            (ref_fails if key in suspect else fails).append(text)
    return fails, ref_fails


def process(i, total, row, args, tolerance, raw_dir, show):
    """Download, analyse and compare one recording"""
    url = row["recording_url"]
    name = recording_name(url)
    file_name = name.split("/")[-1]
    # Always said when it starts: a recording takes a while (download and analysis)
    say("[%d/%d] %s%s" % (i, total, name, "" if show else " ..."))
    res = {"index": i, "recording": name, "url": url, "bph": row["bph"],
           "lift_angle": row["lift_angle"], "status": "", "error": ""}
    local = None
    for d in args.local_dir:
        if os.path.isfile(os.path.join(d, file_name)):
            local = os.path.join(d, file_name)
            break
    path = local or os.path.join(args.downloads, name.replace("/", os.sep))
    downloaded = False
    try:
        if not local and not os.path.isfile(path):
            download(url, path, args, show)
            downloaded = True
        cmd = [args.cli, "--bph", row["bph"], "--lift-angle", row["lift_angle"],
               "--cal", "0", "--settling", "0", "--progress" if show else "-q", path]
        t0 = time.monotonic()
        proc = run_cli(cmd, show)
        res["wall_s"] = time.monotonic() - t0
        raw_name = name.replace("/", "__") + ".txt"
        with open(os.path.join(raw_dir, raw_name), "w", encoding="utf-8") as f:
            f.write("$ " + " ".join(cmd) + "\n\n" + proc.stdout)
            if proc.stderr:
                f.write("\n--- stderr ---\n" + proc.stderr)
        res["exit"] = proc.returncode
        if proc.returncode != 0:
            last = (proc.stderr.strip().splitlines() or [""])[-1]
            raise RuntimeError("tg-expert-cli exited with %d: %s" % (proc.returncode, last))
        res.update(parse_output(proc.stdout))
        fails, ref_fails = compare(res, row, tolerance)
        res["status"] = "FAIL" if fails else REF_FAIL if ref_fails else "PASS"
        res["error"] = "; ".join(fails + ["%s (reference suspect)" % t for t in ref_fails])
    except Exception as e:  # a recording that cannot be had or analysed
        res["status"] = "ERROR"
        res["error"] = str(e)
    finally:
        if downloaded and not args.keep and os.path.isfile(path):
            os.remove(path)
    say("%s[%d/%d] %s  %s  rate %s  amp %s  BE %s  %s" % (
        "  " if show else "", i, total, "" if show else name, res["status"],
        fmt(res.get("rate"), 1), fmt(res.get("amp"), 0), fmt(res.get("be"), 2), res["error"]))
    return res


def main():
    p = argparse.ArgumentParser(description="Regression of tg-expert-cli against the timegrapher corpus.")
    p.add_argument("--csv", default=os.path.join(HERE, "corpus.csv"), help="table of recordings")
    p.add_argument("--cli", default=default_cli(), help="tg-expert-cli to test")
    p.add_argument("--out", default=os.path.join(HERE, "results"), help="folder for the results")
    p.add_argument("--tag", help="name of this run in the result files (default: the version "
                   "of tg-expert-cli, e.g. v0.13.0)")
    p.add_argument("--downloads", default=os.path.join(HERE, "downloads"),
                   help="folder for the recordings while they are analysed")
    p.add_argument("--local-dir", action="append", default=[],
                   help="look for the recording (by file name) here first; such files are not deleted")
    p.add_argument("--keep", action="store_true", help="do not delete the downloaded recordings")
    p.add_argument("--only", help="only the recordings whose URL contains this text")
    p.add_argument("-j", "--jobs", type=int, default=1,
                   help="recordings analysed at a time (default 1)")
    p.add_argument("--rate-tol", type=float, default=TOLERANCE["rate"], help="s/d")
    p.add_argument("--amp-tol", type=float, default=TOLERANCE["amp"], help="degrees")
    p.add_argument("--be-tol", type=float, default=TOLERANCE["be"], help="ms")
    p.add_argument("--ca-file", help="PEM file with the certificate of a proxy that inspects HTTPS")
    p.add_argument("--curl", help="download with this curl command instead, e.g. "
                   "\"C:/Windows/System32/curl.exe --ssl-no-revoke\"")
    p.add_argument("--insecure", action="store_true",
                   help="do not check HTTPS certificates (last resort)")
    p.add_argument("--progress", dest="progress", action="store_true", default=None,
                   help="show the progress lines (with one job) also when not on a terminal")
    p.add_argument("--no-progress", dest="progress", action="store_false",
                   help="do not show the progress lines")
    args = p.parse_args()
    # Each line as soon as it is printed, also through a pipe (mintty)
    for stream in (sys.stdout, sys.stderr):
        try:
            stream.reconfigure(line_buffering=True)
        except (AttributeError, ValueError):
            pass
    if args.jobs < 1:
        sys.exit("--jobs must be 1 or more")
    args.ssl_context = ssl_context(args.ca_file, args.insecure)
    tolerance = {"rate": args.rate_tol, "amp": args.amp_tol, "be": args.be_tol}

    if not os.path.isfile(args.cli):
        sys.exit("tg-expert-cli not found: %s (build it with make, or give --cli)" % args.cli)
    rows = read_table(args.csv)
    if args.only:
        rows = [r for r in rows if args.only in r["recording_url"]]
    if not rows:
        sys.exit("no recordings to analyse")
    args.cli_version = cli_version(args.cli)
    if not args.tag:
        m = re.search(r"\d+(\.\d+)+\S*", args.cli_version)
        args.tag = "v" + m.group(0) if m else datetime.datetime.now().strftime("%Y%m%d-%H%M")
    args.tag = re.sub(r"[^\w.+-]", "_", args.tag)
    raw_dir = os.path.join(args.out, "raw_" + args.tag)
    os.makedirs(raw_dir, exist_ok=True)
    print("Results of %s go to %s (tag %s)" % (args.cli_version or args.cli, args.out, args.tag),
          flush=True)

    # Progress lines only with one job on a terminal: several would mix
    show = args.jobs == 1 and (args.progress if args.progress is not None else on_terminal())
    t0 = time.monotonic()
    results = []
    # The result files are written again after every recording, with those done so
    # far, so that a long run can be followed (and is not lost if it is stopped)
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        futures = [pool.submit(process, i, len(rows), row, args, tolerance, raw_dir, show)
                   for i, row in enumerate(rows, 1)]
        try:
            for f in concurrent.futures.as_completed(futures):
                results.append(f.result())
                results.sort(key=lambda r: r["index"])
                if len(results) < len(rows):
                    write_results(args, results, tolerance, time.monotonic() - t0,
                                  total=len(rows), partial=True)
        except KeyboardInterrupt:
            for f in futures:
                f.cancel()
            if results:
                write_results(args, results, tolerance, time.monotonic() - t0,
                              total=len(rows), partial=True)
            raise
    elapsed = time.monotonic() - t0

    if not args.keep and os.path.isdir(args.downloads):
        shutil.rmtree(args.downloads, ignore_errors=True)

    write_results(args, results, tolerance, elapsed, total=len(rows))
    count = {s: sum(r["status"] == s for r in results) for s in STATUSES}
    print("\n%d recordings: %d pass, %d fail (reference suspect), %d fail, %d error, in %.0f s "
          "with %d job%s. Results in %s" % (
              len(results), count["PASS"], count[REF_FAIL], count["FAIL"], count["ERROR"],
              elapsed, args.jobs, "" if args.jobs == 1 else "s", args.out))
    return 2 if count["ERROR"] else 1 if count["FAIL"] else 0


def cli_version(cli):
    """'tg-expert-cli 0.13.0', or '' if it cannot be asked."""
    try:
        return subprocess.run([cli, "--version"], capture_output=True, text=True,
                              timeout=30).stdout.strip()
    except (OSError, subprocess.SubprocessError):
        return ""


_locked_warned = set()


def open_output(folder, name, partial=False, **kwargs):
    """Open folder/name for writing. If it cannot be written (on Windows, a file open
    in another program is locked): during the run (partial) skip this update, it is
    written again with the next recording; at the end use a name with the time
    instead, so that the results of a long run are not lost. Returns None if skipped."""
    path = os.path.join(folder, name)
    try:
        return open(path, "w", encoding="utf-8", **kwargs)
    except PermissionError:
        if partial:
            if path not in _locked_warned:
                _locked_warned.add(path)
                print("%s cannot be written now (open in another program?): updated "
                      "when it can be" % path, file=sys.stderr, flush=True)
            return None
        base, ext = os.path.splitext(name)
        other = os.path.join(folder, "%s_%s%s" % (
            base, datetime.datetime.now().strftime("%Y%m%d-%H%M%S"), ext))
        print("%s cannot be written (open in another program?): writing %s instead" % (
            path, other), file=sys.stderr, flush=True)
        return open(other, "w", encoding="utf-8", **kwargs)


def write_results(args, results, tolerance, elapsed, total=None, partial=False):
    """results_TAG.csv and summary_TAG.md with the recordings in results; partial while
    the run goes on (total recordings in all)"""
    with _write_lock:
        _write_results(args, results, tolerance, elapsed, total or len(results), partial)


_write_lock = threading.Lock()


def _write_results(args, results, tolerance, elapsed, total, partial):
    fields = ["recording", "status", "bph", "lift_angle"]
    digits = {"rate": 1, "amp": 0, "be": 2}
    for key in METRICS:
        fields.append(key)
        for ref, _ in REFERENCES:
            fields += ["%s_%s" % (ref, key), "diff_%s_%s" % (ref, key)]
    fields += ["signal", "analysis_s", "speed", "wall_s", "exit", "error", "url"]
    dig = {"signal": 0, "analysis_s": 1, "speed": 1, "wall_s": 1}
    for key in METRICS:
        dig[key] = digits[key]
        for ref, _ in REFERENCES:
            dig["%s_%s" % (ref, key)] = max(digits[key], 2) if key != "amp" else 0
            dig["diff_%s_%s" % (ref, key)] = max(digits[key], 2) if key != "amp" else 0
    f = open_output(args.out, "results_%s.csv" % args.tag, partial=partial, newline="")
    if f:
        with f:
            w = csv.writer(f)
            w.writerow(fields)
            for r in results:
                w.writerow([fmt(r.get(k), dig[k]) if k in dig else r.get(k, "") for k in fields])

    f = open_output(args.out, "summary_%s.md" % args.tag, partial=partial)
    if not f:
        return
    with f:
        f.write("# tg-expert-cli corpus regression\n\n")
        count = {s: sum(r["status"] == s for r in results) for s in STATUSES}
        if partial:
            f.write("**Running: %d of %d recordings done, %.0f s so far.**\n\n" % (
                len(results), total, elapsed))
        f.write("- Result: %d pass, %d fail with a suspect reference, %d fail, %d error\n" % (
            count["PASS"], count[REF_FAIL], count["FAIL"], count["ERROR"]))
        f.write("- Date: %s\n" % datetime.datetime.now().strftime("%Y-%m-%d %H:%M"))
        f.write("- Program: %s (`%s`)\n" % (args.cli_version, args.cli))
        f.write("- Table: `%s`\n" % args.csv)
        f.write("- Settings: settling 0, cal 0, the rest from tg-expert.ini\n")
        f.write("- Tolerances: rate ±%g s/d, amplitude ±%g°, beat error ±%g ms; a metric "
                "fails when it is outside them for both tg and timegrapher\n" % (
                    tolerance["rate"], tolerance["amp"], tolerance["be"]))
        f.write("- %d recordings in %.0f s, %d job%s\n\n" % (
            len(results), elapsed, args.jobs, "" if args.jobs == 1 else "s"))
        f.write("| Recording | Status | Rate (s/d) | tg | timegrapher | Amp (°) | tg | "
                "timegrapher | BE (ms) | tg | timegrapher | Signal | Speed |\n")
        f.write("|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|\n")
        for r in results:
            cells = []
            for key in METRICS:
                d = 2 if key != "amp" else 0
                cells.append(fmt(r.get(key), digits[key]))
                for ref, _ in REFERENCES:
                    v = r.get("%s_%s" % (ref, key))
                    diff = r.get("diff_%s_%s" % (ref, key))
                    cells.append("" if v is None else fmt(v, d) +
                                 ("" if diff is None else " (%+.*f)" % (d, diff)))
            f.write("| `%s` | %s | %s | %s | %s |\n" % (
                r["recording"], r["status"] + (" (" + r["error"] + ")" if r["error"] else ""),
                " | ".join(cells),
                fmt(r.get("signal"), 0) + ("%" if r.get("signal") is not None else ""),
                fmt(r.get("speed"), 1) + ("x" if r.get("speed") is not None else "")))


if __name__ == "__main__":
    sys.exit(main())
