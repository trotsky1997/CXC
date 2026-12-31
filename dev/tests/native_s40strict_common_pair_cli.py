#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Require an exact two-type pack, bool guard, and unevaluated conditional."""

import argparse
import json
from pathlib import Path

from native_s40_check import NativeCheck, require


PAIR = """#include <cx/type_traits_core.hpp>
namespace project {
using cx::rt::bool_constant;
template<class U> struct number : bool_constant<__is_integral(U)> {};
template<class... Ts> struct promote {static_assert(sizeof...(Ts)==2,"pair");};
namespace internals {
template<class A,class B,bool Enabled> struct select {static_assert(number<A>::value&&number<B>::value,"numbers");};
template<class A,class B> struct select<A,B,true> {using chosen=decltype(false ? A{} : B{});};
}
template<class X,class Y> struct promote<X,Y> :
    internals::select<__decay(X),__decay(Y),number<__decay(X)>::value&&number<__decay(Y)>::value> {};
}
"""
MAIN = "int main(){return 42;}\n"


def refusals():
    for label, old, new in (
        ("wrong-count", "sizeof...(Ts)==2", "sizeof...(Ts)==3"),
        ("extra-data", "struct promote {", "struct promote { int field;"),
        ("narrow-proof", "__is_integral(U)", "__is_enum(U)"),
        ("inverted-selection", "select<A,B,true>", "select<A,B,false>"),
        ("wrong-position", "number<B>::value", "number<A>::value"),
        ("false-guard", "number<A>::value&&number<B>", "number<A>::value||number<B>"),
        ("reversed-choice", "A{} : B{}", "B{} : A{}"),
        ("missing-value", "A{} : B{}", "A{} : B{0}"),
        ("wrong-decay", "__decay(X),__decay(Y),", "__decay(X),__decay(X),"),
        ("unguarded-second", "number<__decay(Y)>::value", "true"),
        ("different-second", "number<__decay(Y)>::value", "number<__decay(X)>::value"),
        ("explicit-concrete", "number<__decay(Y)>::value", "number<int>::value"),
    ):
        require(PAIR.count(old) == 1, label)
        yield label, PAIR.replace(old, new) + MAIN
    yield "no-partial", PAIR[:PAIR.index("template<class X")] + "}\n" + MAIN
    yield "concrete", PAIR + "using Value=project::promote<int,unsigned>::chosen;\n" + MAIN
    yield "explicit", PAIR + "template struct project::promote<int,unsigned>;\n" + MAIN


def run(check):
    for label, source in [("pair", PAIR + MAIN), *refusals()]:
        path = check.work / (label + ".cpp")
        path.write_text(source)
        ordinary = check.compile_source(path, label + "-ordinary", course_object=True)
        obj = path.with_suffix(".obj")
        report = path.with_suffix(".safety.jsonl")
        bad = label != "pair"
        check.run(label, [*check.base, "--strict", f"--safety-report={report}", "-c", path, "-o", obj],
                  expected=int(bad))
        rows = [json.loads(line) for line in report.read_text().splitlines()]
        summary, = (r for r in rows if r["kind"] == "summary")
        if bad:
            issues = [r for r in rows if r.get("code") == "CXN0001" and r.get("unsupported")]
            require(issues and not summary["accepted"] and not obj.exists(), (label, rows))
            continue
        require(summary["accepted"] and summary["objectBytes"] == obj.stat().st_size and
                all(summary["validated" + k] for k in ("LowIR", "ABI", "Machine", "Object")) and
                all(summary[k] == 1 for k in ("sourceFunctionsChecked", "functions", "machineFunctions",
                                              "abiFunctions")) and summary["lookupIdentityChecks"] >= 5, summary)
        check.link_and_run("ordinary", [ordinary])
        check.link_and_run("strict", [obj])


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--cxc", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    run(check)
    print("Strict dependent pair selection, declarations and controls PASS")


if __name__ == "__main__":
    main()
