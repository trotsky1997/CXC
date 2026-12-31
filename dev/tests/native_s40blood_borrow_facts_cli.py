#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check local borrow provenance and scope boundaries on the selected Native SDK."""
import argparse
import json
from pathlib import Path

from native_s40_check import NativeCheck, ROOT, require


def validate(source, report):
    facts = report["borrowFacts"]
    require(report["accepted"] and report["safety"] == "ordinary-native" and
            report["columnUnit"] == "byte" and report["source"] == str(source) and
            facts["schema"] == "cxc.native-borrow-facts.v1" and
            facts["scope"] == "local-array-views-v1" and facts["truncated"] is False, source)
    entities = {row["id"]: row for row in report["entities"]}
    declared = {row["entityId"]: row for row in report["declarations"] if row["file"] == str(source)}
    types = {row["id"]: row for row in report["types"]}
    lines = source.read_bytes().splitlines()

    def point(at, spelling):
        require(at["file"] == str(source), at)
        line, col = at["line"], at["column"]
        require(1 <= line <= len(lines) and col > 0 and
                lines[line - 1][col - 1:].startswith(spelling.encode("ascii")), (at, spelling))
        return line

    def name(index, entity_kind, type_kind):
        item = entities[index]
        require(item["kind"] == entity_kind and index in declared and
                types[item["typeId"]]["kind"] == type_kind, item)
        return item["name"]

    observations = []
    for row in facts["observations"]:
        function = name(row["functionId"], "function", "function")
        view = name(row["viewId"], "variable", "class")
        owner = name(row["ownerId"], "variable", "array")
        require(row["viewKind"] == ("basic_string_view" if view == "text" else "span"), row)
        decl = declared[row["ownerId"]]
        require(all(row["origin"][k] == decl[k] for k in ("file", "line", "column")), row)
        origin = point(row["origin"], owner)
        binding = point(row["borrow"], view)
        end = point(row["ownerEnd"], "}")
        last = point(row["lastUse"], view) if row["lastUse"] else None
        require((last is None) == (row["reads"] == 0 and row["issue"] != "escaping-local-view"), row)
        marker = "3" if row["issue"] == "extent-exceeds-storage" else view
        violation = point(row["violation"], marker) if row["violation"] else None
        observations.append((function, origin, binding, end, last, row["ownerBound"], row["extent"],
                             row["reads"], row["issue"], violation))
    unknown = [(name(x["functionId"], "function", "function"), x["reason"], x["point"]["line"])
               for x in facts["unknown"]]
    return observations, unknown


def cases(check):
    header = check.sysroot / "usr/lib/cxc/freestanding-headers/include"
    required = [header / name for name in ("span", "string_view", "cx/native_span.hpp", "cx/native_string_view.hpp")]

    def compile_case(case, expected, unknown=()):
        source = ROOT / "dev/tests/fixtures/native_borrow_facts" / (case + ".cpp")
        typed = check.work / (case + ".typed.json")
        obj = check.compile_source(source, required=required, flags=[f"--typed-facts={typed}"])
        observations, issues = validate(source, json.loads(typed.read_text()))
        require(observations == expected and issues == list(unknown), (case, observations, issues))
        return obj

    return compile_case


def check_escape(check):
    obj = cases(check)("escape", [
        ("returned_character", 6, 7, 9, 8, 3, 2, 1, "escaping-element-reference", 8),
        ("returned_view", 12, 13, 15, 14, 2, 2, 0, "escaping-local-view", 14),
        ("copied_value", 18, 19, 21, 20, 2, 2, 1, None, None),
    ])
    check.link_and_run("copied", [obj])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    compile_case = cases(check)
    # Function, owner declaration, binding, owner end, last use, bound,
    # requested length, reads, first issue, location of that first issue.
    live = compile_case("live", [
        ("last_character", 6, 7, 10, 9, 4, 3, 2, None, None),
        ("rebind", 16, 17, 19, 18, 2, 2, 1, None, None),
        ("rebind", 13, 20, 22, 21, 2, 2, 1, None, None),
        ("inner_view", 25, 27, 31, 28, 2, 2, 1, None, None),
    ])
    check.link_and_run("borrow", [live])
    compile_case("hazards", [
        ("expired_text", 9, 10, 12, 13, 4, 3, 2, "read-after-scope", 13),
        ("expired_slice", 17, 18, 24, None, 2, 2, 0, None, None),
        ("expired_slice", 20, 21, 22, 23, 2, 2, 1, "read-after-scope", 23),
        ("too_long", 27, 28, 30, 29, 2, 3, 1, "extent-exceeds-storage", 28),
        ("past_end", 33, 34, 37, 36, 4, 3, 2, "index-out-of-range", 35),
        ("empty", 40, 41, 43, 42, 1, 0, 1, "index-out-of-range", 42),
    ])
    compile_case("unknown", [
        ("independent", 32, 33, 35, 34, 1, 1, 1, None, None),
    ], [
        ("branch", "control-flow", 9), ("dynamic_index", "dynamic-index", 16),
        ("dynamic_count", "dynamic-extent", 21), ("pointer", "untracked-storage", 26),
    ])
    check_escape(check)
    print("local array view observations and conservative boundaries passed")


if __name__ == "__main__":
    main()
