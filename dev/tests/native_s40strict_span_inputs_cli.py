#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check the borrow predicate and LP64 inline sentinel, not span execution."""
import argparse
from copy import deepcopy
import json
from pathlib import Path
import struct

from native_s40_check import NativeCheck, require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40strict_dispatch_tag_cli import physical_elf
from native_s40strict_extent_record_cli import MAIN, header_identity

BORROW = """#include <cx/type_traits_core.hpp>
namespace cx::rt::types {
template<class X,class Y> inline constexpr bool allow =
    is_same<remove_cv_t<X>,remove_cv_t<Y>>::value &&
    (!is_const<X>::value || is_const<Y>::value) &&
    is_same<X,typename remove_volatile<X>::type>::value;
}
"""
SIZE = """#include <cstddef>
namespace bytes {
inline constexpr std::size_t limit=static_cast<std::size_t>(-1);
}
"""
OTHER = """namespace flat {
using Width=unsigned long;
inline constexpr Width cap=static_cast<Width>(-1);
}
"""
LIMIT = "_ZN5bytes5limitE"
CAP = "_ZN4flat3capE"
BITS = (1 << 64) - 1


def positives():
    yield "extent", SIZE, [LIMIT]
    yield "local-alias", OTHER, [CAP]
    yield "together", SIZE + OTHER, [LIMIT, CAP]
    yield "borrow", BORROW, []
    yield "rename", BORROW.replace("allow", "can_bind").replace("X", "From").replace("Y", "To"), []
    yield "mixed", "#include <array>\n" + BORROW + SIZE + OTHER + "inline constexpr unsigned small=13u;\n", [LIMIT, CAP]


def negatives():
    for name, old, new in (
        ("two", "-1", "-2"),
        ("no-sign", "-1", "1"),
        ("complement", "-1", "~0u"),
        ("narrow", "-1", "-1u"),
        ("long", "-1", "-1L"),
        ("binary", "-1", "0-1"),
        ("functional", "static_cast<std::size_t>", "std::size_t"),
        ("different-target", "static_cast<std::size_t>", "static_cast<unsigned>"),
        ("c-cast", "static_cast<std::size_t>", "(std::size_t)"),
        ("single-definition", "inline constexpr", "constexpr"),
        ("not-constexpr", "inline constexpr", "inline const"),
        ("grouped", "(-1);", "(-1), another=static_cast<std::size_t>(-1);"),
        ("storage", "inline constexpr", "static inline constexpr"),
        ("overaligned", "inline constexpr", "alignas(32) inline constexpr"),
    ):
        yield name, SIZE.replace(old, new) + MAIN
    yield "escape", SIZE + "auto p=&bytes::limit;\n" + MAIN
    yield "read", SIZE + "std::size_t read(){return bytes::limit;}\n" + MAIN
    yield "convert", SIZE + "int main(){return static_cast<int>(bytes::limit);}\n"
    yield "reference", SIZE + "int main(){auto& n=bytes::limit;return 42;}\n"
    for name, old, new in (
        ("reverse", "!is_const<X>", "!is_const<Y>"),
        ("strengthened", " || ", " && "),
        ("either", " &&", " ||"),
        ("non-negated", "!is_const", "is_const"),
        ("same", "remove_cv_t<Y>", "remove_cv_t<X>"),
        ("different-transform", "remove_cv_t", "remove_cvref_t"),
        ("different-member", "remove_volatile", "remove_const"),
        ("wrong-source", "remove_volatile<X>", "remove_volatile<Y>"),
        ("second-test", "is_same<X,", "is_same<Y,"),
        ("not-const", "is_const<Y>", "is_lvalue_reference<Y>"),
        ("wrong-kind", "inline constexpr bool", "inline constexpr int"),
        ("missing-tail", " &&\n    is_same<X,typename remove_volatile<X>::type>::value", ""),
        ("computation", "is_const<Y>::value", "(is_const<Y>::value && sizeof(X)>0)"),
    ):
        assert old in BORROW
        yield name, BORROW.replace(old, new) + MAIN
    yield "demand", BORROW + "static_assert(cx::rt::types::allow<int,const int>);\n" + MAIN
    yield "formed", BORROW + "int main(){return cx::rt::types::allow<int,int>?42:0;}\n"
    yield "address", BORROW + "auto read=&cx::rt::types::allow<int,int>;\n" + MAIN
    # Keep this independently unsafe when the remaining span declaration
    # and byte projection checks eventually acquire complete proofs.
    yield "span", "#include <span>\nint unsafe(){throw 1;}\n" + MAIN


def check_data(elf, label, expected):
    result = []
    for name in expected:
        (i, symbol), = [(i, s) for i, s in enumerate(elf.syms) if s["symbol"] == name]
        idx = symbol["sectionIndex"]
        sec = elf.sec[idx]
        group, = [j for j, row in enumerate(elf.sec) if row[1] == 17 and row[7] == i]
        require(symbol["type"] == 1 and symbol["binding"] == 2 and symbol["visibility"] == symbol["value"] == 0 and
                symbol["size"] == 8 and elf.names[idx] == ".rodata" and sec[1:3] == (1, 0x202) and sec[8] == 8 and
                elf.content(idx) == b"\xff" * 8 and elf.content(group) == struct.pack("<II", 1, idx), label)
        result.append((i, idx, group))
    return result


def mutate(c, obj, claim, elf, entries):
    key = "inlineExtents"
    count = key + "Verified"
    for case in ("omit", "missing", "duplicate", "count", "bool", "reversed", "remove", "narrow",
                 "local", "oversize", "short", "zero", "budget", "retyped"):
        proof = deepcopy(claim)
        rows = proof[key]
        if case == "omit":
            del proof[key], proof[count]
        elif case == "missing":
            del proof[count]
        elif case == "duplicate":
            rows[1] = dict(rows[0])
        elif case == "count":
            proof[count] = 1
        elif case == "bool":
            rows[0]["bits"] = True
        elif case == "reversed":
            rows[0]["name"] = rows[0]["name"][::-1]
        elif case == "remove":
            rows.pop()
            proof[count] -= 1
        elif case in ("narrow", "local"):
            k = "privateMasks" if case == "local" else "inlineConstants"
            proof[k], proof[k+"Verified"] = proof.pop(key), proof.pop(count)
        elif case == "oversize":
            rows[0]["bits"] += 1
        elif case == "short":
            rows[0]["bits"] >>= 1
        elif case == "zero":
            rows[0]["bits"] = 0
        elif case == "budget":
            proof["constantValueChecks"] = 1
        else:
            proof[count] = 2.0
        require(not physical_elf(obj, proof), case)
    blob = elf.raw
    table = struct.unpack_from("<Q", blob, 40)[0]
    symbols, = [r[4] for r in elf.sec if r[1] == 2]
    (a, idx, grp), (b, other, _) = entries
    data = elf.sec[idx][4]
    head = table + 64*idx
    sym = symbols + 24*a
    target = c.work / "changed.obj"
    for case, pos, fmt, value in (
        ("low", data, "B", 0), ("high", data+7, "B", 0), ("mutable", head+8, "Q", 0x203),
        ("align", head+48, "Q", 4), ("binding", sym+4, "B", 0x11), ("hidden", sym+5, "B", 2),
        ("value", sym+8, "Q", 1), ("width", sym+16, "Q", 4), ("section", sym+6, "H", other),
        ("group", table+64*grp+44, "I", b), ("member", elf.sec[grp][4]+4, "I", other),
        ("comdat", elf.sec[grp][4], "I", 0),
    ):
        changed = bytearray(blob)
        struct.pack_into("<" + fmt, changed, pos, value)
        target.write_bytes(changed)
        require(changed != blob and not physical_elf(target, claim), case)
    # Matching a falsified claim to modified bytes cannot turn -2 into
    # a proved extent sentinel, even when both records agree.
    changed = bytearray(blob)
    changed[data] = 0xfe
    target.write_bytes(changed)
    proof = deepcopy(claim)
    proof[key][0]["bits"] -= 1
    require(not physical_elf(target, proof), "coordinated alteration")


def verify(c, name, source, expected):
    src = c.work / f"{name}.cpp"
    src.write_text(source)
    ordinary = c.compile_source(src, name + "-ordinary", course_object=True)
    obj, report, deps = [src.with_suffix(suffix) for suffix in (".obj", ".safety.jsonl", ".deps.json")]
    c.run(name, [*c.base, "--strict", f"--safety-report={report}", f"--dependency-facts={deps}",
                 "-c", src, "-o", obj], expected=int(expected is None))
    rows = [json.loads(r) for r in report.read_text().splitlines()]
    summary = rows[-1]
    require(summary["kind"] == "summary" and summary["accepted"] is (expected is not None), name)
    if expected is None:
        issues = [r for r in rows if r.get("code") == "CXN0001" and r["unsupported"]]
        require(issues and not obj.exists() and not deps.exists() and not summary["objectBytes"], name)
        if name == "span":
            path = header_identity(c, c.work / "span-ordinary.deps.json", "native_span.hpp")
            first = next(i for i, s in enumerate(path.read_text().splitlines(), 1) if "class span {" in s)
            require(not any(Path(r["file"]).name == path.name and r["line"] < first for r in issues), name)
            require(any(Path(r["file"]) == src for r in issues), name)
        return
    if "type_traits_core" in source:
        header_identity(c, deps, "type_traits_core.hpp")
    after = Elf(obj.read_bytes())
    before = Elf(ordinary.read_bytes())
    data = check_data(after, name, expected)
    check_data(before, name, expected)
    require(summary.get("inlineExtentsVerified", 0) == len(expected) and
            summary.get("inlineExtents", []) == [{"name": label, "bits": BITS} for label in expected] and
            summary["sourceFunctionsChecked"] == summary["machineFunctions"] == 1 and not summary["templateCallChecks"]
            and exact_body(before.function("main", 1), after.function("main", 1)) and physical_elf(obj, summary), name)
    if name == "together":
        mutate(c, obj, summary, after, data)
    c.link_and_run(name + "-ordinary-run", [ordinary])
    c.link_and_run(name + "-strict-run", [obj])


def run(c):
    for name, source, expected in positives():
        verify(c, name, source + MAIN, expected)
    for name, source in negatives():
        verify(c, name, source, None)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cxc", type=Path, required=True)
    p.add_argument("--directory", type=Path, required=True)
    p.add_argument("--runner", type=Path)
    args = p.parse_args()
    check = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    run(check)
    print(f"Strict span inputs, {len(list(positives()))} pairs, {len(list(negatives()))} refusals and 27 mutations")


if __name__ == "__main__":
    main()
