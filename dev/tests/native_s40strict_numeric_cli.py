#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Explicit arithmetic traits, demanded integer methods and storage controls."""
import argparse
import hashlib
import json
from pathlib import Path

from native_s40_check import ROOT, NativeCheck, require


FAMILY = """namespace n {
template<class T> class Rank;
template<> class Rank<int> {
public:
    static constexpr bool exact=true;
    static constexpr int width=31;
    static constexpr int bound() noexcept {return static_cast<int>(42);}
    static constexpr int other() noexcept {return bound();}
};
}
"""
SDK = "#include <limits>\n"
MAIN = "int main(){return 42;}\n"


def run(check, label, text, exit_code=None, calls=0):
    path = check.work / (label + ".cpp")
    path.write_text(text)
    obj = path.with_suffix(".o")
    safety = path.with_suffix(".jsonl")
    deps = path.with_suffix(".dependencies.json")
    negative = exit_code is None
    if negative:
        check.compile_source(path, label + "-ordinary", course_object=True)
    check.run(label, [*check.base, "--strict", f"--safety-report={safety}",
                      f"--dependency-facts={deps}", "-c", path, "-o", obj], expected=int(negative))
    rows = [json.loads(s) for s in safety.read_bytes().splitlines()]
    summary = rows[-1]
    require(summary["kind"] == "summary" and summary["accepted"] is not negative, label)
    if negative:
        require(not obj.exists() and any(r.get("code") == "CXN0001" and r.get("unsupported")
                                         for r in rows), label)
        return
    require(all(summary["validated" + k] for k in ("LowIR", "ABI", "Machine", "Object")) and
            summary["objectBytes"] == obj.stat().st_size, label)
    expected = (15, 222, 60) if text.startswith(SDK) else (1, 2, 2)
    require(tuple(summary["numericTrait" + k] for k in ("Classes", "Values", "Functions")) == expected, label)
    require(summary["staticMemberBodyChecks"] == summary["staticMemberRuntimeCalls"] ==
            summary["staticMemberLowirCalls"] == summary["staticMemberAbiChecks"] == calls, label)
    require(summary["functions"] == summary["machineFunctions"] == 1 + calls, label)
    facts = json.loads(deps.read_text())
    if text.startswith(SDK):
        original = ROOT / "sdk/runtime/include/cx/native_numeric_limits.hpp"
        actual, = [i for i in facts["inputs"] if Path(i["path"]).name == original.name]
        require(Path(actual["path"]).resolve().is_relative_to(check.sysroot) and
                actual["sha256"] == hashlib.sha256(original.read_bytes()).hexdigest(), label)
    check.link_and_run(label, [obj], expected=exit_code)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cxc", type=Path, required=True)
    p.add_argument("--directory", type=Path, required=True)
    p.add_argument("--runner", type=Path)
    args = p.parse_args()
    check = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    run(check, "header", SDK + MAIN, 42)
    for name, value, rc, calls in (("digits", "digits", 31, 0), ("max", "max()", 255, 1),
                                   ("min", "min()", 0, 1), ("lowest", "lowest()", 0, 2)):
        run(check, name, SDK + "int main(){return std::numeric_limits<int>::" + value + ";}\n", rc, calls)
    run(check, "renamed", FAMILY + "int main(){return n::Rank<int>::other();}\n", 42, 2)
    for label, old, replacement in (
            ("noexcept", "bound() noexcept", "bound()"),
            ("default", "class T", "class T=int"),
            ("extra-data", "public:", "public: int field;"),
            ("wrong-return", "int bound", "unsigned bound"),
            ("ordinary-member", "static constexpr bool", "static const bool"),
            ("state", "return bound();", "int x=0; return bound()+x;"),
            ("side-expression", "return bound();", "return bound()+1;"),
            ("wrong-value", "width=31", "width=2*16"),
            ("storage", "int width", "volatile int width")):
        require(FAMILY.count(old) == 1, label)
        run(check, label, FAMILY.replace(old, replacement) + MAIN)
    run(check, "address", SDK + "int main(){auto p=&std::numeric_limits<int>::digits;return *p;}")
    run(check, "unproved-float", SDK + "int main(){return std::numeric_limits<float>::max();}")
    run(check, "non-scalar", "struct S{};\n" + FAMILY.replace("Rank<int>", "Rank<S>") + MAIN)
    print("Strict numeric traits, 6 linked executions and 12 source controls passed")


if __name__ == "__main__":
    main()
