#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Compare portable CXC decisions with an independent exact-integer oracle."""
import argparse
import concurrent.futures as cf
import itertools
import json
from pathlib import Path
import subprocess
import tempfile

LO = -(2**31)
HI = 2**31 - 1
INTERVALS = [(LO, LO), (LO, -1), (-46341, 46341), (-46340, 46340),
             (-1, -1), (-1, 1), (0, 0), (0, 9), (0, 31), (1, 1), (1, 32),
             (10, 100000), (HI, HI), (LO, HI)]


def allowed(symbol, a, b):
    if symbol in ("/", "%"):
        return not (b[0] <= 0 <= b[1] or a[0] == LO and b[0] <= -1 <= b[1])
    if symbol in ("<<", ">>"):
        # C++23 and later allow any value in the left operand.
        return 0 <= b[0] and b[1] < 32
    if symbol == "[]":
        return 0 <= b[0] and b[1] < 10
    # A bilinear form on an integer rectangle has both extrema at corners.
    def calc(x, y):
        return {"+": x+y, "-": x-y, "*": x*y}[symbol]
    return all(LO <= calc(x, y) <= HI for x, y in itertools.product(a, b))


def spelling(n):
    return "(-2147483647-1)" if n == LO else str(n)


def guard(v, pair, invert):
    lo, hi = map(spelling, pair)
    if invert:
        return f"{v} < {lo} || {v} > {hi}"
    return f"{lo} <= {v} && {hi} >= {v}"


def cases():
    for symbol in ("+", "-", "*", "/", "%", "<<", ">>", "[]"):
        category = ("bounds" if symbol == "[]" else "shift" if symbol in ("<<", ">>")
                    else "division" if symbol in ("/", "%") else "arithmetic")
        code = dict(bounds="CX3003", shift="CX3007", division="CX3005", arithmetic="CX3008")[category]
        for i, j in itertools.product(range(len(INTERVALS)), repeat=2):
            if symbol in ("<<", ">>", "[]") and i:
                continue
            a, b = INTERVALS[i], INTERVALS[j]
            invert = (i+j) % 2 == 0
            gs = [guard("y", b, invert)]
            if symbol != "[]":
                gs.insert(0, guard("x", a, invert))
            pre = (" || " if invert else " && ").join(gs)
            statement = "int a[10]={};\nreturn a[y];" if symbol == "[]" else f"return x {symbol} y;"
            body = (f"if ({pre}) return 0;\n{statement}" if invert else
                    f"if ({pre}) {{\n{statement}\n}}\nreturn 0;")
            text = f"int compute(int x,int y){{\n{body}\n}}\n"
            yield (symbol, a, b, text, category, code, allowed(symbol, a, b))


def run(job, folder, cxc, dialect):
    n, (symbol, a, b, text, category, code, good) = job
    directory = folder / str(n)
    directory.mkdir()
    (directory / "input.cpp").write_text(text)
    invocation = [cxc, "-std=c++"+str(dialect), "--strict", "--portable",
                  "-fsyntax-only", "-fcx-safety-report=checks.jsonl", "input.cpp"]
    result = subprocess.run(invocation, cwd=directory, capture_output=True, timeout=75)
    report = directory / "checks.jsonl"
    items = [json.loads(line) for line in report.read_bytes().splitlines()] if report.exists() else []
    diag = [i.get("code") for i in items if i.get("kind") == "diagnostic"]
    totals = items[-1].get("portableChecks", {}) if items else {}
    expected = (0, 1) if good else (1, 0)
    ok = ((result.returncode, totals.get(category)) == expected
          and (not diag if good else code in diag)
          and b"internal compiler error" not in result.stderr.lower())
    if not ok:
        return dict(operator=symbol, x=a, y=b, want=good, source=text,
                    status=result.returncode, codes=diag, counters=totals,
                    diagnostics=result.stderr.decode(errors="replace")[:800])


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cxc", type=Path, required=True)
    p.add_argument("--cpp", type=int, choices=[23,26,29], default=29)
    p.add_argument("--jobs", type=int, default=4)
    p.add_argument("--json", type=Path, required=True)
    args = p.parse_args()
    cxc = args.cxc.resolve(strict=True)
    work = args.json.resolve().parent
    work.mkdir(exist_ok=True, parents=True)
    rows = list(cases())
    failures = []
    with tempfile.TemporaryDirectory(dir=work, prefix="CXC integer ") as tmp:
        with cf.ThreadPoolExecutor(max_workers=args.jobs) as pool:
            for bad in pool.map(lambda pair: run(pair,Path(tmp),cxc,args.cpp), enumerate(rows)):
                if bad:
                    failures.append(bad)
    passed = len(rows)-len(failures)
    result = dict(schema="cxc.portable.oracle.v1", dialect=args.cpp, total=len(rows), passed=passed,
                  expectedAccept=sum(row[-1] for row in rows), failures=failures)
    args.json.write_text(json.dumps(result, indent=2)+"\n")
    print(f"{passed} / {len(rows)} integer cases")
    if failures:
        print(json.dumps(failures[0]))
        raise SystemExit(1)


if __name__ == "__main__":
    main()
