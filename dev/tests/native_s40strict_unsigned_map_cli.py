#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Require exact integer ranks, all cv propagation rows and an inert type-only wrapper."""

import argparse
import json
from pathlib import Path

from native_s40_check import NativeCheck, require


MAP = """namespace table {
template<class T> struct map;
template<> struct map<char> { using u=unsigned char; };
template<> struct map<signed char> { using u=unsigned char; };
template<> struct map<unsigned char> { using u=unsigned char; };
template<> struct map<short> { using u=unsigned short; };
template<> struct map<unsigned short> { using u=unsigned short; };
template<> struct map<int> { using u=unsigned int; };
template<> struct map<unsigned int> { using u=unsigned int; };
template<> struct map<long> { using u=unsigned long; };
template<> struct map<unsigned long> { using u=unsigned long; };
template<> struct map<long long> { using u=unsigned long long; };
template<> struct map<unsigned long long> { using u=unsigned long long; };
template<class T> struct map<const T> { using u=const typename map<T>::u; };
template<class T> struct map<volatile T> { using u=volatile typename map<T>::u; };
template<class T> struct map<const volatile T> { using u=const volatile typename map<T>::u; };
}
template<class T> struct us : table::map<T> {};
template<class T> using us_t=typename us<T>::u;
"""
MAIN = "int main(){return 42;}\n"
# The concrete row has already been proved, including the original rank.
# Its direct scalar alias still has to pass the normal initialization checks.
POSITIVE = """using Value=table::map<int>::u;
int main(){Value n=42u;if(n==42u)return 42;return 0;}
"""


def refusals():
    for label, old, new in (
        ("wrong-sign", "map<int> { using u=unsigned int;", "map<int> { using u=int;"),
        ("wrong-rank", "map<long long> { using u=unsigned long long;", "map<long long> { using u=unsigned long;"),
        ("wrong-identity", "map<unsigned int> { using u=unsigned int;", "map<unsigned int> { using u=unsigned short;"),
        ("extra-guard", "map<char> {", "map<char> { static_assert(true);"),
        ("hidden-field", "map<int> {", "map<int> { int field;"),
        ("omit-char", "template<> struct map<char> { using u=unsigned char; };", ""),
        ("omit-cv", "template<class T> struct map<volatile T> { using u=volatile typename map<T>::u; };", ""),
        ("drop-cv", "u=const volatile typename", "u=const typename"),
        ("wrong-cv", "u=const typename", "u=volatile typename"),
        ("fixed-type", "u=const typename map<T>", "u=const typename map<int>"),
        ("add-row", "template<class T> struct map;", "template<class T> struct map; template<> struct map<bool>{using u=unsigned int;};"),
        ("different-member", "map<int> { using u", "map<int> { using other"),
        ("extra-indirection", "table::map<T>", "table::map<T*>"),
        ("private-base", "table::map<T>", "private table::map<T>"),
        ("alias-projection", "typename us<T>::u", "typename us<T*>::u"),
    ):
        require(MAP.count(old) == 1, label)
        yield label, MAP.replace(old, new) + MAIN
    yield "no-wrapper", MAP[:MAP.index("template<class T> struct us")] + MAIN
    yield "concrete", MAP + "using Value=us_t<int>;\n" + MAIN
    yield "concrete-cv", MAP + "using Value=us_t<const int>;\n" + MAIN
    yield "object", MAP + "int main(){table::map<unsigned> item;return 42;}\n"


def run(check):
    for label, source in [("mapping", MAP + POSITIVE), *refusals()]:
        path = check.work / (label + ".cpp")
        path.write_text(source)
        ordinary = check.compile_source(path, label + "-ordinary", course_object=True)
        obj = path.with_suffix(".obj")
        report = path.with_suffix(".safety.jsonl")
        bad = label != "mapping"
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
                                              "abiFunctions")) and summary["lookupIdentityChecks"] >= 16, summary)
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
    print("Strict finite signed/unsigned mapping, declarations and controls PASS")


if __name__ == "__main__":
    main()
