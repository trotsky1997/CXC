#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Constant-only class constructors, signed ordering values and exact weak object ownership."""
from copy import deepcopy
import struct

from native_s40_check import require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf

TAG = """namespace app {
struct Empty { explicit constexpr Empty(int) noexcept {} };
inline constexpr Empty token{0};
}
"""
NAMES = ["_ZNSt15strong_ordering" + str(len(k)) + k + "E" for k in ("less", "equal", "equivalent", "greater")]


def negatives(text):
    for i, (a, b) in enumerate((
        ("value_(value)", "value_(-value)"),
        ("value_(value)", "value_(0)"),
        ("less{-1}", "less{-2}"),
        ("equal{0}", "equal{1}"),
        ("equivalent{0}", "equivalent{-1}"),
        ("greater{1}", "greater{0}"),
        ("lhs.value_==rhs.value_", "lhs.value_==lhs.value_"),
        ("rhs.value_>=0", "rhs.value_<=0"),
        ("rhs.value_>0?less", "rhs.value_>0?greater"),
        ("<0?greater", "<0?equal"),
        ("return lhs;", "return equal;"),
        ("friend constexpr", "friend inline"),
        ("signed char value_;", "signed char value_; signed char extra=0;"),
        ("zero(zero*)", "zero(int*)"),
    )):
        require(a in text, a)
        yield "edit-" + str(i), text.replace(a, b, 1) + MAIN
    for i, (a, b) in enumerate((
        ("explicit ", ""), ("int)", "int x)"), ("token{0}", "token{1}"),
        ("token{0}", "token{0}; inline constexpr Empty other{0}"), ("noexcept", ""),
        ("struct Empty", "struct alignas(8) Empty"),
    )):
        yield "tag-" + str(i), TAG.replace(a, b) + MAIN
    yield "tag-use", TAG + "int main(){app::Empty x(0);return sizeof(x);}"
    yield "comparison", "#include <compare>\nint main(){return std::strong_ordering::less < 0 ? 42 : 0;}"
    yield "category", "#include <compare>\nint main(){return (0 <=> std::strong_ordering::less) > 0 ? 42 : 0;}"
    yield "constant-address", "#include <compare>\nauto probe(){return &std::strong_ordering::greater;}" + MAIN


def mutations(check, obj, proof):
    data = obj.read_bytes()
    elf = Elf(data)
    for field in ("orderingBytes", "constantObjectBodies", "constantObjectAbsent", "orderingBytesVerified"):
        bad = deepcopy(proof)
        del bad[field]
        require(not physical_elf(obj, bad), "dropped " + field)
    for key, value in (("constantObjectAbsent", True), ("constantObjectBodies", 0), ("orderingBytes", []),
                       ("orderingBytesVerified", True), ("constantObjectUnknown", 17), ("orderingBytesExtra", [])):
        bad = deepcopy(proof)
        bad[key] = value
        require(not physical_elf(obj, bad), key)
    for n in (16, 18):
        bad = deepcopy(proof)
        bad["constantObjectAbsent"] = bad["constantObjectBodies"] = n
        require(not physical_elf(obj, bad), "counter drift")
    for i, expected in enumerate((255, 0, 0, 1)):
        sym = next(j for j, r in enumerate(elf.syms) if r["symbol"] == NAMES[i])
        row = elf.syms[sym]
        sec = row["sectionIndex"]
        group, = [k for k, r in enumerate(elf.sec) if r[1] == 17 and r[7] == sym]
        require(row["binding"] == 2 and row["type"] == 1 and row["visibility"] == row["value"] == 0
                and row["size"] == 1 and elf.names[sec] == ".rodata" and elf.sec[sec][2] == 0x202
                and elf.sec[sec][8] == 1 and elf.content(sec) == bytes([expected])
                and elf.content(group) == struct.pack("<II", 1, sec), NAMES[i])
        for field, value in (("name", NAMES[(i + 1) % 4]), ("bits", expected ^ 1)):
            bad = deepcopy(proof)
            bad["orderingBytes"][i][field] = value
            require(not physical_elf(obj, bad), NAMES[i])
        table = struct.unpack_from("<Q", data, 40)[0]
        for off in (elf.sec[sec][4], table + sec * 64 + 48, table + group * 64 + 44):
            clone = bytearray(data)
            clone[off] ^= 1
            target = check.work / "changed.o"
            target.write_bytes(clone)
            require(not physical_elf(target, proof), f"{NAMES[i]} at offset {off}")


def main():
    check = StrictCheck(__doc__)
    header = check.headers / "cx/native_compare.hpp"
    text = header.read_text().replace("#pragma once", "")
    alternate = (text.replace("namespace std {", "namespace example {").replace("strong_ordering", "Relation")
                 .replace("zero", "Boundary").replace("value_", "number_").replace("greater", "above"))
    control, _, _ = check.compile_source("control", MAIN)
    machine = Elf(control.read_bytes()).function("main", 1)
    for name, source, count in (("compare", "#include <compare>", 17), ("tag", TAG, 1),
                                ("renamed", alternate, 17), ("mixed", TAG + "#include <compare>", 18)):
        obj, proof, _ = check.compile_source(name, source + MAIN, required=(header,) if "<compare>" in source else ())
        require(proof["constantObjectBodies"] == proof["constantObjectAbsent"] == count
                and proof.get("orderingBytesVerified", 0) == (4 if count >= 17 else 0)
                and proof.get("inlineTagsVerified", 0) == int(count != 17)
                and proof["constantValueChecks"] == (count != 17) + 4 * (count >= 17)
                and proof["machineFunctions"] == proof["sourceFunctionsChecked"] == proof["abiFunctions"] == 1
                and exact_body(Elf(obj.read_bytes()).function("main", 1), machine)
                and physical_elf(obj, proof), name)
        if name == "compare":
            require(proof["orderingBytes"] == [{"name": k, "bits": v}
                    for k, v in zip(NAMES, (255, 0, 0, 1))], name)
            mutations(check, obj, proof)
        check.link_and_run(name, obj)
    for name, source in negatives(text):
        src = check.work / (name + ".cpp")
        src.write_text(source)
        check.run(name + "-ordinary", [*check.base, "-c", src, "-o", check.work / (name + ".control.o")], 0)
        check.compile_source(name, src, "")
    print("4 linked constant-only units, 32 evidence and ELF mutations,", len(list(negatives(text))), "source controls")


if __name__ == "__main__":
    main()
