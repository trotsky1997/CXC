#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Observe ownership transfer, invalidation and bounded direct reads on the selected Native SDK."""
import argparse
import json
from pathlib import Path

from native_s40_check import NativeCheck, ROOT, require


# Owner name, field, length, declaration, binding, current holder end,
# last use in caller, storage event and line, issue and first violation.
EXPIRED = "read-after-scope"
POSSIBLE = "read-after-possible-invalidation"
CASES = {
    "owners": {
        "kept_by_vector": ("values", "", 2, 8, 9, 12, 11, "move-construction", 10, None, None),
        "moved_out": ("values", "", 1, 18, 19, 23, 22, "move-assignment", 20, None, None),
        "copied_source": ("source", "", 2, 26, 27, 32, 31, "copy-construction", 29, None, None),
        "cast_only": ("values", "", 2, 35, 36, 40, 39, None, None, None, None),
        "distinct_fields": ("values", "left", 3, 44, 47, 52, 51, None, None, None, None),
        "distinct_objects": ("first", "left", 2, 55, 59, 62, 61, None, None, None, None),
        "copied_element": ("values", "", 1, 65, 66, 70, 67, "clear", 68, None, None),
        "direct_reader": ("source", "", 2, 75, 76, 78, 77, None, None, None, None),
    },
    "owner_hazards": {
        "destroyed_string": ("source", "", 3, 9, 10, 13, 14, "move-construction", 12, EXPIRED, 14),
        "destroyed_vector": ("values", "", 2, 18, 19, 22, 23, "move-construction", 21, EXPIRED, 23),
        "same_field": ("values", "left", 3, 28, 31, 34, 35, "move-construction", 33, EXPIRED, 35),
        "replaced_destination": ("destination", "", 1, 40, 41, 44, 43, "replace", 42, POSSIBLE, 43),
        "invalidated": ("values", "", 2, 47, 48, 51, 50, "clear", 49, "read-after-clear", 50),
        "may_grow": ("values", "", 1, 54, 55, 58, 57, "push_back", 56, POSSIBLE, 57),
        "may_reserve": ("source", "", 2, 61, 62, 65, 64, "reserve", 63, POSSIBLE, 64),
        "downstream": ("values", "", 2, 70, 71, 73, 72, None, None, "index-out-of-range", 67),
        "local_return": ("source", "", 4, 77, 78, 81, 80, "assign", 79, POSSIBLE, 75),
    },
    "owner_unknown": {
        "retained": ("values", "", 2, 46, 47, 49, 48, None, None, None, None),
    },
}
READERS = {
    "direct_reader": [("relay", 77, 73), ("first_character", 73, 72)],
    "downstream": [("relay", 72, 68), ("third", 68, 67)],
    "local_return": [("first", 80, 75)],
}
UNKNOWN = {
    "no_body": ("untracked-reader", 10),
    "mix": ("untracked-extent", 16),
    "recursion": ("recursive-reader", 20),
    "limit": ("reader-limit", 28),
    "unknown_effect": ("untracked-effect", 41),
}


def verify(source, report):
    data = report["borrowFacts"]
    require(report["accepted"] and report["source"] == str(source) and report["safety"] == "ordinary-native"
            and data["schema"] == "cxc.native-borrow-facts.v1" and data["scope"] == "local-storage-views-v1"
            and not data["truncated"], source)
    local = {d["entityId"]: d for d in report["declarations"] if d["file"] == str(source)}
    entities = {e["id"]: e for e in report["entities"]}
    lines = source.read_bytes().splitlines()

    def name(index, kind="variable"):
        if not index:
            return ""
        require(index in local and entities[index]["kind"] == kind, index)
        return entities[index]["name"]

    def line(point, spelling=""):
        if point is None:
            return None
        row, col = point["line"], point["column"]
        require(point["file"] == str(source) and 0 < row <= len(lines) and 0 < col <= len(lines[row - 1])
                and lines[row - 1][col - 1:].startswith(spelling.encode("ascii")), point)
        return row

    # The included SDK can itself contain unmodelled view constructions.
    # Scope this comparison to declarations in the test source.
    unknown = {name(r["functionId"], "function"): (r["reason"], line(r["point"]))
               for r in data["unknown"] if r["functionId"] in local}
    require(unknown == (UNKNOWN if source.stem == "owner_unknown" else {}), unknown)
    rows = {}
    for r in data["observations"]:
        if r["functionId"] not in local:
            continue
        function = name(r["functionId"], "function")
        owner = name(r["ownerId"])
        field = name(r["ownerFieldId"])
        view = name(r["viewId"])
        require(function not in rows and r["reads"] == 1 and r["extent"] == r["ownerBound"], r)
        require(r["storageKind"] == ("vector" if view == "slice" else "basic_string"), r)
        require(all(r["origin"][key] == local[r["ownerId"]][key] for key in ("file", "line", "column")), r)
        changes = r["changes"]
        require(len(changes) <= 1, changes)
        operation, when = None, None
        if changes:
            change = changes[0]
            operation, when = change["operation"], line(change["point"])
            if operation.startswith("move-"):
                require(name(change["toId"]) == "destination" and change["toId"] == r["holderId"]
                        and change["toFieldId"] == r["holderFieldId"] == 0, change)
            elif operation == "copy-construction":
                require(name(change["toId"]) == "copy" and change["toId"] != r["holderId"], change)
        if not operation or not operation.startswith("move-"):
            require((r["holderId"], r["holderFieldId"]) == (r["ownerId"], r["ownerFieldId"]), r)
        calls = [(name(x["calleeId"], "function"), line(x["call"]), line(x["access"]))
                 for x in r.get("readerCalls", [])]
        require(calls == READERS.get(function, []), (function, calls))
        rows[function] = (owner, field, r["extent"], line(r["origin"], owner), line(r["borrow"], view),
                          line(r["ownerEnd"], "}"), line(r["lastUse"]), operation, when,
                          r["issue"], line(r["violation"]))
    require(rows == CASES[source.stem], rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    sdk = check.sysroot / "usr/lib/cxc"
    required = [sdk / ("freestanding-" + component) / "include" / path for component, names in (
        ("string", ["string", "cx/native_char_string.hpp"]),
        ("vector", ["vector", "cx/native_vector.hpp"]),
        ("headers", ["utility", "span", "string_view", "cx/native_span.hpp", "cx/native_string_view.hpp"]),
    ) for path in names]
    for case in CASES:
        source = ROOT / "dev/tests/fixtures/native_borrow_facts" / (case + ".cpp")
        typed = check.work / (case + ".typed.json")
        obj = check.compile_source(source, required=required, flags=[f"--typed-facts={typed}"])
        verify(source, json.loads(typed.read_text()))
        if case == "owners":
            check.link_and_run("owners-live", [obj])
    print("ownership transfers, distinct fields and direct reader observations passed")


if __name__ == "__main__":
    main()
