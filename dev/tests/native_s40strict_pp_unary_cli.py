#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""An actual preprocessor predicate, with and without an emitted definition."""
import argparse
import hashlib
import json
from pathlib import Path

from native_s40_check import ROOT, NativeCheck, require

HEADER = "preprocess/expr/pp_arithmetic.h"
INCLUDE = f'#include "{HEADER}"\n'
MAIN = "int main(){return 42;}\n"
ENUM = "enum class Op:unsigned char { A, B, C }; "


def check(c, label, text, emitted=None):
    src = c.work / (label + ".cpp")
    obj = src.with_suffix(".o")
    proof = src.with_suffix(".jsonl")
    deps = src.with_suffix(".deps.json")
    src.write_text(text)
    if emitted is None:
        c.compile_source(src, label + "-ordinary", course_object=True)
    c.run(label, [*c.base, "--strict", f"--safety-report={proof}", f"--dependency-facts={deps}",
                  "-c", src, "-o", obj], expected=int(emitted is None))
    rows = [json.loads(x) for x in proof.read_bytes().splitlines()]
    s = rows[-1]
    require(s["kind"] == "summary" and s["accepted"] is (emitted is not None), label)
    if emitted is None:
        require(not obj.exists() and any(x.get("code") == "CXN0001" and x.get("unsupported") for x in rows), label)
        return
    require(all(s["validated" + field] for field in ("LowIR", "Machine", "ABI", "Object")), label)
    require(s["objectBytes"] == obj.stat().st_size and s["sourceFunctionsChecked"] == 2, label)
    require(s["functions"] == s["initializedFunctions"] == s["machineFunctions"] == s["abiFunctions"] == 1 + emitted, label)
    require(s["enumParameterChecks"] == s["enumComparisonChecks"] == 1 and s["constantOnlyFunctions"] == 0, label)
    require(s["enumAbiParameterChecks"] == s["enumLowirComparisons"] == s["enumArgumentChecks"] == emitted, label)
    require(s["unusedInlineEnumFunctions"] == 1 - emitted, label)
    source = ROOT / "dev/src" / HEADER
    recorded, = [i for i in json.loads(deps.read_bytes())["inputs"] if Path(i["path"]).resolve() == source.resolve()]
    require(recorded["sha256"] == hashlib.sha256(source.read_bytes()).hexdigest(), label)
    c.link_and_run(label, [obj], expected=42)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cxc", type=Path, required=True)
    p.add_argument("--directory", type=Path, required=True)
    p.add_argument("--runner", type=Path)
    args = p.parse_args()
    c = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    c.base += ["-nostdinc", "-nostdinc++"]
    check(c, "undemanded", INCLUDE + MAIN, 0)
    for name, yes in (("Plus", True), ("Complement", True), ("Multiply", False), ("LogicalOr", False)):
        a, b = (42, 1) if yes else (1, 42)
        check(c, name, INCLUDE + "int main(){return IsPPUnaryOperator(PPOperator::" + name +
              f")?{a}:{b};}}\n", 1)
    bad = {
        "signed": "enum class Op:signed char { A,B }; bool f(Op a){return a<=Op::B;}",
        "ordering": ENUM + "bool f(Op a){return a<Op::B;}",
        "reversed": ENUM + "bool f(Op a){return Op::B<=a;}",
        "reference": ENUM + "bool f(const Op& a){return a<=Op::B;}",
        "not-constant": ENUM + "bool f(Op a){return a<=a;}",
        "address": ENUM + "inline bool f(Op a){return a<=Op::B;} auto ptr=&f;",
        "no-elision": ENUM + "inline bool f(Op a){return a<Op::C;}",
        "nested": ENUM + "inline bool f(Op a){return a<=Op::B&&a!=Op::C;}",
        "unused-write": ENUM + "inline bool f(Op a){a=Op::B;return a<=Op::C;}",
        "wider": "enum class Op:unsigned { A,B }; inline bool f(Op a){return a<=Op::B;}",
    }
    for label, text in bad.items():
        check(c, label, text + MAIN)
    print("Strict enum predicate passed 5 links and executions, 10 ordinary-positive controls")


if __name__ == "__main__":
    main()
