#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""One-process Strict forwarding: reference identity, source edges and rollback."""

import argparse
import json
import sys
from pathlib import Path

from native_s40_check import ROOT, NativeCheck, require

sys.path.insert(0, str(ROOT / "sdk"))
import native_self_bootstrap as sdk


def main():
    arg = argparse.ArgumentParser(description=__doc__)
    arg.add_argument("--cxc", type=Path, required=True)
    arg.add_argument("--directory", type=Path, required=True)
    a = arg.parse_args()
    c = NativeCheck(a.cxc, a.directory, edition=29)
    src = ROOT / "dev/src"
    sources = ("native/target.cpp", "target/target.cpp")
    headers = ("native/target.h", "target/target.h", "target_model.h",
               "target_model_records.h", "target_model_target.h")
    files = {path: (src / path).read_text() for path in sources + headers}
    test = c.work / "dev/src"
    dirs = [c.work / name for name in ("caller", "provider")]
    for folder in dirs:
        folder.mkdir()
    outputs = [d / f for d in dirs for f in ("unit.obj", "diagnostics.json", "safety.jsonl", "dependencies.json")]
    caller, provider = [test / k for k in sources]
    base = sdk.base_command(c.compiler, c.sysroot, "freestanding-runtime")
    built = sdk.compile_command(base, c.work, dict(flags=[], source=str(caller)), dirs[0], True,
                                provider=(str(provider), dirs[1]))

    def write(data):
        for k, text in data.items():
            path = test / k
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text)

    def snapshot():
        return [(p.stat().st_ino, p.read_bytes()) for p in outputs]

    def success(name, data):
        write(data)
        c.run(name, built, 0)
        for d, role in zip(dirs, ("caller", "parser")):
            policy, summary = sdk.strict_safety(d / "safety.jsonl")
            dep = json.loads((d / "dependencies.json").read_bytes())
            diag = json.loads((d / "diagnostics.json").read_bytes())
            require(summary["parserUnitRole"] == role and
                    sdk.checked_evidence(policy, summary, diag, dep, dep["source"], d / "unit.obj"), name)

    def failure(name, cmd, message=""):
        before = snapshot()
        r = c.run(name, cmd, 1)
        require(message in r.stderr.decode() and snapshot() == before, name)
        require(all(len(list(d.iterdir())) == 4 for d in dirs), name + " staging leak")

    def edit(name, original, replacement):
        require(files[name].count(original) == 1, original)
        return {**files, name: files[name].replace(original, replacement)}

    renamed = {k: (v.replace("namespace native", "namespace consumer")
                    .replace("parse_target(", "inspect(").replace("namespace target {", "namespace producer {")
                    .replace("bool parse(", "bool decode(").replace("target::parse(", "producer::decode("))
               for k, v in files.items()}
    success("renamed", renamed)
    success("original", files)
    # Standalone refusals intentionally publish diagnostics and a negative safety report.
    standalone = c.work / "isolated"
    standalone.mkdir()
    solo = [v.replace(str(dirs[0]), str(standalone)) for v in built if not v.startswith("--strict-provider")]
    r = c.run("standalone", solo, 1)
    require(b"CXN0001" in r.stderr and not (standalone / "unit.obj").exists()
            and not (standalone / "dependencies.json").exists(), "isolated caller")
    require(json.loads((standalone / "safety.jsonl").read_bytes().splitlines()[-1])["accepted"] is False,
            "expected standalone refusal report")
    failure("no-provider-dir", [v for v in built if not v.startswith("--strict-provider-dir=")])
    # --safety-report implies Strict even without an explicit mode.
    failure("ordinary", [v for v in built if v != "--strict" and not v.startswith("--safety-report=")])
    failure("optimized", ["-O1" if v == "-O0" else v for v in built])
    failure("duplicate", [*built, "--strict-provider=" + str(provider)])
    failure("same-file", [v.replace(str(provider), str(caller)) for v in built])
    failure("same-directory", [v.replace(str(dirs[1]), str(dirs[0])) for v in built])
    failure("cross-output", [str(outputs[5]) if v == str(outputs[0]) else v for v in built])
    failure("cross-input", [("--safety-report=" + str(provider)) if v.startswith("--safety-report=")
                            else v for v in built])
    require(provider.read_text() == files[sources[1]], "cross-input clobber")
    header = test / headers[0]
    failure("header", [("--safety-report=" + str(header)) if v.startswith("--safety-report=")
                       else v for v in built])
    require(header.read_text() == files[headers[0]], "header clobber")
    call = "target::parse(text, result)"
    changes = {
        "alias": "auto& copy = result; return target::parse(text, copy);",
        "temporary": "return target::parse(std::string(), result);",
        "indirect": "auto fn = &target::parse; return fn(text, result);",
        "escape": "auto escaped = &text; return " + call + ";",
        "twice": call + "; return " + call + ";",
        "write": "result = Target::Linux; return " + call + ";",
        "ignore": call + "; return false;",
        "negate": "return !" + call + ";",
        "recursive": "return parse_target(text, result);",
    }
    for name, body in changes.items():
        write(edit(sources[0], "return " + call + ";", body))
        c.run(name + "-ordinary", [*base, "-O0", "-I", test, "-c", caller, "-o", c.work / (name + ".o")], 0)
        failure(name, built, "CXN0001")
    write(edit(sources[1], "i == size - start ||", "i == size ||"))
    failure("provider", built, "CXN0001")

    # Two distinct header sets can even give the same mangled ABI names.
    write(files)
    alternate = c.work / "copy"
    for name in headers:
        dest = alternate / name
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_text(files[name])
    # Resolve quoted includes against different physical trees in the
    # same process. Relative nested includes resolve from that tree too.
    provider.write_text(files[sources[1]].replace('"target/target.h"', '"' + str(alternate / headers[1]) + '"'))
    failure("copied-header", built, "inputs differ")
    enum = alternate / "target" / headers[-1]
    enum.write_text(files[headers[-1]].replace("Linux,", "Temp,", 1))
    require("Temp," in enum.read_text(), "changed enum")
    (alternate / "target" / headers[2]).write_text(files[headers[2]].replace("Target::Linux", "Target::Temp"))
    provider.write_text(provider.read_text().replace("Target::Linux", "Target::Temp"))
    failure("enum", built, "interface differs")
    print("2 paired successes, 1 standalone refusal and 21 transactional failures preserved all previous files")


if __name__ == "__main__":
    main()
