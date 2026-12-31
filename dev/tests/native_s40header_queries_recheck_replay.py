#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Read a full recheck + boundary pair, without executing its recorded commands."""

import argparse
import json
from pathlib import Path, PurePosixPath
import struct

from native_s40_check import require
from native_s40header_queries_recheck_cli import read, sha
from native_s40header_queries_replay import bmi_image, digest


def checked_round(directory, argv, index, reused):
    folder = directory / f"round{index}"
    receipt, deps, module, diag = (read(folder / f"{f}.json") for f in
                                   ("recheck", "dependencies", "module", "diagnostics"))
    obj = folder / "unit.o"
    target = argv[argv.index("-o") + 1]
    source = argv[argv.index("-c") + 1]
    require(receipt["schema"] == "cxc.native-ordinary-recheck.v1" and receipt["reusable"] is False and
            receipt["round"] == index and receipt["semanticRechecked"] is True and
            receipt["objectReused"] is reused and receipt["lowered"] is not reused and
            receipt["generated"] is not reused and receipt["objectSha256"] == sha(obj), folder)
    require(argv[-2:] == ["--module-recheck-private=" + receipt["name"],
                         "--module-recheck-facts=" + str(PurePosixPath(target).with_name("recheck.json"))], argv)
    for item in (deps, module, receipt):
        require(item["object"] == target and item["target"] == "linux-x64" and
                item["objectBytes"] == obj.stat().st_size, folder)
    require(deps["complete"] and diag["complete"] and not diag["diagnosticCount"] and module["validatedBmi"]
            and all(r["accepted"] and r["source"] == source for r in (diag, module, deps)), folder)
    if receipt["eligible"]:
        source_ = PurePosixPath(receipt["source"])
        matches = [i for i in deps["inputs"] if i["path"] == str(source_)]
        require(len(matches) == 1 and matches[0]["sha256"] == receipt["sourceSha256"], folder)
    return receipt


def compare(directory, summary, reuse, rejected):
    command = read(directory / "command.json")
    argv = command["argv"]
    require("--module-ordinary" in argv and command["stdout"] == "cxc ordinary recheck ready\n", command)
    first = checked_round(directory, argv, 1, False)
    require(first["baselineObjectSha256"] == first["objectSha256"], directory)
    files = ["unit.o", "module.json", "dependencies.json", "recheck.json"]
    if rejected:
        require(command["rc"] == 1 and summary == {"refused": rejected} and rejected in (directory / "stderr").read_text()
                and not (directory / "round2").exists(), directory)
        for name in files:
            require(sha(directory / name) == sha(directory / "round1" / name), name)
        return
    fresh = read(directory.parent / f"{directory.name}-clean.json")
    require(command["rc"] == fresh["rc"] == 0 and command["stdin"] == "2\n" and fresh["argv"] == argv[:-2], directory)
    second = checked_round(directory, argv, 2, reuse)
    require(second["baselineObjectSha256"] == first["objectSha256"], directory)
    for name in [*files, "diagnostics.json"]:
        require(sha(directory / name) == sha(directory / "round2" / name), directory / name)
    require(summary == {"reason": second["reason"], "objectReused": reuse, "cleanEqual": True,
                        "objectChanged": first["objectSha256"] != second["objectSha256"],
                        "bytes": second["objectBytes"]}, summary)
    if reuse:
        require(first["eligible"] and second["eligible"] and second["reason"] == "isolated-private-literal"
                and first["literal"] != second["literal"] and first["sourceSha256"] != second["sourceSha256"], directory)
        for field in ("name", "unit", "source", "offset", "maskedSourceSha256", "maskedParserSha256",
                      "inputsSha256", "includeProbesSha256", "objectSha256"):
            require(first[field] == second[field], field)


def product(root):
    # Reconstruct both generations of the direct input BMIs from actual
    # downstream bytes, including the old cx.regex BMI no longer on disk.
    directory = root / "logging.filter"
    require(sha(directory / "unit.bmi") == sha(directory / "round2/unit.bmi") != sha(directory / "round1/unit.bmi"),
            "downstream BMI")
    interfaces = [read(root / label / "module.json") for label in ("core", "logging", "regex", "logging.filter")]
    current = (root / "support/regex.cppm").read_bytes()
    previous = None
    for i, literal in enumerate((b"61", b"63"), 1):
        folder = directory / f"round{i}"
        proof = read(folder / "recheck.json")
        offset = proof["offset"]
        source = current[:offset] + literal + current[offset + 2:]
        masked = current[:offset] + bytes(2) + current[offset + 2:]
        require(current[offset:offset+2] == b"63" and proof["literal"] == literal.decode() and
                proof["name"] == "cx_s40_regex_impl" and proof["unit"] == 3 and
                proof["sourceSha256"] == digest(source) and proof["maskedSourceSha256"] == digest(masked), proof)
        bmi = (folder / "unit.bmi").read_bytes()
        units = []
        header = struct.unpack_from("<4I", bmi, 8)
        require(header in ((1, 29, 0, 4), (1, 29, 1, 4)), header)
        data = {"cxxEdition": 29, "exceptions": bool(header[2]), "units": units}
        for interface in interfaces:
            start = len(bmi_image(data, interfaces[:len(units)])) - 32
            pos = start + 12 + len(interface["module"].encode()) + len(interface["source"].encode())
            imports = [{"module": edge["name"], "reexport": edge["reexport"]} for edge in interface["imports"]]
            units.append({"module": interface["module"], "source": interface["source"],
                          "tokenDigest": bmi[pos:pos+64].decode("ascii"), "imports": imports})
        require(bmi == bmi_image(data, interfaces), "re-encoded interfaces")
        deps = read(folder / "dependencies.json")
        inputs = {x["path"]: x for x in deps["inputs"]}
        for k in (1, 2):
            direct = bmi_image(dict(data, units=[units[0], units[k]]), [interfaces[0], interfaces[k]])
            path = interfaces[k]["bmi"]
            require(inputs[path]["sha256"] == digest(direct) and inputs[path]["bytes"] == len(direct), path)
        if previous:
            before, old_units, probes = previous
            changed = {path for path in inputs if inputs[path] != before[path]}
            require(before.keys() == inputs.keys() and deps["includeProbes"] == probes and
                    changed == {interfaces[2]["source"], interfaces[2]["bmi"]}, changed)
            require(old_units[:2] == units[:2] and old_units[2] != units[2] and old_units[3] == units[3], units)
        previous = inputs, units, deps["includeProbes"]
    return {"changed": sorted(changed), "inputs": len(inputs), "probes": len(deps["includeProbes"]),
            "attempts": deps["probeAttempts"], "exports": len(interfaces[-1]["exports"]),
            "objectSha256": sha(directory / "unit.o")}


def run(root, name, expected):
    link = read(root / f"{name}-link.json")
    proof = read(root / f"{name}.proof.json")["proof"]
    execution = read(root / f"{name}-run.json")
    image = root / f"{name}.app"
    require(proof["linker"] == "cxclinker" and proof["accepted"] and proof["target"] == "linux-x86_64"
            and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"] == image.stat().st_size
            and link["rc"] == 0 and link["argv"][-1] == execution["argv"][-1]
            and PurePosixPath(execution["argv"][-1]).name == image.name and execution["rc"] == expected, name)


def verify(recheck, boundary):
    tests = {"unused", "other", "called", "constant", "changed-client", "exported", "unsigned", "uninstantiated",
             "changed-both", "macro", "width", "unchanged", "stale", "interrupted", "cx.logging.filter"}
    edges = {"stable", "shadow", "macro", "replace-header", "replace-source", "public", "corrupt", "hidden"}
    rejected = {"corrupt": "invalid ordinary module BMI", "stale": "ordinary module source differs",
                "interrupted": "second-round marker"}
    for folder, keys in ((recheck, tests), (boundary, edges)):
        summary = read(folder / "summary.json")
        require(summary.keys() == keys, folder)
        for key in sorted(keys):
            name = "logging.filter" if key == "cx.logging.filter" else key
            if folder == boundary:
                name = ("constant" if key == "hidden" else key) + "-client"
            compare(folder / name, summary[key], key in {"unused", "other", "cx.logging.filter", "stable"},
                    rejected.get(key))
    for index in ("alias", *(f"conflict-{n}" for n in range(4))):
        require(read(recheck / f"{index}.json")["rc"] == 1, index)
    for key, expected in {"unused": 42, "called": 73, "constant": 42, "changed-client": 43}.items():
        for suffix in ("current", "reference"):
            run(recheck, f"{key}-{suffix}", expected)
    for key, expected in {"hidden-old": 41, "hidden-new": 42, "macro-actual": 48, "shadow-actual": 47}.items():
        run(boundary, key, expected)
    return product(recheck)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--recheck", type=Path, required=True)
    parser.add_argument("--boundary", type=Path, required=True)
    args = parser.parse_args()
    print(json.dumps(verify(args.recheck, args.boundary), indent=2))
