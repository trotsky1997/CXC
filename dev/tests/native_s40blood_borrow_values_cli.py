#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Inspect Native temporary lifetimes, guarded dynamic indices and enum switches."""
import argparse
import json
from pathlib import Path

from native_s40_check import NativeCheck, ROOT, require


CASES = ("checked", "temporary", "bad_checks", "enum_checks")
UNSAFE = "possible-index-out-of-range"
EXPIRED = "read-after-temporary"
# Identity, original bound, extent, declaration, binding, end, last use,
# issue and actual violating expression. Unnamed temporaries have no object ID.
ROWS = {
    "checked": [
        ("checked_span", "values", 2, 2, 7, 8, 11, 10, None, None),
        ("checked_text", "kept", 2, 2, 13, 14, 20, 16, None, None),
        ("checked_vector", "kept", 3, 3, 22, 23, 26, 25, None, None),
        ("inclusive", "bytes", 4, 3, 28, 29, 32, 30, None, None),
        ("promoted_index", "values", 2, 2, 34, 35, 38, 37, None, None),
    ],
    "temporary": [
        ("expired_string", None, 3, 3, 8, 8, None, 9, EXPIRED, 9),
        ("expired_vector", None, 2, 2, 12, 12, None, 13, EXPIRED, 13),
        ("borrowed_bytes", None, 3, 2, 16, 16, None, 17, EXPIRED, 17),
        ("temporary_reader", None, 2, 2, 21, 21, None, 22, EXPIRED, 19),
        ("rebound", None, 3, 3, 25, 25, None, None, None, None),
        ("rebound", "bytes", 4, 3, 26, 27, 29, 28, None, None),
        ("ended_reference", "kept", 3, 3, 33, 34, 35, 36, "read-after-scope", 36),
    ],
    "bad_checks": [
        ("off_by_one", "values", 2, 2, 7, 8, 11, 10, UNSAFE, 10),
        ("wrong_constant", "bytes", 3, 2, 13, 14, 17, 15, UNSAFE, 15),
    ],
}
GUARDS = {
    "checked_span": (9, "slice.size", 2, "unsigned-type"),
    "checked_text": (15, "text.size", 2, "signed-comparison"),
    "checked_vector": (24, "slice.size", 3, "signed-comparison"),
    "inclusive": (30, "2", 3, "unsigned-type"),
    "promoted_index": (36, "slice.size", 2, "unsigned-conversion"),
    "off_by_one": (9, "slice.size", 3, "unsigned-type"),
    "wrong_constant": (15, "3", 3, "unsigned-type"),
}
UNKNOWN = [
    ("wrong_object", "untracked-upper-bound", 22),
    ("wrong_variable", "untracked-upper-bound", 28),
    ("modified", "control-flow", 34),
    ("ignored_sign", "untracked-lower-bound", 41),
    ("no_lower_bound", "untracked-lower-bound", 47),
]


def switches(coverage, name, line):
    domains = {
        "State": (2, [("cold", -3), ("working", 4), ("alias", 4), ("done", 5), ("broken", 6)]),
        "Other": (26, [("cold", -3), ("done", 5), ("broken", 6)]),
        "Byte": (39, [("low", 0), ("high", 255)]),
    }
    actual = []
    for s in coverage["switches"]:
        function = name(s["functionId"], "function")
        enum = s["enumName"]
        start = line(s["switch"], "switch")
        require(line(s["condition"]) == start, s)
        if s["unknown"]:
            require(function == "opaque" and start == 48 and enum == "Opaque" and
                    s["unknown"] == "untracked-enum-domain" and "issue" not in s, s)
            actual.append("opaque")
            continue
        origin, constants = domains[enum]
        require(line(s["enumOrigin"], "enum") == origin, s)
        members, cases, missing = [], [], []
        for item in s["enumerators"]:
            require(line(item["declaration"], item["name"]) == origin, item)
            members.append((item["name"], int(item["valueBits"])))
            cases.append(line(item["case"], "case"))
            if item["missing"]:
                missing.append(item["name"])
        require(members == [(k, v % (1 << 64)) for k, v in constants], members)
        require(s["issue"] == ("missing-enumerator" if missing else None), s)
        actual.append((function, enum, start, line(s["default"], "default"), cases, missing))
    require(actual == [
        ("initial", "State", 4, None, [5, 6, 6, 7, None], ["broken"]),
        ("completed", "State", 12, None, [13, 14, 14, 15, 16], []),
        ("handled", "State", 21, 23, [None, 22, 22, None, None], []),
        ("nested", "State", 28, None, [29, 30, 30, 35, None], ["broken"]),
        ("nested", "Other", 31, 33, [None, None, 32], []),
        ("promoted", "Byte", 41, None, [None, 42], ["low"]),
        "opaque",
    ], actual)


def verify(source, report):
    b = report["borrowFacts"]
    coverage = b["enumCoverage"]
    require(report["accepted"] and report["safety"] == "ordinary-native" and report["source"] == str(source)
            and report["columnUnit"] == "byte" and b["schema"] == "cxc.native-borrow-facts.v1"
            and not b["truncated"] and not coverage["truncated"], source)
    names = {e["id"]: e for e in report["entities"]}
    local = {d["entityId"] for d in report["declarations"] if d["file"] == str(source)}
    lines = source.read_bytes().splitlines()

    def name(index, kind):
        entity = names[index]
        require(entity["kind"] == kind, entity)
        return entity["name"]

    def line(point, token=""):
        if point is None:
            return None
        row, col = point["line"], point["column"]
        require(point["file"] == str(source) and 0 < row <= len(lines) and 0 < col <= len(lines[row - 1])
                and lines[row - 1][col - 1:].startswith(token.encode("ascii")), (point, token))
        return row

    unknown = [(name(r["functionId"], "function"), r["reason"], line(r["point"]))
               for r in b["unknown"] if r["functionId"] in local]
    require(unknown == (UNKNOWN if source.stem == "bad_checks" else []), unknown)
    if source.stem == "enum_checks":
        require(not b["observations"], b["observations"])
        switches(coverage, name, line)
        return
    rows = []
    for r in b["observations"]:
        if r["functionId"] not in local:
            continue
        function = name(r["functionId"], "function")
        view = name(r["viewId"], "variable")
        owner = name(r["ownerId"], "variable") if r["ownerId"] else None
        origin = line(r["origin"], owner or "std::")
        if owner in (None, "kept"):
            temp = r["temporary"]
            require(name(temp["constructorId"], "function") == "<constructor>" and
                    line(temp["expression"], "std::") == origin and r["holderId"] == r["ownerId"] and
                    temp["lifetimeEnd"] == ("reference-scope" if owner else "full-expression"), r)
            require(any(x["entityId"] == temp["constructorId"] and x["valueCategory"] == "prvalue"
                        and all(x[k] == temp["expression"][k] for k in ("file", "line", "column"))
                        for x in report["expressions"]), temp)
        else:
            require("temporary" not in r, r)
        use = line(r["lastUse"], "read" if function == "temporary_reader" else view)
        require(r["reads"] == int(use is not None), r)
        if function == "temporary_reader":
            edge, = r["readerCalls"]
            require(name(edge["calleeId"], "function") == "read" and line(edge["call"], "read") == 22
                    and line(edge["access"], "input.back") == 19, edge)
        if function in GUARDS:
            guard, limit, upper, lower = GUARDS[function]
            proof = r["checkedIndex"]
            fits = upper <= r["extent"]
            require(name(proof["parameterId"], "parameter") == "pos" and
                    line(proof["condition"], "pos") == line(proof["bound"], limit) == guard and
                    line(proof["expression"], "pos") == use and proof["upperExclusive"] == upper and
                    proof["nonnegativeBy"] == lower and proof["fits"] is fits and
                    proof["counterexample"] == (None if fits else r["extent"]), proof)
            if not fits:
                require(r["violation"] == proof["expression"], r)
        else:
            require("checkedIndex" not in r, r)
        rows.append((function, owner, r["ownerBound"], r["extent"], origin, line(r["borrow"], view),
                     line(r["ownerEnd"], "}"), use, r["issue"], line(r["violation"])))
    require(rows == ROWS[source.stem], rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    sdk = check.sysroot / "usr/lib/cxc"
    for case in CASES:
        source = ROOT / "dev/tests/fixtures/native_borrow_facts" / (case + ".cpp")
        typed = check.work / (case + ".typed.json")
        required = []
        if case != "enum_checks":
            required.extend(sdk / "freestanding-headers/include" / h for h in
                            ("span", "string_view", "cx/native_span.hpp", "cx/native_string_view.hpp"))
        if case in ("temporary", "checked"):
            required.extend(sdk / ("freestanding-" + group) / "include" / header
                            for group, header in (("string", "string"), ("string", "cx/native_char_string.hpp"),
                                                  ("vector", "vector"), ("vector", "cx/native_vector.hpp")))
        obj = check.compile_source(source, required=required, flags=[f"--typed-facts={typed}"])
        verify(source, json.loads(typed.read_bytes()))
        if case in ("checked", "enum_checks"):
            check.link_and_run(case + "-live", [obj])
    print("temporary lifetimes, guarded indices and enum switch observations passed")


if __name__ == "__main__":
    main()
