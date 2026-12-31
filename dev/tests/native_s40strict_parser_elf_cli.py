#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Compile or replay the two Strict target owners and perturb their physical evidence."""

import argparse
import json
import struct
import sys
import tempfile
from pathlib import Path

from native_s40_check import NativeCheck, ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf

sys.path.insert(0, str(ROOT / "sdk"))
import native_self_bootstrap as sdk


def replace_row(s, key, index, **fields):
    rows = list(s[key])
    rows[index] = {**rows[index], **fields}
    return {**s, key: rows}


def bad_reports(s):
    yield {k: v for k, v in s.items() if not k.startswith("parserUnit")}
    for k in [k for k in s if k.startswith("parserUnit")]:
        yield {j: v for j, v in s.items() if j != k}
        yield {**s, k: None}
        if type(s[k]) is int:
            yield {**s, k: s[k] + 1}
        if type(s[k]) is list and s[k]:
            yield {**s, k: s[k][1:]}
            yield {**s, k: [*s[k], s[k][0]]}
    for prefix in ("dormantText", "dormantString"):
        yield {k: v for k, v in s.items() if not k.startswith(prefix)}
        for field in [k for k in s if k.startswith(prefix)]:
            yield {k: v for k, v in s.items() if k != field}
            yield {**s, field: False}
    for field in ("runtimeFunctionChecks", "runtimeCallChecks", "objectCallChecks"):
        yield {**s, field: s[field] + 1}
    yield {**s, "dormantTextBridges": 0, "dormantTextBridgesAbsent": 0}
    for key in ("byteUnitPhysicalVerified", "integralPhysicalVerified", "pairPhysicalVerified", "parserUnitUnknown"):
        yield {**s, key: True}
    for k in ("abiParameterChecks", "abiRegisterArguments", "abiStackArguments", "abiCalls", "machineCodeBytes",
              "machineBranchChecks", "machineInstructions", "machineRelocationChecks", "machinePrunedFunctions",
              "machineSectionChecks", "machineSymbolChecks", "abiMangledSymbols", "abiCLinkageSymbols"):
        yield {**s, k: s[k] + 1}
    for key in ("privateUnsigned", "orderingBytes", "booleanMembers"):
        yield {k: v for k, v in s.items() if k not in (key, key + "Verified")}
        yield replace_row(s, key, 0, bits=s[key][0]["bits"] ^ 1)
    for key in ("parserUnitTests", "parserUnitFunctions", "parserUnitLiterals", "parserUnitReferences"):
        for i, row in enumerate(s[key]):
            for field, value in row.items():
                altered = (not value if type(value) is bool else
                           value ^ 1 if type(value) is int else value + "x")
                yield replace_row(s, key, i, **{field: altered})
                if type(value) is int and value in (0, 1):
                    yield replace_row(s, key, i, **{field: bool(value)})
    if s["parserUnitRole"] == "caller":
        yield {**s, "parserUnitExternal": s["parserUnitFunctions"][0]["name"]}
        return
    spell = list(s["parserUnitSpelling"])
    spell[0], spell[-1] = spell[-1], spell[0]
    yield {**s, "parserUnitSpelling": spell}


def bad_objects(elf, s):
    def change(pos, field):
        return elf.raw[:pos] + field + elf.raw[pos + len(field):]

    def flip(pos):
        return change(pos, bytes([elf.raw[pos] ^ 1]))

    def start(sym):
        return elf.sec[sym["sectionIndex"]][4] + sym["value"]

    ids = {r["symbol"]: i for i, r in enumerate(elf.syms) if r["symbol"]}
    owners = {key: elf.syms[i] for key, i in ids.items()}
    # Change each individual byte, and the corresponding claimed body,
    # together. An equality check against a reported hex blob would pass.
    for i, row in enumerate(s["parserUnitFunctions"]):
        fn = owners[row["name"]]
        at, n = start(fn), fn["size"]
        for pos in range(at, at + n):
            raw = flip(pos)
            yield "instruction", raw, replace_row(s, "parserUnitFunctions", i, hex=raw[at:at + n].hex())
    table, = [r for r in elf.sec if r[1] == 2]
    for sym in elf.syms[1:]:
        if not sym["symbol"]:
            continue
        yield "binding", flip(table[4] + ids[sym["symbol"]] * 24 + 4), s
        if sym["type"] == 1:
            yield "data", flip(start(sym)), s
        if not sym["sectionIndex"] and sym["type"] == 2:
            # Hiding the entire ledger and weakening STT_FUNC to
            # STT_NOTYPE must not turn this into a closed scalar call.
            yield "hidden-import", change(table[4] + ids[sym["symbol"]] * 24 + 4, b"\x10"), {
                k: v for k, v in s.items() if not k.startswith("parserUnit")
            }
    for section in elf.sec:
        kind, at, n = section[1], section[4], section[5]
        if kind == 17:
            for pos in range(at, at + n, 4):
                yield "group", flip(pos), s
        if kind != 4:
            continue
        for pos in range(at, at + n, 24):
            for rel in (0, 8, 12, 16):
                yield "fixup", flip(pos + rel), s
            if not elf.sec[section[7]][2] & 4:
                continue
            # Retarget both the ledger and the physical relocation to
            # another real symbol of the same kind. Leave its source
            # occurrence, ordinal or callee role unchanged.
            offset, typ, symbol = struct.unpack_from("<QII", elf.raw, pos)
            for i, row in enumerate(s["parserUnitReferences"]):
                owner = owners[row["owner"]]
                if owner["sectionIndex"] != section[7] or offset != owner["value"] + row["offset"]:
                    continue
                alt = next((r["target"] for r in s["parserUnitReferences"]
                            if r["type"] == typ and ids[r["target"]] != symbol), None)
                if alt:
                    raw = change(pos + 12, struct.pack("<I", ids[alt]))
                    yield "retarget", raw, replace_row(s, "parserUnitReferences", i, target=alt)
                break


def renamed_literal(elf, s, scratch):
    # Rebind a literal, with exactly the same contents and complete
    # reference set, to a different valid local symbol. No magic names.
    old = s["parserUnitLiterals"][0]["name"]
    new = ("L" if old[0] != "L" else "X") + old[1:]
    require(old.isascii() and all(r["symbol"] != new for r in elf.syms), "literal rename")
    changed = json.loads(json.dumps(s).replace(json.dumps(old), json.dumps(new)))
    table, = [r for r in elf.sec if r[1] == 2]
    strings = elf.sec[table[6]]
    at = elf.content(table[6]).index(old.encode() + b"\0") + strings[4]
    scratch.write_bytes(elf.raw[:at] + new.encode() + elf.raw[at + len(old):])
    require(sdk.physical_elf(scratch, changed), "symbol rename refused")
    require(not sdk.physical_elf(scratch, s), "stale literal name accepted")


def verify(obj, s, scratch):
    require(sdk.physical_elf(obj, s), f"original physical proof refused for {obj}")
    results = {"report": 0}
    for bad in bad_reports(s):
        require(not sdk.physical_elf(obj, bad), f"accepted altered report {results}")
        results["report"] += 1
    elf = Elf(obj.read_bytes())
    for kind, raw, bad in bad_objects(elf, s):
        scratch.write_bytes(raw)
        require(not sdk.physical_elf(scratch, bad), f"accepted altered {kind} {results}")
        results[kind] = results.get(kind, 0) + 1
    require(all(results.get(k) for k in ("instruction", "data", "group", "fixup", "binding")), str(results))
    if s["parserUnitRole"] == "parser":
        require(results.get("retarget"), str(results))
        renamed_literal(elf, s, scratch)
    return results


def compile_actions(c):
    # Exercise the real production command and the same pre-link closure
    # replay. This two-TU observation is not a full bootstrap generation.
    out = c.work / "generation1"
    ids = ("native/target", "target/target")
    inventory = sdk.build_inventory(ROOT, ids)[2:]
    identity = sdk.strict_identity(c.compiler, c.sysroot, "freestanding-runtime", out)
    base = sdk.base_command(c.compiler, c.sysroot, identity["sdkComponent"])
    for item in inventory:
        item["sha256"] = sdk.sha256(item["source"])
    rows = sdk.compile_native_pair(ROOT, base, out, *inventory, identity=identity)
    state = dict(**identity, actions=rows, attempted=len(rows), accepted=sum(row["accepted"] for row in rows),
                 notAttempted=0, completeGeneration=False, sourceInventory=inventory)
    (c.work / "observation.json").write_text(json.dumps(state, indent=2) + "\n")
    require(state["accepted"] == 2, "production Strict pair refused")
    for row in rows:
        require(not sdk.verify_strict_object(row, Path(row["object"]), identity, {}),
                "split pair admitted as standalone")
    sdk.checked_strict_actions(ROOT, out, inventory, state, identity)
    # The independent matrix tests embedded NULs, a long vendor component
    # and preservation of the output value on all failed parses.
    c.base.extend(("-nostdinc", "-nostdinc++"))
    driver = c.compile_source(ROOT / "dev/tests/fixtures/native_entry_consumers/target_matrix.cpp", "matrix",
                              [ROOT / "dev/src" / h for h in ("native/target.h", "target/target.h", "target_model.h",
                                                               "target_model_records.h", "target_model_target.h")])
    c.link_and_run("targets", [driver, *(r["object"] for r in rows)])
    return [Path(r["object"]).parent for r in rows]


def main():
    arg = argparse.ArgumentParser(description=__doc__)
    arg.add_argument("--cxc", type=Path)
    arg.add_argument("--parser", type=Path)
    arg.add_argument("--caller", type=Path)
    arg.add_argument("--directory", type=Path, required=True)
    args = arg.parse_args()
    if args.cxc:
        if args.parser or args.caller:
            arg.error("choose compilation or offline replay")
        args.caller, args.parser = compile_actions(NativeCheck(args.cxc, args.directory, edition=29))
    else:
        if not args.parser or not args.caller:
            arg.error("offline replay requires both --parser and --caller")
        args.directory.mkdir(parents=True, exist_ok=False)
    results = {}
    rows = []
    with tempfile.TemporaryDirectory(dir=args.directory) as tmp:
        for kind, folder in (("parser", args.parser), ("caller", args.caller)):
            folder = folder.resolve(strict=True)
            _, s = sdk.strict_safety(folder / "safety.jsonl")
            require(s["accepted"] is True and s["parserUnitRole"] == kind, kind)
            results[kind] = verify(folder / "unit.obj", s, Path(tmp).resolve() / "changed.o")
            owner, = (r["name"] for r in s["parserUnitFunctions"] if r["binding"] == 1)
            rows.append((owner, s["parserUnitExternal"]))
    require(sdk.checked_parser_closure(rows[::-1]), "missing provider")
    require(not sdk.checked_parser_closure(rows[1:]), "unverified external")
    require(not sdk.checked_parser_closure([*rows, rows[0]]), "duplicate provider")
    require(not sdk.checked_parser_closure([rows[0], (rows[1][0], rows[1][1] + "x")]), "wrong provider")
    (args.directory / "mutations.json").write_text(json.dumps(results, indent=2) + "\n")
    print(json.dumps(results))


if __name__ == "__main__":
    main()
