#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Replay emitted same-unit pair proofs and mutate copies, without recompiling.

Pass --case for each directory containing unit.obj and safety.jsonl (e.g.
value, fields, simple). Verifies the aggregate and ELF portions only.
"""
import argparse
import json
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "sdk"))
import native_self_bootstrap as b


def require(ok, label):
    if not ok:
        raise RuntimeError(label)


def check(case, work):
    obj = case / "unit.obj"
    report = case / "safety.jsonl"
    _, summary = b.strict_safety(report)
    original = obj.read_bytes()
    digest = b.sha256(report)
    require(summary["accepted"] and summary["pairPhysicalVerified"] is True and
            summary["objectBytes"] == len(original) and b.physical_elf(obj, summary), "pair baseline")
    rejected = []

    def reject(label, change, remove=()):
        mutated = {k: v for k, v in summary.items() if k not in remove}
        mutated.update(change)
        require(json.dumps(summary) != json.dumps(mutated), label + " unchanged")
        require(not b.physical_elf(obj, mutated), label)
        rejected.append(label)

    for key in (*b.PAIR_FIELDS, "pairPhysicalVerified"):
        reject("missing-" + key, {}, [key])
        reject("type-" + key, {key: int(summary[key]) if key == "pairPhysicalVerified" else False})
    reject("unverified", {"pairPhysicalVerified": False})
    reject("missing-machine", {}, [k for k in summary if k.startswith("pairMachine")])
    reject("extra-key", {"pairUnverified": 1})
    reject("empty", {"emptyObject": True})
    reject("records", {"pairRecords": 0})
    reject("wrong-abi", {"abiParameterChecks": 0})
    reject("wrong-lifetime", {"objectLifetimeChecks": 0})
    reject("wrong-fields", {"objectMemoryRegions": 0})
    reject("pruned-retained", {"pairPrunedFunctions": summary["pairPrunedFunctions"] + 1})
    reject("padded-copy", {"pairLowIRPaddedCopies": summary["pairLowIRCopies"] + 1})
    reject("negative-counter", {"pairLowIRFieldCopies": -1})
    reject("entry", {"pairMachineEntries": 0})
    reject("physical-copies", {"pairMachineCopies": summary["pairLowIRCopies"]})
    for field in ("Functions", "Inputs", "Calls", "Arguments", "Results", "Returns"):
        key = "pairLowIR" + field
        reject("lowir-" + field, {key: summary[key] + 1})
    for field in ("Functions", "Entries", "Calls", "Arguments", "Results", "Returns"):
        key = "pairMachine" + field
        reject("machine-" + field, {key: summary[key] + 1})
    if summary["objectCallChecks"]:
        reject("erase-call-proof", {}, [k for k in summary if k.startswith("pair")])

    def reject_object(label, offset, fmt, value):
        data = bytearray(original)
        struct.pack_into("<" + fmt, data, offset, value)
        require(data != original, label + " unchanged")
        path = work / (label + ".obj")
        path.write_bytes(data)
        require(not b.physical_elf(path, summary), label)
        rejected.append(label)

    table = struct.unpack_from("<Q", original, 40)[0]
    count = struct.unpack_from("<H", original, 60)[0]
    sections = [struct.unpack_from("<IIQQQQIIQQ", original, table + i*64) for i in range(count)]
    symtab, = [s for s in sections if s[1] == 2]
    start, length = symtab[4:6]
    symbols = list(struct.iter_unpack("<IBBHQQ", original[start:start+length]))
    func = next(i for i,s in enumerate(symbols) if s[1] & 15 == 2 and s[3])
    reject_object("zero-body", start + func*24 + 16, "Q", 0)
    reject_object("lost-body", start + func*24 + 4, "B", symbols[func][1] & ~0xf)
    if summary["pairMachineCalls"]:
        reloc = next(s for s in sections if s[1] == 4 and sections[s[7]][2] & 4 and s[5])
        at = struct.unpack_from("<Q", original, reloc[4])[0]
        reject_object("call-opcode", sections[reloc[7]][4] + at-1, "B", 0x90)
        reject_object("call-relative", sections[reloc[7]][4] + at, "I", 1)
        reject_object("call-kind", reloc[4]+8, "I", 2)
        reject_object("call-owner", reloc[4]+12, "I", 0)
        reject_object("call-addend", reloc[4]+16, "q", 0)
    require(obj.read_bytes() == original and b.sha256(report) == digest and
            b.physical_elf(obj, summary), "baseline changed")
    return {"case": case.name, "objectSha256": b.sha256(obj), "reportSha256": digest,
            "pairFunctions": summary["pairSourceFunctions"], "mutationsRejected": rejected}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--case", action="append", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    args = parser.parse_args()
    root = args.directory.resolve()
    root.mkdir(parents=True)
    cases = []
    for i, case in enumerate(args.case):
        directory = root / str(i)
        directory.mkdir()
        cases.append(check(case.resolve(strict=True), directory))
    (root / "observation.json").write_text(json.dumps(cases, indent=2) + "\n")
    print("S40STRICT_PAIR_ELF cases=%d rejected=%d" %
          (len(cases), sum(len(c["mutationsRejected"]) for c in cases)))


if __name__ == "__main__":
    main()
