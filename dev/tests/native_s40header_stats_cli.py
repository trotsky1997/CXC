#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check per-action phase nesting and verify that instrumentation preserves actual output."""
import argparse
import json
from pathlib import Path

from native_s40_check import NativeCheck, require


PREFIX = "cppgm header stats v1 "
PHASES = ("action", "parse", "preprocess", "lookup", "read", "pinned",
          "semantic", "template", "lower")


def counters(stderr, analysis):
    lines = [line[len(PREFIX):] for line in stderr.splitlines() if line.startswith(PREFIX)]
    require(len(lines) == 1, stderr[-800:])
    pairs = [token.split("=", 1) for token in lines[0].split()]
    fields = {key: int(value) for key, value in pairs}
    required = {phase + suffix for phase in PHASES for suffix in ("_calls", "_ns")}
    require(len(pairs) == len(fields) and set(fields) == required | {"valid", "analysis"}, fields)
    require(fields["valid"] == 1 and fields["analysis"] == int(analysis), fields)
    require(all(v >= 0 for v in fields.values()), fields)
    for name in ("parse", "semantic", "action"):
        require(fields[name + "_calls"] == 1, name)
    require(fields["lower_calls"] == int(not analysis), fields)
    for name in ("lookup", "read", "pinned", "preprocess", "template"):
        require(fields[name + "_calls"] > 0, name)
    require(fields["parse_ns"] >= fields["preprocess_ns"], fields)
    require(fields["semantic_ns"] >= fields["template_ns"], fields)
    require(fields["action_ns"] >= sum(fields[n + "_ns"] for n in ("parse", "semantic", "lower")), fields)
    if analysis:
        require(fields["lower_ns"] == 0, fields)
    return fields


def exercise(check):
    d = check.work
    header, source = d/"number.hpp", d/"action.cpp"
    header.write_text("#pragma once\n#include <cstdint>\ntemplate<int N> struct Value { static constexpr int n=N; };\n")
    source.write_text('#include "number.hpp"\n#include "number.hpp"\nint main(){return Value<42>::n;}\n')
    plain = check.compile_source(source, "plain", external_inputs=[header])
    timed = check.compile_source(source, "observed", flags=["--stats-header"], external_inputs=[header])
    require(plain.read_bytes() == timed.read_bytes(), "profile changed the linked input")
    require(PREFIX not in json.loads((d/"plain.json").read_text())["stderr"], "unexpected statistics")
    compiled = counters(json.loads((d/"observed.json").read_text())["stderr"], False)
    untimed = json.loads((d/"plain.deps.json").read_text())
    deps = json.loads((d/"observed.deps.json").read_text())
    require(dict(untimed, object=str(timed)) == deps, "different dependencies")
    require(compiled["lookup_calls"] == deps["probeAttempts"], "different search attempts")
    check.link_and_run("result", [timed])
    report = d/"observations.json"
    args = [*check.base, "-fsyntax-only", "--native-analysis-facts="+str(report), source]
    check.run("syntax", args)
    expected = report.read_bytes()
    result = check.run("syntax-timed", [*args, "--stats-header"])
    analyzed = counters(result.stderr.decode(), True)
    require(expected == report.read_bytes(), "profile changed analysis observations")
    for key in ("lookup_calls", "preprocess_calls", "template_calls"):
        require(analyzed[key] == compiled[key], key)
    check.run("reject-strict", [*check.base, "--strict", "--stats-header", "-fsyntax-only", source], expected=1)
    check.run("reject-mixed", [*args, "--stats-header", "-c", "-o", d/"bad.o"], expected=1)
    require(not (d/"bad.o").exists() and report.read_bytes() == expected, "rejected action published output")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    opt = parser.parse_args()
    exercise(NativeCheck(opt.compiler, opt.directory, opt.runner, edition=29))
    print("header timing and observation equivalence verified")
