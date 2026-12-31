#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise ordinary Native declaration observations on actual typed translation units."""
import argparse
import hashlib
import json
from pathlib import Path
import re

from native_s40_check import NativeCheck, require


FIXTURES = Path(__file__).resolve().parent / "fixtures/native_observed_declarations"
GROUPS = ("records", "functions", "instances", "calls")


def is_digest(value):
    return isinstance(value, str) and re.fullmatch("[a-f0-9]{64}", value)


def by_name(data, group, name):
    rows = [row for row in data[group] if row["name"] == name]
    require(len(rows) == 1, (group, name, rows))
    return rows[0]


def unique(data, group):
    rows = {r["identity"]: r for r in data[group]}
    require(len(rows) == len(data[group]) and all(is_digest(key) for key in rows), group)
    return rows


def observed(check, label, source, *, exit_code=None, unknown=(), truncated=False):
    path = check.work / (label + ".cpp")
    path.write_text(source)
    report = check.work / (label + ".impact.json")
    obj = check.compile_source(path, name=label, flags=[f"--impact-facts={report}", f"-I{FIXTURES}"])
    root = json.loads(report.read_text())
    require(root["schema"] == "cxc.native-impact-facts.v1" and root["accepted"] is True
            and root["source"] == str(path) and root["target"] == "linux-x64"
            and root["safety"] == "ordinary-native" and root["cxxEdition"] == 29, label)
    data = root["declarationObservations"]
    require(data["schema"] == "cxc.native-observed-declarations.v1" and data["scope"] == "main-file"
            and data["reusable"] is False and data["truncated"] is truncated
            and data["unknown"] == list(unknown), (label, data["unknown"], data["work"]))
    work = data["work"]
    size = sum(len(json.dumps(data[k], separators=(",", ":")).encode()) - 2 for k in GROUPS)
    require(0 < work["nodes"] <= 16384 and 0 <= work["maxDepth"] <= 32
            and 0 <= work["bindings"] <= 4096 and work["rowBytes"] == size <= 512 * 1024
            and work["rows"] == sum(len(unique(data, k)) for k in GROUPS) <= 512, work)
    if exit_code is not None:
        check.link_and_run(label, [obj], expected=exit_code)
    return data


def strip_location(value):
    if isinstance(value, list):
        return [strip_location(v) for v in value]
    if isinstance(value, dict):
        return {k: strip_location(v) for k, v in value.items() if k not in ("line", "column")}
    return value


def packet(data):
    return by_name(data, "records", "::shapes::Packet")


def scores(data):
    target = by_name(data, "functions", "::shapes::score")
    calls = [c for c in data["calls"] if c["callee"] == target["identity"]]
    require(len(calls) == 2 and len(target["defaults"]) == 1, (target, calls))
    return target, calls


def check_owner(check):
    text = (FIXTURES / "owner.cpp").read_text()
    original = observed(check, "baseline", text, exit_code=42)
    require([len(original[k]) for k in GROUPS] == [4, 6, 5, 7], original["work"])
    function = by_name(original, "functions", "::shapes::head")
    tail = by_name(original, "functions", "::shapes::tail")
    box = by_name(original, "records", "::shapes::Box")
    require(function["signature"] == "::shapes::head(T0.0)" and box["kind"] == "class-template"
            and all(is_digest(x["constraintHash"]) for x in (function, tail, box)), (function, tail, box))
    instances = {(x["primary"], x["arguments"]): x for x in original["instances"]}
    for arg, size in (("<int>", 4), ("<long int>", 8)):
        row = by_name(original, "records", box["name"] + arg)
        require(row["size"] == size and row["fields"][0]["type"] == arg[1:-1]
                and row["identity"] == instances[box["identity"], arg]["identity"], row)
        target = instances[function["identity"], arg]["identity"]
        require(sum(c["callee"] == target for c in original["calls"]) == (2 if size == 4 else 1), target)
    score, calls = scores(original)
    default = score["defaults"][0]
    require(default["index"] == 0 and is_digest(default["expressionHash"])
            and calls[0]["writtenArguments"] == 0 and calls[0]["usedDefaults"] == [strip_location(default)]
            and calls[1]["writtenArguments"] == 1 and calls[1]["usedDefaults"] == [], calls)

    # Spelling, position and header changes do not alter the observed identities.
    shifted = observed(check, "shifted", '#include "external.hpp"\n\n' + re.sub(r"\bT\b", "U", text))
    require(shifted["work"]["skipped"] > original["work"]["skipped"]
            and packet(shifted)["line"] == packet(original)["line"] + 2, shifted["work"])
    for group in GROUPS:
        require(strip_location(shifted[group]) == strip_location(original[group]), group)

    # A new default affects only the call which omitted that argument.
    edit = observed(check, "new_default", text.replace("n = 7", "n = 8"), exit_code=43)
    edited, selected = scores(edit)
    require(edited["identity"] == score["identity"] and selected[1] == calls[1]
            and selected[0]["identity"] == calls[0]["identity"]
            and selected[0]["usedDefaults"] != calls[0]["usedDefaults"]
            and selected[0]["usedDefaults"] == [strip_location(edited["defaults"][0])], selected)
    explicit = observed(check, "explicit", text.replace("score()", "score(7)"))
    _, supplied = scores(explicit)
    require(explicit["functions"] == original["functions"] and supplied[0]["identity"] == calls[0]["identity"]
            and supplied[0]["writtenArguments"] == 1 and supplied[0]["usedDefaults"] == [], supplied)

    # An interface's family remains stable. Only its constrained primary and
    # actual specializations change, with no renumbering of other call sites.
    revised = observed(check, "requires_edit", text.replace(">= 4", ">= 3"))
    head = by_name(revised, "functions", "::shapes::head")
    require(function["familyIdentity"] == head["familyIdentity"] and head["constraintHash"] != function["constraintHash"]
            and function["identity"] != head["identity"], head)
    changed = {r["identity"] for r in original["instances"] if r["primary"] == function["identity"]}
    require(set(unique(original, "instances")) - set(unique(revised, "instances")) == changed, changed)
    fresh = unique(revised, "calls")
    for key, before in unique(original, "calls").items():
        require((fresh[key]["callee"] != before["callee"]) == (before["callee"] in changed), before)

    wider = observed(check, "wider", text.replace("unsigned width", "unsigned long width"))
    small, large = packet(original), packet(wider)
    require(small["identity"] == large["identity"] and small["layoutHash"] != large["layoutHash"]
            and (small["size"], small["alignment"], small["fields"][1]["offsetBits"]) == (8, 4, 32)
            and (large["size"], large["alignment"], large["fields"][1]["offsetBits"]) == (16, 8, 64)
            and wider["records"][1:] == original["records"][1:], large)

    source = check.work / "rejected.cpp"
    source.write_text(text.replace(">= 4", ">= 9"))
    target = check.work / "rejected.impact.json"
    check.reject_semantic(source, "no viable function for the call", flags=[f"--impact-facts={target}"])
    require(not target.exists(), "a rejected call published successful impact facts")


def check_layout(check):
    data = observed(check, "layout", (FIXTURES / "layout.cpp").read_text(), exit_code=42)
    flags = by_name(data, "records", "::Flags")
    owner = by_name(data, "records", "::Owner")
    union = by_name(data, "records", "::Choice")
    require([(f["widthBits"], f["offsetBits"]) for f in flags["fields"]] == [(3, 0), (7, 3)], flags)
    require([(f["access"], f["mutable"], f["offsetBits"]) for f in owner["fields"]] ==
            [("protected", False, 0), ("public", False, 64), ("private", True, 128)], owner)
    require(union["union"] is True and union["size"] == 8 and [f["offsetBits"] for f in union["fields"]] == [0, 0], union)
    for row in data["records"]:
        body = {key: row[key] for key in ("size", "alignment", "union", "pack", "alignmentRequest", "packed", "fields")}
        wire = json.dumps(body, separators=(",", ":"))
        require(hashlib.sha256(("layout-v1:" + wire[1:-1]).encode()).hexdigest() == row["layoutHash"], row)
    unused = observed(check, "unused", (FIXTURES / "unused.cpp").read_text(),
                      unknown=("unavailable-or-derived-layout",))
    dormant = by_name(unused, "records", "::NotMeasured")
    require(dormant["layoutHash"] is None and "size" not in dormant, dormant)


def check_limits(check):
    def fields(n):
        return "struct Wide {" + "".join(f"int x{i};" for i in range(n)) + "};\nint bytes(){return sizeof(Wide);}\n"

    boundary = observed(check, "fields128", fields(128))
    require(len(by_name(boundary, "records", "::Wide")["fields"]) == 128, boundary["work"])
    overflow = observed(check, "fields129", fields(129), unknown=("observation-budget",), truncated=True)
    require(not overflow["records"], "partially measured layout was published")
    limit = {"unknown": ("observation-budget",), "truncated": True}
    deep = "int depth(){return " + "(" * 34 + "9" + ")" * 34 + ";}\n"
    require(observed(check, "depth", deep, **limit)["work"]["maxDepth"] == 32, "depth")
    nodes = observed(check, "nodes", ";\n" * 16385 + "int tail(){return 1;}\n", **limit)
    require(nodes["work"]["nodes"] == 16384 and not nodes["functions"], nodes["work"])
    rows = observed(check, "rows", "".join(f"int fn{i}();\n" for i in range(513)), **limit)
    require(len(rows["functions"]) == 512 and rows["functions"][-1]["name"] == "::fn511", rows["work"])
    # Force the last record across the byte cap while all other limits allow it.
    members = "".join(f"long m{i};" for i in range(128))
    source = "".join(f"struct R{i}{{{members}}};\n" for i in range(26))
    source += "int sample(){return 0" + "".join(f"+sizeof(R{i})" for i in range(26)) + ";}\n"
    reports = observed(check, "bytes", source, **limit)
    require(490 * 1024 < reports["work"]["rowBytes"] and len(reports["records"]) == 25
            and all(len(row["fields"]) == 128 for row in reports["records"]), reports["work"])


def check_default_size(check):
    # The same sizeof spelling has a new typed value. Only the omitted
    # argument observes this fact even though both calls resolve to width.
    text = (FIXTURES / "default_size.cpp").read_text()
    small = observed(check, "shape4", text, exit_code=42)
    large = observed(check, "shape8", text.replace("unsigned value", "long value"), exit_code=46)
    require([by_name(d, "records", "::Shape")["size"] for d in (small, large)] == [4, 8], "Shape")
    require(small["calls"][1] == large["calls"][1]
            and small["calls"][0]["identity"] == large["calls"][0]["identity"]
            and small["calls"][0]["usedDefaults"] != large["calls"][0]["usedDefaults"], "sizeof(Shape)")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check_owner(check)
    check_layout(check)
    check_default_size(check)
    check_limits(check)
    print("ordinary Native declaration observations accepted")


if __name__ == "__main__":
    main()
