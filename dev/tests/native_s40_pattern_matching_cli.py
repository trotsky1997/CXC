#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Run C++29 integral value patterns with ordinary lookup and exception cleanup."""
import argparse
import json
from pathlib import Path

from native_s40_check import NativeCheck, require


PROGRAM = r"""
int match(int value) { return value; }
enum class State { first, alias = first, next };
constexpr int choose(State s) {
    return match (s) { case State::first => 42; case _ => 0; };
}
template<int Key> constexpr int selected(int i) {
    return match (i) { case Key + 1 => 42; case _ => 7; };
}
static_assert(choose(State::alias) == 42 && choose(State::next) == 0);
static_assert(selected<4>(5) == 42 && selected<6>(5) == 7);
static_assert(match (8) { case 2 * 4 => 42; case _ => 0; } == 42);
int caught(int x) {
    try {
        return match (x) { case 1 => throw 11; case 2 => 42; case _ => throw 19; };
    } catch (int n) { return n; }
}
int main() {
    int x = 0;
    int y = match (x++) { case 0 => ++x; case _ => --x; };
    if (x != 2 || y != 2 || match(x) != 2) return 1;
    int sum = 0;
    for (int i = 0; i < 3; ++i) {
        const int offset = i;
        auto f = [&]() {
            return match (i) {
                case 1 => offset + 4;
                case _ => match (offset) { case 0 => 6; case _ => offset + 6; };
            };
        };
        sum += f();
    }
    if (sum != 19) return 2;
    if (caught(1) != 11 || caught(2) != 42 || caught(3) != 19) return 3;
    return choose(State::first);
}
"""

INVALID = {
    "duplicate": "case 1 => 0; case 2-1 => 2; case _ => 3;",
    "dynamic": "case x => 1; case _ => 3;",
    "mixed": "case 0 => 1; case _ => 3.5;",
    "wildcard_first": "case _ => 0; case 1 => 2;",
    "no_wildcard": "case 0 => 1;",
    "bad_arrow": "case 0 -> 1; case _ => 2;",
    "no_terminator": "case 0 => 1 case _ => 2;",
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    c = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    source = c.work / "values.cpp"
    source.write_text(PROGRAM)
    for opt in (0, 2):
        name = "values_o" + str(opt)
        obj = c.compile_source(source, name, flags=(f"-O{opt}", "-fpattern-matching"), course_object=opt == 0)
        c.link_and_run(name, [obj])
    for name, arms in INVALID.items():
        bad = c.work / f"{name}.cpp"
        obj = bad.with_suffix(".o")
        bad.write_text("int f(int x) { return match (x) { " + arms + " }; }\n")
        report = bad.with_suffix(".diag.json")
        c.run(name, [*c.base, "-fpattern-matching", f"--diagnostic-facts={report}",
                     "-c", bad, "-o", obj], expected=1)
        facts = json.loads(report.read_text())
        require(facts["complete"] and not facts["accepted"] and not obj.exists() and
                facts["diagnosticCount"] and facts["source"] == str(bad), name)
        first = facts["diagnostics"][0]
        semantic = {"duplicate": "duplicate case value", "dynamic": "constant expression",
                    "mixed": "different return types"}
        require(first["stage"] == ("semantic" if name in semantic else "parse") and
                semantic.get(name, "syntax error") in first["message"], first)
        print(name, first["stage"], first["message"])
    old = [arg.replace("c++29", "c++23") for arg in c.base]
    stale = c.work / "wrong.o"
    result = c.run("wrong-dialect", [*old, "-fpattern-matching", "-c", source, "-o", stale], expected=2)
    require(b"requires C++29" in result.stderr and not stale.exists(), "unexpected dialect selection")
    print("NATIVE_S40_VALUE_PATTERNS_PASS")


if __name__ == "__main__":
    main()
