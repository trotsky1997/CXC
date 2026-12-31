#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check unchanged production bodies, private constants and actual x64 callers.

These are focused slices. They are never counted as production translation units.
"""
import argparse
import hashlib
import json
import re
from pathlib import Path

from native_s40_check import ROOT, NativeCheck, require

BINARY = ROOT / "dev/src/sema/floating/binary128.cpp"
PP = ROOT / "dev/src/preprocess/expr/pp_arithmetic.cpp"
CALLER = r'''
#include "sema/floating/binary128.h"
#include "preprocess/expr/pp_arithmetic.h"
bool sign_bit(PPValue);
int main() {
    using namespace sema::binary128;
    const std::uint64_t sign = std::uint64_t(1) << 63;
    const std::uint64_t exponent = std::uint64_t(0x7fff) << 48;
    const Bits p{0,0}, n{0,sign}, tiny{1,0}, first{0,std::uint64_t(1)<<48};
    const Bits inf{0,exponent}, neg_inf{0,sign|exponent};
    const Bits quiet{0,exponent | (std::uint64_t(1)<<47)}, payload{1,exponent};
    if (!zero(p) || !zero(n) || zero(tiny) || negative(p) || !negative(n)) return 1;
    if (normal(p) || normal(tiny) || !normal(first) || !finite(tiny)) return 2;
    if (normal(inf) || finite(inf) || finite(neg_inf) || !negative(neg_inf)) return 3;
    if (nan(inf) || nan(n) || !nan(payload) || !nan(quiet) || finite(quiet)) return 4;
    Bits x = negate(payload);
    if (x.low != 1 || x.high != (sign | exponent) || !nan(x)) return 5;
    Bits y = negate(x);
    if (y.low != payload.low || y.high != payload.high || negative(y)) return 6;
    if (!sign_bit(PPValue{sign,false}) || sign_bit(PPValue{sign,true})) return 7;
    if (sign_bit(PPValue{sign-1,false}) || !sign_bit(PPValue{~0ul,false})) return 8;
    return 42;
}
'''


def strict(c, name, text, expected=()):
    src = c.work / (name + ".cpp")
    obj = src.with_suffix(".obj")
    facts = src.with_suffix(".jsonl")
    deps = src.with_suffix(".deps.json")
    src.write_text(text)
    if not expected:
        c.compile_source(src, name + "-ordinary", course_object=True)
    c.run(name, [*c.base, "--strict", f"--safety-report={facts}", f"--dependency-facts={deps}",
                 "-c", src, "-o", obj], expected=int(not expected))
    rows = [json.loads(x) for x in facts.read_bytes().splitlines()]
    s = rows[-1]
    require(s["kind"] == "summary" and s["accepted"] is bool(expected), name)
    if not expected:
        require(not obj.exists() and any(x.get("code") == "CXN0001" and x.get("unsupported") for x in rows), name)
        return
    require(s["objectBytes"] == obj.stat().st_size and s["pairPhysicalVerified"] is True, name)
    require(all(s["validated" + k] for k in ("LowIR", "Machine", "ABI", "Object")), name)
    require(s["privateMasksVerified"] == len(expected) and
            sorted(r["bits"] for r in s["privateMasks"]) == sorted(expected), name)
    counts = (6, 2, 1) if name == "binary" else (2, 1, 0)
    for layer in ("Source", "LowIR", "Machine"):
        fields = ("Functions", "Calls", "ResultFunctions" if layer == "Source" else "Returns")
        require(tuple(s["pair" + layer + k] for k in fields) == counts, name)
    header = (BINARY if name == "binary" else PP).with_suffix(".h")
    actual, = [i for i in json.loads(deps.read_bytes())["inputs"] if Path(i["path"]).resolve() == header]
    require(actual["sha256"] == hashlib.sha256(header.read_bytes()).hexdigest(), name)
    return obj


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cxc", type=Path, required=True)
    p.add_argument("--directory", type=Path, required=True)
    p.add_argument("--runner", type=Path)
    args = p.parse_args()
    c = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    c.base += ["-nostdinc", "-nostdinc++"]
    source = BINARY.read_text()
    masks = source[source.index("namespace {"):source.index("Decoded sum(")]
    functions = source[source.index("bool zero("):source.index("Bits infinity(")]
    require(re.findall(r"^(?:bool|Bits) (\w+)\(", functions, re.M) ==
            ["zero", "finite", "nan", "normal", "negative", "negate"], "binary128 inventory")
    binary = ('#include "sema/floating/binary128.h"\nnamespace sema {namespace binary128 {\n' +
              masks + "}\n" + functions + "}}\n")
    source = PP.read_text()
    pp = source[:source.index("// The absolute value")] + "}\nbool sign_bit(PPValue p){return IsNegative(p);}\n"
    (c.work / "origins.json").write_text(json.dumps({
        "completeUnit": False,
        "sha256": {str(x): hashlib.sha256(x.read_bytes()).hexdigest() for x in (BINARY, PP)}
    }, indent=2) + "\n")
    a = strict(c, "binary", binary, [1 << 63, 0x7fff << 48, (1 << 48) - 1])
    b = strict(c, "preprocessor", pp, [1 << 63])
    caller = c.work / "caller.cpp"
    caller.write_text(CALLER)
    main_obj = c.compile_source(caller, "ordinary-caller", course_object=True)
    c.link_and_run("interop", [main_obj, a, b])
    bad = {
        "signed-left": ("1ull << 63", "1ll << 60"),
        "signed-type": ("const uint64_t", "const long"),
        "mutable": ("const uint64_t", "uint64_t"),
        "dynamic": ("1ull << 63", "get_bits()"),
        "width": ("1ull << 63", "1u << 31"),
        "lost-bits": ("1ull << 63", "3ull << 63"),
        "wrong-op": ("1ull << 63", "1ull + 63"),
        "bad-use": ("value.bits & kSignBit", "value.bits / kSignBit"),
        "member-change": ("value.bits & kSignBit", "value.bits ^= kSignBit"),
        "wrong-write": ("value.high ^= kSign;", "value.high |= kSign;"),
        "borrow": ("value.high ^= kSign;", "auto& x=value.high; x ^= kSign;"),
        "address": ("value.high ^= kSign;", "const uint64_t* p=&kSign; value.high ^= *p;"),
        "other": ("value.high ^= kSign;", "value.high ^= value.low;"),
    }
    for label, (old, new) in bad.items():
        raw = pp if old in pp else binary
        require(old in raw, label)
        if label == "dynamic":
            raw = "unsigned long get_bits();\n" + raw
        strict(c, label, raw.replace(old, new, 1))
    print(f"Strict private masks, 7 production definitions, ABI execution and {len(bad)} controls passed")


if __name__ == "__main__":
    main()
