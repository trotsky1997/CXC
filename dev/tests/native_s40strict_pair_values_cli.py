#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise actual Strict pair definitions across a separately built ABI caller."""
import argparse
import hashlib
import json
from pathlib import Path

from native_s40_check import ROOT, NativeCheck, require


FIXTURES = ROOT / "dev/tests/fixtures/native_s40strict"
PP = ROOT / "dev/src/preprocess/expr/pp_arithmetic.h"
BITS = ROOT / "dev/src/sema/floating/binary128.h"
CALLER = r'''
#include "preprocess/expr/pp_arithmetic.h"
#include "sema/floating/binary128.h"
using Pair = sema::binary128::Bits;
PPValue preserve(PPValue);
Pair choose(Pair, Pair);
PPValue replay(PPValue);
bool observe(Pair, Pair);
bool high(Pair, Pair, Pair);
bool forward_three(Pair, Pair, Pair);
bool sign(PPValue);
PPValue force(PPValue);
int main() {
    PPValue x{0x8000000000000042ul, false};
    PPValue y{0xfffffffffffffffful, true};
    if (sign(x) || !sign(y) || preserve(x).bits != x.bits) return 1;
    if (!replay(y).is_unsigned || replay(y).bits != y.bits) return 2;
    PPValue z = force(x);
    if (x.is_unsigned || !z.is_unsigned || x.bits != z.bits) return 3;
    Pair a{1, 42}, b{42, 0x8000000000000001ul}, c{0, 0};
    Pair d = choose(a, b);
    if (d.low != b.low || d.high != b.high) return 4;
    if (observe(b, a) || !observe(c, b)) return 5;
    if (!high(c, b, a) || high(a, b, c)) return 6;
    if (!forward_three(b, c, a) || forward_three(a, c, b)) return 7;
    return 42;
}
'''

PAIR = "struct P{unsigned long lo;unsigned long hi;};"
NEGATIVE = {
    "extern": PAIR + "P ext(P);P f(P x){return ext(x);}",
    "recursive": PAIR + "P f(P x){return f(x);}",
    "mutual": PAIR + "P f(P);P g(P x){return f(x);}P f(P x){return g(x);}",
    "unrelated": PAIR + "struct Q{unsigned long a;unsigned long b;};P f(P x,Q y){return x;}",
    "mismatched-return": PAIR + "struct Q{unsigned long a;unsigned long b;};Q f(P x){return Q{x.lo,x.hi};}",
    "indirect": PAIR + "P f(P x){return x;}P g(P x){auto p=&f;return p(x);}",
    "pointer": PAIR + "P f(P* x){return *x;}",
    "escaped": PAIR + "P f(P x){auto p=&x;return *p;}",
    "reference": PAIR + "P f(const P& x){return x;}",
    "const": PAIR + "P f(const P x){return x;}",
    "four": PAIR + "P f(P a,P b,P c,P d){return d;}",
    "member-address": PAIR + "bool f(P x){return &x.lo==&x.hi;}",
    "padding": "struct P{unsigned long x;bool y;};bool f(P p){return ((unsigned char*)&p)[9]==0;}",
    "write-other": PAIR + "P f(P x){x.hi=4;return x;}",
    "compound": PAIR + "P f(P x){x.lo+=x.hi;return x;}",
    "signed": "struct P{long a;long b;};P f(P x){return x;}",
    "volatile": "struct P{volatile unsigned long lo;bool b;};P f(P x){return x;}",
    "mutable": "struct P{mutable unsigned long lo;bool b;};P f(P x){return x;}",
    "bitfield": "struct P{unsigned long lo;unsigned long hi:64;};P f(P x){return x;}",
    "ctor": "struct P{unsigned long a,b;P(const P& y):a(y.a),b(y.b){} };P f(P x){return x;}",
    "dtor": "struct P{unsigned long a,b;~P(){} };P f(P x){return x;}",
    "union": "union P{unsigned long a;unsigned long b;};P f(P x){return x;}",
    "base": "struct B{unsigned long a;};struct P:B{unsigned long b;};P f(P x){return x;}",
    "extra": PAIR + "P f(P a){P b=a;return b;}",
}


def compile_strict(c, label, source, negative=False):
    obj = c.work / (label + ".obj")
    safety = c.work / (label + ".jsonl")
    deps = c.work / (label + ".deps.json")
    c.run(label, [*c.base, "--strict", f"--safety-report={safety}", f"--dependency-facts={deps}",
                  "-c", source, "-o", obj], expected=int(negative))
    rows = [json.loads(x) for x in safety.read_bytes().splitlines()]
    s = rows[-1]
    require(s["kind"] == "summary" and s["accepted"] is not negative, label)
    if negative:
        require(not obj.exists() and any(r.get("code") == "CXN0001" and r.get("unsupported") for r in rows), label)
        return
    require(s["objectBytes"] == obj.stat().st_size and s["pairPhysicalVerified"] is True, label)
    require(all(s["validated" + k] for k in ("LowIR", "Machine", "ABI", "Object")), label)
    required = {source, PP}
    if label == "pair":
        required.add(BITS)
    actual = {Path(i["path"]).resolve(): i["sha256"] for i in json.loads(deps.read_bytes())["inputs"]}
    require(all(actual.get(path) == hashlib.sha256(path.read_bytes()).hexdigest() for path in required), label)
    functions, inputs, calls, arguments, results, returns = (6, 12, 3, 6, 2, 3) if label == "pair" else (2, 2, 0, 0, 0, 1)
    require(s["unusedInlineEnumFunctions"] == 1 and s["sourceFunctionsChecked"] == functions + 1, label)
    require(s["pairPrunedFunctions"] == 0 and s["functions"] == s["machineFunctions"] == functions, label)
    require(s["objectLifetimeChecks"] == inputs + arguments + results and s["memberAccessChecks"] == 2, label)
    require(s["pairLowIRPaddedCopies"] == (5 if label == "pair" else 3), label)
    for stage in ("Source", "LowIR", "Machine"):
        keys = ("Functions", "Entries" if stage == "Machine" else "Inputs", "Calls", "Arguments", "Results",
                "ResultFunctions" if stage == "Source" else "Returns")
        require(tuple(s["pair" + stage + k] for k in keys) == (functions, inputs, calls, arguments, results, returns), label)
    return obj


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cxc", type=Path, required=True)
    p.add_argument("--directory", type=Path, required=True)
    p.add_argument("--runner", type=Path)
    args = p.parse_args()
    c = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    c.base += ["-nostdinc", "-nostdinc++"]
    objects = [compile_strict(c, k, FIXTURES / (k + ".cpp")) for k in ("pair", "pair_fields")]
    # The ordinary caller exercises interoperability only. It is never
    # passed off as a Strict production unit or a cross-TU safety summary.
    caller = c.work / "caller.cpp"
    caller.write_text(CALLER)
    entry = c.compile_source(caller, "ordinary-caller", required=(BITS, PP), course_object=True)
    c.link_and_run("interop", [entry, *objects])
    for name, text in NEGATIVE.items():
        source = c.work / (name + ".cpp")
        source.write_text(text + "\n")
        c.compile_source(source, name + "-ordinary", course_object=True)
        compile_strict(c, name, source, negative=True)
    print(f"Strict pairs passed 8 definitions, ABI execution and {len(NEGATIVE)} source refusals")


if __name__ == "__main__":
    main()
