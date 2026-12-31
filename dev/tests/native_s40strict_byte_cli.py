#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""One genuine Strict compilation of types/fundamental_type.cpp and independent physical checks."""

import argparse
import hashlib
import json
import re
import struct
import sys
from pathlib import Path

from native_s40_check import NativeCheck, ROOT, require

sys.path.insert(0, str(ROOT / "sdk"))
import native_self_bootstrap as sdk

SOURCE = ROOT / "dev/src/types/fundamental_type.cpp"
HEADER = SOURCE.with_suffix(".h")
MODEL = ROOT / "dev/src/target_model.h"
TARGET = ROOT / "dev/src/target_model_target.h"
CALLER = ROOT / "dev/tests/fixtures/native_byte_api/main.cpp"


def compile_strict(c, src, name, *, reject=False, debug=False):
    if src == SOURCE:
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
    if src != SOURCE:
        flags = ["-gline-tables-only"] if debug else []
        c.run(name, [*c.base, *flags, "--strict", f"--safety-report={log}", f"--diagnostic-facts={diag}",
                     f"--dependency-facts={dep}", "-c", src, "-o", obj], expected=int(reject))
    if reject:
        rows = sdk.strict_json(log, lines=True)
        require(not obj.exists() and not dep.exists() and rows[-1]["accepted"] is False, name)
        require(any(r.get("code") in ("CXN0001", "CXN1003") and r.get("message")
                    for r in rows if r.get("kind") == "diagnostic"), name)
        return
    policy, s = sdk.strict_safety(log)
    deps = sdk.strict_json(dep)
    require(sdk.checked_evidence(policy, s, sdk.strict_json(diag), deps, str(src), obj), name)
    for path in (src, HEADER, MODEL, TARGET):
        row, = [r for r in deps["inputs"] if Path(r["path"]).resolve() == path]
        require(row["sha256"] == hashlib.sha256(path.read_bytes()).hexdigest(), name)
    for group, keys, expected in (
        ("Source", "Functions Inputs Calls Aggregates Literals Switches Cases", (10, 12, 8, 5, 33, 4, 82)),
        ("LowIR", "Functions Inputs Calls Arguments AggregateCalls RecordCalls Copies Returns Switches Cases "
         "Branches Literals LiteralBytes FieldReads FieldWrites",
         (11, 19, 13, 43, 5, 3, 3, 67, 4, 82, 18, 33, 331, 5, 6)),
        ("Machine", "Functions Calls Groups Literals LiteralBytes", (11, 13, 3, 33, 331)),
    ):
        require(tuple(s["byteUnit" + group + k] for k in keys.split()) == expected, group)
    # Strict requests source locations for its proof even without -g.
    # 13 direct calls + 33 text references + 65 line/debug relocations.
    require(s["privateUnsignedVerified"] == 3 and s["abiRegisterArguments"] == 56 and
            s["abiStackArguments"] == 6 and s["abiStackArgumentBytes"] == 48 and
            s["machineRelocationChecks"] == 111, name)
    return obj, s


def altered_reports(s):
    for key in ["byteUnit" + k for k in (*sdk.BYTE_UNIT_FIELDS, "PhysicalVerified",
                                          "Literals", "Functions", "References")]:
        yield {k: v for k, v in s.items() if k != key}
        for invalid in (-1, False, "1"):
            yield {**s, key: invalid}
        if key.startswith("byteUnitMachine"):
            yield {**s, key: s[key] + 1}
    yield {k: v for k, v in s.items() if not k.startswith("byteUnit")}
    for key in ("byteUnitUnknown", "pairPhysicalVerified", "integralPhysicalVerified"):
        yield {**s, key: True}
    # Ordinary local words share the read-only section with byte literals.
    # Dropping them or assigning the same symbols to another constant role
    # must fail even when the relocation and function counts are intact.
    words = s["privateUnsigned"]
    base = {k: v for k, v in s.items() if not k.startswith("privateUnsigned")}
    yield base
    yield {**base, "privateUnsignedVerified": 0, "privateUnsigned": []}
    yield {**s, "privateUnsignedVerified": len(words) - 1}
    for role in ("orderingBytes", "booleanMembers", "inlineTags", "inlineExtents", "inlineConstants", "privateMasks"):
        yield {**base, role + "Verified": len(words), role: words}
        yield {**s, role + "Verified": 0, role: []}
    for key in ("machinePrunedFunctions", "machineCodeBytes", "machineInstructions", "machineBranchChecks",
                "sourceFunctionsChecked", "abiCalls", "machineRelocationChecks", "abiStackArguments",
                "abiParameterChecks", "abiStackArgumentBytes", "abiRegisterArguments"):
        yield {**s, key: s[key] + 1}
    for key in ("byteUnitLiterals", "byteUnitFunctions", "byteUnitReferences", "privateUnsigned"):
        rows = s[key]
        yield {**s, key: [rows[1], *rows[1:]]}
        yield {**s, key: rows[1:]}
        for field in rows[0]:
            new = {**rows[0], field: True}
            yield {**s, key: [new, *rows[1:]]}
        if "hex" in rows[0]:
            for i, row in enumerate(rows):
                raw = bytearray.fromhex(row["hex"])
                raw[0] ^= 1
                yield {**s, key: [*rows[:i], {**row, "hex": raw.hex()}, *rows[i + 1:]]}
    refs = s["byteUnitReferences"]
    for i, row in enumerate(refs):
        other = next(r["target"] for r in refs if r["type"] == row["type"] and r["target"] != row["target"])
        yield {**s, "byteUnitReferences": [*refs[:i], {**row, "target": other}, *refs[i + 1:]]}


def check_ledger(c, obj, s):
    for reports, altered in enumerate(altered_reports(s), 1):
        require(not sdk.physical_elf(obj, altered), f"accepted altered report {reports}")
    blob = obj.read_bytes()
    table = struct.unpack_from("<Q", blob, 40)[0]
    stride, count = struct.unpack_from("<HH", blob, 58)
    sections = [struct.unpack_from("<IIQQQQIIQQ", blob, table + i * stride) for i in range(count)]
    scratch = c.work / "altered.obj"
    edits = 0

    def reject(at, reason):
        nonlocal edits
        data = bytearray(blob)
        data[at] ^= 1
        scratch.write_bytes(data)
        require(not sdk.physical_elf(scratch, s), f"accepted {reason} change at {at}")
        edits += 1

    relocations = groups = texts = constants = 0
    for index, (_, kind, _, _, start, size, _, target, _, _) in enumerate(sections):
        if kind == 4:
            for j in range(start, start + size, 24):
                reject(j + 12, "relocation symbol")
                if sections[target][2] & 4:
                    reject(j, "relocation offset")
                    reject(j + 8, "relocation kind")
                    reject(j + 16, "relocation addend")
                relocations += 1
        elif kind == 17:
            reject(table + stride * index + 44, "group signature")
            for j in range(start, start + size, 4):
                reject(j, "COMDAT flag or member")
            groups += 1
        elif kind == 2:
            for j in range(start + 24, start + size, 24):
                _, info, _, section, value, width = struct.unpack_from("<IBBHQQ", blob, j)
                if info == 3:
                    continue
                reject(j + 4, "binding or symbol type")
                reject(j + 6, "symbol section")
                reject(j + 16, "symbol size")
                offset = sections[section][4] + value
                if info == 1:
                    for at in range(offset, offset + width):
                        reject(at, "read-only data")
                    constants += 1
                elif info & 15 == 2:
                    reject(offset, "code prologue")
                    reject(offset + width - 1, "code or table tail")
                    texts += 1
    require((relocations, groups, texts, constants) == (s["machineRelocationChecks"], 3, 11, 36), "object ledger")
    scratch.unlink()
    print(reports, "altered reports and", edits, "altered objects refused", flush=True)


def mutations(original):
    changes = (
        ("interior", 'return "int";', 'return &"sint"[1];'),
        ("interior-nul", 'return "int";', 'return "i\\0nt";'),
        ("null", 'return "?";', 'return nullptr;'),
        ("borrow", 'return "int";', '{ const char* p = "int"; return p; }'),
        ("cast", "return layout.long_bytes;", "return reinterpret_cast<const unsigned char*>(&layout)[1];"),
        ("indirect", "return FloatingRank(type) != 0;",
         "auto query = &FloatingRank; return query(type) != 0;"),
        ("recursive", "return FloatingRank(type) != 0;", "return IsFloatingFundamental(type);"),
        ("mutable", 'return "bool";', 'static char buffer[] = "bool"; return buffer;'),
    )
    for name, old, new in changes:
        require(original.count(old) == 1, name)
        yield name, original.replace(old, new)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxc", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    args = parser.parse_args()
    c = NativeCheck(args.cxc, args.directory, edition=29)
    c.base += ["-nostdinc", "-nostdinc++"]
    obj, proof = compile_strict(c, SOURCE, "production")
    caller = c.compile_source(CALLER, "api", required=[HEADER, TARGET], course_object=True)
    c.link_and_run("public", [caller, obj])
    check_ledger(c, obj, proof)
    original = SOURCE.read_text()
    variant = c.work / "changed.cpp"
    changed = re.sub(r"\b(type|representation|layout)\b", r"other_\1", original)
    require(changed != original, "missing production identifiers")
    variant.write_text(changed)
    other, other_proof = compile_strict(c, variant, "renamed", debug=True)
    c.link_and_run("renamed-api", [caller, other])
    check_ledger(c, other, other_proof)
    for name, source in mutations(original):
        path = c.work / (name + ".cpp")
        path.write_text(source)
        c.compile_source(path, name + "-ordinary", required=[HEADER, MODEL, TARGET], course_object=True)
        compile_strict(c, path, name, reject=True)
    print("Strict packed-byte production and mutation checks PASS", flush=True)


if __name__ == "__main__":
    main()
