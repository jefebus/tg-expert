#!/usr/bin/env python3
"""Line coverage per component against the minimums of the quality plan.

Reads the JSON summary of gcovr (tools/coverage.sh writes it as
build-cov/coverage/summary.json), adds the lines of the files of each
component (core, render, ui, cli, as in tools/metrics.py) and compares the
percentage with "min_coverage" in tools/quality/thresholds.json.

Usage:
  python tools/coverage_check.py [SUMMARY.json] [--thresholds FILE] [--update]

Exit status 1 if a component is below its minimum. A component without a
minimum is only reported. --update raises the minimums to the whole
percentage now measured; it never lowers one (a minimum can only go up).
"""

import argparse
import json
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from metrics import component  # noqa: E402

ORDER = ("core", "render", "ui", "cli")


def measure(summary_path):
    """{component: [covered lines, total lines]} from a gcovr json summary."""
    with open(summary_path, encoding="utf-8") as f:
        data = json.load(f)
    result = {}
    for entry in data.get("files", []):
        name = entry["filename"].replace("\\", "/")
        if not name.startswith("src/") or not name.endswith(".c"):
            continue
        covered, total = result.setdefault(component(name), [0, 0])
        result[component(name)] = [covered + entry.get("line_covered", 0),
                                   total + entry.get("line_total", 0)]
    return result


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("summary", nargs="?", default="build-cov/coverage/summary.json")
    ap.add_argument("--thresholds",
                    default=os.path.join(here, "quality", "thresholds.json"))
    ap.add_argument("--update", action="store_true")
    args = ap.parse_args()

    measured = measure(args.summary)
    with open(args.thresholds, encoding="utf-8") as f:
        thresholds = json.load(f)
    minimums = thresholds.get("min_coverage", {})

    failed = []
    print("| component | lines | covered | coverage | minimum |")
    print("|---|---|---|---|---|")
    for name in [c for c in ORDER if c in measured] + \
            sorted(c for c in measured if c not in ORDER):
        covered, total = measured[name]
        pct = 100.0 * covered / total if total else 0.0
        minimum = minimums.get(name)
        mark = ""
        if minimum is not None and pct < minimum:
            mark = " **BELOW**"
            failed.append(name)
        print("| %s | %d | %d | %.1f %% | %s%s |" % (
            name, total, covered, pct,
            "-" if minimum is None else "%g %%" % minimum, mark))
        if args.update and total:
            minimums[name] = max(minimum or 0, math.floor(pct))

    if args.update:
        thresholds["min_coverage"] = minimums
        with open(args.thresholds, "w", encoding="utf-8", newline="\n") as f:
            json.dump(thresholds, f, indent=2)
            f.write("\n")
        print("minimums written to %s" % args.thresholds, file=sys.stderr)
    if failed:
        print("coverage below the minimum: " + ", ".join(failed), file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
