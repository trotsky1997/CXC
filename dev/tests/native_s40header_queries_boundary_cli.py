#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Closed recheck boundaries: headers, replacements, lookup context, visibility and corrupt BMI."""

import argparse
import json
import shutil

from native_s40_check import NativeCheck, require
from native_s40header_queries_recheck_cli import Action, CLIENT, PRIVATE, read, save


def closure(check, mode):
    root = check.work / mode
    root.mkdir()
    header = root / "config.hpp"
    provider = root / "sample.cppm"
    client = root / "main.cpp"
    early, late = root / "early", root / "late"
    early.mkdir()
    late.mkdir()
    old = '#define RESULT 46\n'
    (late / header.name).write_text(old)
    flags = [f"-I{early}", f"-I{late}"]
    text = 'module;\n#include <config.hpp>\n' + PRIVATE.replace("return 42;", "return RESULT;")
    provider.write_text(text.replace("VALUE", "56"))
    client.write_text(CLIENT)
    owner = Action(check, mode + "-provider", provider, provider="sample", flags=flags)
    owner.fresh(mode + "-old")
    obj = Action(check, mode + "-client", client, imports=[owner], flags=flags)
    old_bmi = owner.bmi.read_bytes()

    def edit():
        current = text.replace("VALUE", "58")
        if mode == "replace-source":
            path = root / "fresh.cppm"
            path.write_text(current)
            path.replace(provider)
        else:
            if mode == "public":
                current = current.replace('extern "C++"', 'export extern "C++"', 1)
            provider.write_text(current)
        if mode == "replace-header":
            header.write_text(old)
            header.replace(late / header.name)
        if mode == "shadow":
            (early / header.name).write_text('#define RESULT 47\n')
        if mode == "macro":
            (late / header.name).write_text('#define RESULT 48\n')
        owner.fresh(mode + "-new")
        require(owner.bmi.read_bytes() != old_bmi, "provider BMI is stale")
        if mode == "corrupt":
            data = bytearray(owner.bmi.read_bytes())
            data[-1] ^= 1
            owner.bmi.write_bytes(data)

    result = obj.compare("dormant", edit, mode == "stable",
                         failed="invalid ordinary module BMI" if mode == "corrupt" else None)
    if mode == "corrupt":
        return result
    if mode == "public":
        require(result["reason"] == "exported" and
                "helpers::dormant" in {e["name"] for e in read(owner.report)["exports"]}, result)
    if mode.startswith("replace-"):
        require(result["reason"] == "input-change" and not result["objectChanged"], result)
    if mode in ("shadow", "macro"):
        require(result["reason"] == "input-change" and result["objectChanged"], result)
        check.link_and_run(mode + "-actual", [owner.obj, obj.dir / "round2/unit.o"], expected=47 if mode == "shadow" else 48)
    if mode == "shadow":
        first = read(obj.dir / "round1/dependencies.json")
        second = read(obj.dir / "round2/dependencies.json")
        for record, opened in ((first, False), (second, True)):
            require({"path": str(early / header.name), "opened": opened} in record["includeProbes"], record)
    return result


def hidden_constant(check):
    provider = check.work / "constant.cppm"
    client = check.work / "constant.cpp"
    sample = """export module sample;
extern "C++" { namespace api { constexpr int hidden() { return VALUE; } } }
export extern "C++" { namespace api { constexpr int answer() { return hidden(); } } }
"""
    provider.write_text(sample.replace("VALUE", "41"))
    client.write_text(CLIENT)
    owner = Action(check, "constant-provider", provider, provider="sample")
    owner.fresh("constant-old")
    obj = Action(check, "constant-client", client, imports=[owner])
    original = owner.dir / "baseline"
    original.mkdir()
    for file in [*owner.files(), provider]:
        shutil.copyfile(file, original / file.name)

    def edit():
        provider.write_text(sample.replace("VALUE", "42"))
        owner.fresh("constant-new")
        require(read(original / owner.report.name)["exports"] == read(owner.report)["exports"], owner.report)
        require((original / owner.obj.name).read_bytes() == owner.obj.read_bytes(), owner.obj)
        require((original / owner.bmi.name).read_bytes() != owner.bmi.read_bytes(), owner.bmi)

    outcome = obj.compare("hidden", edit, False)
    require(outcome["objectChanged"], outcome)
    check.link_and_run("hidden-old", [original / owner.obj.name, obj.dir / "round1/unit.o"], expected=41)
    check.link_and_run("hidden-new", [owner.obj, obj.dir / "round2/unit.o"], expected=42)
    return outcome


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True)
    parser.add_argument("--runner")
    parser.add_argument("--directory", required=True)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    results = {mode: closure(check, mode) for mode in
               ("stable", "shadow", "macro", "replace-header", "replace-source", "public", "corrupt")}
    results["hidden"] = hidden_constant(check)
    save(check.work / "summary.json", results)
    print(json.dumps(results, indent=2))


if __name__ == "__main__":
    main()
