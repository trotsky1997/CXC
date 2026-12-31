#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Reconcile actual CXC private LP64 and weak int ELF, then corrupt copies.

Use the binary128 mask fixture and the main object of
native_s40strict_constant_cli.py. Without a matching --mask-report this
checks physical objects against independent fixture values only.
"""
import argparse
import copy
import json
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "sdk"))
import native_self_bootstrap as b


def require(ok, label):
    if not ok:
        raise RuntimeError(label)


def check(work, path, label, report, expected):
    path = path.resolve(strict=True)
    blob = path.read_bytes()
    nsec, shstr = struct.unpack_from("<HH", blob, 60)
    table = struct.unpack_from("<Q", blob, 40)[0]
    sections = [struct.unpack_from("<IIQQQQIIQQ", blob, table + i*64)
                for i in range(nsec)]
    tab, = [i for i,s in enumerate(sections) if s[1] == 2]
    strings = sections[tab][6]
    symbols, length = sections[tab][4:6]
    entries = list(struct.iter_unpack("<IBBHQQ", blob[symbols:symbols+length]))
    mask = label == "masks"
    ids = [i for i,v in enumerate(entries) if v[1] == (1 if mask else 0x21)]
    require(len(ids) == len(expected), label + " symbol count")
    key = "privateMasks" if mask else "inlineConstants"
    count = key + "Verified"
    if report:
        _, proof = b.strict_safety(report.resolve(strict=True))
        require(proof["accepted"] and proof["objectBytes"] == len(blob) and
                proof[count] == len(expected) and
                {r["name"]: r["bits"] for r in proof[key]} == expected, label + " summary")
    else:
        # Only the inputs of physical_elf. No generated policy or summary
        # and no claim of successful compiler or source-level admission.
        proof = {"machineCodeBytes": sum(s[5] for s in sections if s[1] == 1 and s[2] & 4),
                 "constantValueChecks": len(expected), count: len(expected),
                 key: [{"name": name, "bits": bits} for name,bits in expected.items()]}
    require(b.physical_elf(path, proof), label + " valid ELF")
    refused = []

    def reject(case, data=blob, claim=proof):
        if data != blob:
            target = work / (label + "-" + case + ".obj")
            target.write_bytes(data)
        else:
            require(claim != proof, label + "-" + case + " ineffective mutation")
            target = path
        require(not b.physical_elf(target, claim), label + "-" + case)
        refused.append(case)

    def mutate(case, offset, fmt, value):
        data = bytearray(blob)
        struct.pack_into("<" + fmt, data, offset, value)
        reject(case, data)

    for case in ("remove", "duplicate", "omit", "overflow", "bool", "wrong-bits", "claim-count"):
        claim = copy.deepcopy(proof)
        rows = claim[key]
        if case == "remove":
            del claim[key], claim[count]
        elif case == "duplicate":
            rows[1] = dict(rows[0])
        elif case == "omit":
            rows.pop()
            claim[count] -= 1
        elif case == "overflow":
            rows[0]["bits"] = 1 << (64 if mask else 32)
        elif case == "bool":
            rows[0]["bits"] = True
        elif case == "wrong-bits":
            rows[0]["bits"] ^= 1 << (63 if mask else 31)
        else:
            claim["constantValueChecks"] = len(expected) - 1
        reject(case, claim=claim)

    a, other = ids[:2]
    name, _, _, section, offset, size = entries[a]
    entry = symbols + 24*a
    header = table + section*64
    value = sections[section][4] + offset + size - 1
    mutate("wrong-byte", value, "B", blob[value] ^ 128)
    mutate("binding", entry+4, "B", 0x21 if mask else 0x11)
    mutate("visibility", entry+5, "B", 2)
    mutate("duplicate-symbol", entry, "I", entries[other][0])
    mutate("symbol-section-end", entry+6, "H", nsec)
    mutate("symbol-section-zero", entry+6, "H", 0)
    mutate("symbol-section-high", entry+6, "H", 0xffff)
    mutate("symbol-strings", table + 64*tab+40, "I", nsec)
    mutate("symbol-stride", table + 64*tab+56, "Q", 16)
    mutate("symbol-range", table + 64*tab+32, "Q", 1 << 40)
    mutate("symbol-offset", entry, "I", sections[strings][5])
    mutate("unterminated", sum(sections[strings][4:6])-1, "B", 1)
    mutate("section-name", header, "I", sections[shstr][5])
    mutate("section-name-table", 62, "H", nsec)
    mutate("extent", header+32, "Q", sections[section][5]-1)
    mutate("placement", header+24, "Q", sections[section][4]-size)
    mutate("alignment", header+48, "Q", 2*size)
    mutate("flags", header+8, "Q", sections[section][2] | 1)
    mutate("offset", entry+8, "Q", sections[section][5])
    mutate("width", entry+16, "Q", size-1)
    reject("truncated", blob[:-1])
    # A duplicate under a completely different type must not be overlooked.
    outsider = next(i for i,e in enumerate(entries) if e[1] == 0x12)
    mutate("shadow-symbol", symbols + 24*outsider, "I", name)
    reloc = next(i for i,s in enumerate(sections) if s[1] == 4 and s[5])
    mutate("relocation-target", sections[reloc][4]+12, "I", a)
    mutate("relocation-section", table + 64*reloc+44, "I", section)
    mutate("relocation-ordinal", sections[reloc][4]+12, "I", len(entries))
    mutate("relocation-link", table + 64*reloc+40, "I", nsec)
    if mask:
        mutate("overlapping-slots", entry+8, "Q", entries[other][4])
        mutate("unaligned-slot", entry+8, "Q", 1)
        mutate("group-flag", header+8, "Q", 0x202)
    else:
        groups = [i for i,s in enumerate(sections) if s[1] == 17]
        group = table + groups[0]*64
        mutate("group-link", group+40, "I", nsec)
        mutate("group-signature", group+44, "I", len(entries))
        mutate("group-flags", sections[groups[0]][4], "I", 0)
        mutate("group-stride", group+56, "Q", 8)
        mutate("group-member", sections[groups[0]][4]+4, "I", nsec)
        mutate("group-duplicate", sections[groups[1]][4]+4, "I",
               struct.unpack_from("<I", blob, sections[groups[0]][4]+4)[0])
    require(path.read_bytes() == blob and b.physical_elf(path, proof), "original changed")
    return dict(sha256=b.sha256(path), refused=refused, compilerReport=bool(report))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for label in ("mask", "inline"):
        parser.add_argument("--" + label, type=Path, required=True)
        parser.add_argument("--" + label + "-report", type=Path)
    parser.add_argument("--directory", type=Path, required=True)
    args = parser.parse_args()
    args.directory = args.directory.resolve()
    args.directory.mkdir(parents=True)
    prefix = "_ZN4sema9binary12812_GLOBAL__N_1"
    result = {"masks": check(args.directory, args.mask, "masks", args.mask_report,
                             {prefix+"5kSignE": 1 << 63,
                              prefix+"9kExponentE": 0x7fff << 48,
                              prefix+"9kFractionE": (1 << 48)-1}),
              "inline": check(args.directory, args.inline, "inline", args.inline_report,
                              {"CX_EOWNERDEAD": 130, "CX_ENOTRECOVERABLE": 131})}
    (args.directory / "observation.json").write_text(json.dumps(result, indent=2) + "\n")
    print("S40STRICT_CONSTANT_ELF rejected=%d" % sum(len(x["refused"]) for x in result.values()))


if __name__ == "__main__":
    main()
