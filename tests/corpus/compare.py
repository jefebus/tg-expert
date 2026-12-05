"""Compare two regression runs (results_TAG.csv) recording by recording.

    python tests/corpus/compare.py v0.13.0-aligned v0.13.0-smooth70

For each metric it prints how far each run is from the references (the
nearer of tg and timegrapher, as the PASS rule uses), the recordings whose
status changes, and the ones whose distance changes most.
"""
import csv
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOL = {"rate": 2.0, "amp": 10.0, "be": 0.2}


def load(tag):
    path = os.path.join(HERE, "results", "results_%s.csv" % tag)
    with open(path, encoding="utf-8") as f:
        return {r["recording"]: r for r in csv.DictReader(f)}


def num(v):
    try:
        return float(v)
    except (TypeError, ValueError):
        return None


def distance(r, key):
    """Distance to the nearer reference, in units of the tolerance (> 1 fails)"""
    diffs = [num(r.get("diff_%s_%s" % (ref, key))) for ref in ("tg", "timegrapher")]
    diffs = [abs(d) for d in diffs if d is not None]
    return min(diffs) / TOL[key] if diffs else None


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    a_tag, b_tag = sys.argv[1:]
    a, b = load(a_tag), load(b_tag)
    common = [k for k in a if k in b]
    print("%d recordings in both (%s: %d, %s: %d)\n" % (len(common), a_tag, len(a), b_tag, len(b)))

    for tag, runs in ((a_tag, a), (b_tag, b)):
        n = {s: sum(runs[k]["status"] == s for k in common)
             for s in ("PASS", "FAIL (ref)", "FAIL", "ERROR")}
        print("%-24s %3d pass %3d fail (ref) %3d fail %3d error" % (
            tag, n["PASS"], n["FAIL (ref)"], n["FAIL"], n["ERROR"]))

    print("\nMean distance to the nearer reference (1.0 = the tolerance), lower is better:")
    for key in TOL:
        da = [distance(a[k], key) for k in common]
        db = [distance(b[k], key) for k in common]
        pairs = [(x, y) for x, y in zip(da, db) if x is not None and y is not None]
        if not pairs:
            continue
        ma = sum(x for x, _ in pairs) / len(pairs)
        mb = sum(y for _, y in pairs) / len(pairs)
        better = sum(y < x - 1e-9 for x, y in pairs)
        worse = sum(y > x + 1e-9 for x, y in pairs)
        print("  %-5s %s %.2f   %s %.2f   better %d, worse %d of %d" % (
            key, a_tag, ma, b_tag, mb, better, worse, len(pairs)))

    print("\nStatus changes:")
    changed = [k for k in common if a[k]["status"] != b[k]["status"]]
    for k in changed or []:
        print("  %-62s %s -> %s  %s" % (k, a[k]["status"], b[k]["status"], b[k]["error"]))
    if not changed:
        print("  none")

    print("\nLargest changes of distance (+ = %s farther from the references):" % b_tag)
    moves = []
    for k in common:
        for key in TOL:
            x, y = distance(a[k], key), distance(b[k], key)
            if x is not None and y is not None:
                moves.append((y - x, k, key, a[k][key], b[k][key]))
    moves.sort(key=lambda m: -abs(m[0]))
    for d, k, key, va, vb in moves[:20]:
        print("  %+5.2f  %-5s %-58s %s -> %s" % (d, key, k, va, vb))


if __name__ == "__main__":
    main()
