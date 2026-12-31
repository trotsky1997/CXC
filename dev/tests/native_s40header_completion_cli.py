#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check identical-context completion without granting reuse to bounded semantic samples."""
import argparse
import json
from pathlib import Path

from native_s40_check import NativeCheck, require


FLAG = "--native-analysis-completion"


def completed(path, eligible=True):
    data = json.loads(path.read_bytes())
    report = data.pop("observation")
    require(data == {"schema": "cxc.native-analysis-completion.v1", "scope": "identical-context-only",
                     "complete": True, "eligible": eligible}, data)
    require(report["schema"] == "cxc.native-analysis.v1" and report["reusable"] is False, path)
    dep = report["dependencies"]
    require(dep["complete"] and dep["cacheable"] is False and report["diagnostics"]["complete"], path)
    return report


def exercise(check):
    d = check.work
    (d / "first.hpp").write_text("struct Item { int x; };\nconstexpr int v = 42;\n")
    sources = []
    for i in range(2):
        source = d / f"row{i}.cpp"
        source.write_text('#include "first.hpp"\n' + f'int get{i}() {{return v + {i};}}\n')
        sources.append(source)
    base = [*check.base, "-fsyntax-only"]
    out = d / "batch"
    check.run("batch", [*base, FLAG, "--native-header-batch=" + str(out), *sources])
    require(json.loads((out / "batch.json").read_bytes())["continuations"] == 2, out)
    for i, src in enumerate(sources):
        fresh = d / f"independent{i}.json"
        args = [*base, "--native-analysis-facts=" + str(fresh), src]
        check.run(f"v1-{i}", args)
        reference = json.loads(fresh.read_bytes())
        fresh.unlink()
        check.run(f"single-{i}", [*args, FLAG])
        require(reference == completed(fresh) == completed(out / f"{i}.analysis.json"), src)
    volatile = d / "volatile.cpp"
    volatile.write_text("const char *when = __TIME__;\n")
    report = d / "volatile.json"
    check.run("time", [*base, FLAG, "--native-analysis-facts=" + str(report), volatile])
    require(completed(report, False)["dependencies"]["volatileTime"] is True, report)
    bad = d / "bad.cpp"
    bad.write_text("int f() {return not_declared;}\n")
    invalid = d / "invalid.json"
    record = "--native-analysis-facts=" + str(invalid)
    for name, extra in [
            ("syntax", ["-fsyntax-only", record, bad]),
            ("object", ["-c", "-o", d / "bad.o", sources[0]]),
            ("missing", ["-fsyntax-only", sources[0]]),
            ("duplicate", ["-fsyntax-only", record, FLAG, sources[0]]),
            ("dialect", ["-fsyntax-only", record, "-std=c++23", sources[0]]),
            ("trace", ["-fsyntax-only", record, "--native-include-trace=" + str(d / "trace"), sources[0]])]:
        check.run(name, [*check.base, FLAG, *extra], expected=1)
        require(not any(p.exists() for p in (invalid, d / "bad.o", d / "trace")), name)
    print("S40HEADER_COMPLETION_PASS")


if __name__ == "__main__":
    cli = argparse.ArgumentParser()
    cli.add_argument("--compiler", required=True, type=Path)
    cli.add_argument("--directory", required=True, type=Path)
    args = cli.parse_args()
    exercise(NativeCheck(args.compiler, args.directory, edition=29))
