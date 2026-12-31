#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Compile the complete production arithmetic TU, link its public API and test refusals."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys

from native_s40_check import ROOT, NativeCheck, require

sys.path.insert(0, str(ROOT / "sdk"))
import native_self_bootstrap as sdk

SOURCE = ROOT / "dev/src/preprocess/expr/pp_arithmetic.cpp"
HEADER = SOURCE.with_suffix(".h")
CALLER = ROOT / "dev/tests/fixtures/native_pp_arithmetic_api/main.cpp"


def compile_strict(c, src, name, *, reject=None):
    if src == SOURCE:
        # Drive the exact production command, evidence reader and input
        # closure. One successful action is never a successful generation.
        out = c.work / "generation1"
        out.mkdir()
        ident = src.relative_to(ROOT / "dev/src").with_suffix("").as_posix()
        item = dict(id=ident, source=str(src), sha256=sdk.sha256(src), flags=sdk.source_flags(ident))
        identity = sdk.strict_identity(c.compiler, c.sysroot, "freestanding-runtime", out)
        base = sdk.base_command(c.compiler, c.sysroot, identity["sdkComponent"])
        row = sdk.compile_native_unit(ROOT, base, out, item, identity=identity)
        (c.work / "observation.json").write_text(json.dumps(
            dict(stage="S40strict", completeGeneration=False, actions=[row]), indent=2) + "\n")
        require(row["accepted"], "actual production action refused")
        d = Path(row["object"]).parent
    else:
        d = c.work / name
        d.mkdir()
    obj = d / "unit.obj"
    diag, dep, log = [d / k for k in ("diagnostics.json", "dependencies.json", "safety.jsonl")]
    cmd = [*c.base, "--strict", f"--safety-report={log}", f"--diagnostic-facts={diag}",
           f"--dependency-facts={dep}", "-c", src, "-o", obj]
    if src != SOURCE:
        c.run(name, cmd, expected=int(reject is not None))
    if reject is not None:
        rows = sdk.strict_json(log, lines=True)
        require(not obj.exists() and not dep.exists() and rows[-1]["accepted"] is False, name)
        require(any(r.get("code") in ("CXN0001", "CXN1003") and reject in r.get("message", "")
                    for r in rows if r.get("kind") == "diagnostic"), name)
        return
    policy, s = sdk.strict_safety(log)
    deps = sdk.strict_json(dep)
    require(sdk.checked_evidence(policy, s, sdk.strict_json(diag), deps, str(src), obj), name)
    for path in (src, HEADER):
        row, = [r for r in deps["inputs"] if Path(r["path"]).resolve() == path]
        require(row["sha256"] == hashlib.sha256(path.read_bytes()).hexdigest(), name)
    for group, names, expected in (
        ("Source", "Functions Inputs Outputs Calls Aggregates Forwarded Switches Cases Operations Returns Assignments",
         (10, 25, 4, 22, 3, 2, 3, 44, 37, 45, 27)),
        ("LowIR", "Functions Inputs Outputs Calls Copies Arguments OutputChecks Operations Divisions LeftShifts RightShifts",
         (11, 28, 5, 25, 31, 47, 31, 37, 5, 1, 2)),
        ("Machine", "Functions AggregateEntries AggregateCalls WordOutputs PairOutputs JumpTables TableEntries",
         (11, 1, 3, 1, 3, 2, 40)),
    ):
        require(tuple(s["integral" + group + key] for key in names.split()) == expected, group)
    return obj, s


def check_ledger(c, obj, s):
    altered = []
    for k in ["integral" + k for k in (*sdk.INTEGRAL_FIELDS, "PhysicalVerified")]:
        altered.extend(({q: v for q, v in s.items() if q != k}, *({**s, k: v} for v in (-1, False, "1"))))
        if k.startswith("integralMachine"):
            altered.append({**s, k: s[k] + 1})
    altered.extend((
        {k: v for k, v in s.items() if not k.startswith("integral")},
        {**s, "pairPhysicalVerified": True}, {**s, "integralExtra": 0},
        {**s, "machineCodeBytes": s["machineCodeBytes"] + 4 * s["integralMachineTableEntries"] +
         s["integralMachineTablePaddingBytes"]},
        *({**s, k: s[k] + 1} for k in ("machinePrunedFunctions", "machineBranchChecks", "sourceFunctionsChecked",
                                       "abiParameterChecks", "abiCalls", "machineRelocationChecks")),
    ))
    for i, row in enumerate(altered):
        require(not sdk.physical_elf(obj, row), f"accepted altered report {i}")
    blob = obj.read_bytes()
    table = struct.unpack_from("<Q", blob, 40)[0]
    stride, count = struct.unpack_from("<HH", blob, 58)
    sections = [struct.unpack_from("<IIQQQQIIQQ", blob, table + i * stride) for i in range(count)]
    edits = 0
    scratch = c.work / "altered.obj"
    for _, kind, _, _, start, size, _, target, _, _ in sections:
        if kind != 4:
            continue
        for j in range(start, start + size, 24):
            data = bytearray(blob)
            # Wrong PC-relative addend in .text, foreign owner in DWARF.
            if sections[target][2] & 4:
                data[j + 16] ^= 1
            else:
                data[j + 12:j + 16] = bytes(4)
            scratch.write_bytes(data)
            require(not sdk.physical_elf(scratch, s), f"accepted altered relocation {j}")
            edits += 1
    require(edits == s["machineRelocationChecks"], "unaccounted relocation")
    scratch.unlink()
    print(len(altered), "altered reports and", edits, "altered relocations refused", flush=True)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cxc", type=Path, required=True)
    p.add_argument("--directory", type=Path, required=True)
    args = p.parse_args()
    c = NativeCheck(args.cxc, args.directory, edition=29)
    c.base += ["-nostdinc", "-nostdinc++"]
    obj, s = compile_strict(c, SOURCE, "production")
    caller = c.compile_source(CALLER, "api", required=[HEADER], course_object=True)
    c.link_and_run("public", [caller, obj])
    check_ledger(c, obj, s)
    original = SOURCE.read_text()
    copy = c.work / "changed.cpp"
    copy.write_text(original.replace("Magnitude", "UnsignedDistance").replace("kSignBit", "kSignMask"))
    changed, _ = compile_strict(c, copy, "renamed")
    c.link_and_run("renamed-api", [caller, changed])
    divisor = "nonzero proof"
    bound = "narrowed shift count"
    variants = {
        "unguarded": ("if (right == 0)", "if (left == 0)", divisor),
        "reversed": ("if (right == 0)", "if (right != 0)", divisor),
        "after-guard": ("left / right", "left / left", divisor),
        "remainder": ("left % right", "left % left", divisor),
        "local-origin": ("limit / a", "limit / b", divisor),
        "short-circuit": ("a == 0 || b <=", "a == 0 && b <=", divisor),
        "zero-post": ("0 - bits : bits", "0 - bits : 0ull", divisor),
        "other-post": ("0 - bits : bits", "bits - bits : bits", divisor),
        "result-path": ("a % b", "a % a", divisor),
        "bound-off": ("right.bits >= 64", "right.bits >= 65", bound),
        "bound-other": ("right.bits >= 64", "left.bits >= 64", bound),
        "bound-path": ("IsNegative(right) ||", "IsNegative(right) &&", bound),
        "count-origin": ("static_cast<unsigned>(right.bits)", "static_cast<unsigned>(left.bits)", bound),
        "oversized": ("static_cast<unsigned>(right.bits)", "64u", "shift distance"),
        "unbounded-left": ("left.bits << count", "left.bits << left.bits", "complete typed body"),
        "unbounded-right": ("~left.bits >> count", "~left.bits >> left.bits", "complete typed body"),
        "no-output": ("result = 0;", "", ""),
        "partial-output": ("result = PPValue{ 0, left.is_unsigned };", "result.bits = 0;", ""),
        "other-output": ("Shift(op, left, right, result)", "Shift(op, left, right, left)", ""),
        "bad-forward": ("Divide(op, l, r, is_unsigned, result.bits)", "Divide(op, l, r, is_unsigned, right.bits)", ""),
        "signed": ("const uint64_t quotient", "const long quotient", ""),
    }
    for key, (before, after, reason) in variants.items():
        require(original.count(before) == 1, key)
        src = c.work / (key + ".cpp")
        src.write_text(original.replace(before, after))
        c.compile_source(src, key + "-ordinary", course_object=True)
        compile_strict(c, src, key, reject=reason)
    print("Strict integral production TU and public caller passed with", len(variants), "source refusals")


if __name__ == "__main__":
    main()
