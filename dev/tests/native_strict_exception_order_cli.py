#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Observe the same virtual destructor before and after aligned allocation lookup."""
import argparse
import hashlib
import itertools
import json
import subprocess
from pathlib import Path

from native_strict_new_types_cli import check, loadable


def main():
    parser = argparse.ArgumentParser()
    modes = parser.add_mutually_exclusive_group(required=True)
    modes.add_argument("--root", type=Path, help="installed Native SDK")
    modes.add_argument("--compiler", type=Path, help="hosted compiler, use SDK sources")
    parser.add_argument("--source-root", type=Path, default=Path(__file__).resolve().parents[2])
    parser.add_argument("--directory", type=Path, required=True)
    opt = parser.parse_args()
    out = opt.directory.resolve()
    out.mkdir(parents=True, exist_ok=False)
    if opt.root:
        compiler = opt.root.resolve(strict=True) / "bin/cxc"
        sysroot = compiler.parents[1] / "sysroot"
        paths = sysroot / "usr/lib/cxc"
        flags = ["--sysroot=" + str(sysroot), "--sdk-component=freestanding-runtime"]
    else:
        compiler = opt.compiler.resolve(strict=True)
        paths = opt.source_root.resolve(strict=True) / "sdk/native-minimal"
        flags = ["-nostdinc", "-nostdinc++", "-I" + str(paths / "include")]
        flags += ["-I" + str(paths / ("freestanding-" + part) / "include")
                  for part in ("memory", "headers", "functional")]
        flags.append("-I" + str(paths.parent / "runtime/include"))
    memory, functional = (paths / ("freestanding-" + p) / "include" for p in ("memory", "functional"))
    runtime = paths.parent / "runtime/include"
    headers = {"n": memory / "new", "o": memory / "optional", "e": functional / "exception",
               "a": (memory if opt.root else runtime) / "cx/native_allocator.hpp"}
    leaf = (memory if opt.root else runtime) / "cx/native_optional.hpp"
    base = (functional if opt.root else runtime) / "cx/native_exception_base.hpp"
    entry = "int main(){return 42;}\n"
    names = {"n": "new", "o": "optional", "a": "cx/native_allocator.hpp", "e": "exception"}
    observations = {}

    def observe(order, label="", body=entry, *, reason=""):
        name = order + label
        source = out / (name + ".cpp")
        source.write_text("".join(f"#include <{names[k]}>\n" for k in order) + body)
        facts, deps = out / (name + ".jsonl"), out / (name + ".deps.json")
        objects = []
        for strict in (False, True):
            test = name + (".strict" if strict else ".ordinary")
            obj = out / (test + ".o")
            cmd = [str(compiler), "--backend=native", "--compile-device=cpu", "--target=linux",
                   "-std=c++29", "-ffreestanding", "-fexceptions", "-O0", *flags]
            if strict:
                cmd += ["--strict", "--safety-report=" + str(facts)]
                if not label:
                    cmd.append("--dependency-facts=" + str(deps))
            cmd += ["-c", str(source), "-o", str(obj)]
            run = subprocess.run(cmd, cwd=out, capture_output=True, timeout=90)
            (out / (test + ".stderr")).write_bytes(run.stderr)
            observations[test] = {"argv": cmd, "status": run.returncode}
            (out / "observations.json").write_text(json.dumps(observations, indent=2) + "\n")
            refused = strict and bool(label)
            check(run.returncode == int(refused) and obj.exists() != refused, (name, run.stderr))
            objects.append(obj)
        records = [json.loads(line) for line in facts.read_text().splitlines()]
        result, = [r for r in records if r["kind"] == "summary"]
        check(result["accepted"] is (not label), name)
        if label:
            check(result["errors"] and any(r.get("unsupported") and r.get("code") == "CXN0001"
                                           and reason in r["message"]
                                           for r in records), (name, records))
            return
        check(not result["errors"] and not result["unsafe"] and not result["abiCalls"] and
              all(result[k] for k in ("validatedLowIR", "validatedABI", "validatedMachine", "validatedObject"))
              and all(result[k] == 1 for k in ("sourceFunctionsChecked", "functions", "abiFunctions", "machineFunctions"))
              and result["inlineTagsVerified"] == 3 and
              sorted(r["name"] for r in result["inlineTags"]) == ["_ZSt7nothrow", "_ZSt7nullopt", "_ZSt8in_place"], name)
        check(loadable(objects[0]) == loadable(objects[1]), name)
        data = json.loads(deps.read_text())
        check(data["accepted"] and data["complete"] and data["target"] == "linux-x64", name)
        hashes = {Path(r["path"]).resolve(): r["sha256"] for r in data["inputs"]}
        for path in [source, leaf, base, *(headers[k] for k in order)]:
            check(hashes.get(path.resolve()) == hashlib.sha256(path.read_bytes()).hexdigest(), (name, path))

    for order in ("no", "on"):
        observe(order)
        for label, body in [
            ("-construct", "int main(){std::bad_optional_access x;return 42;}"),
            ("-observe", "int main(){std::bad_optional_access x;return x.what()[0];}"),
            ("-request", "int main(){std::optional<int> v;return v.value();}"),
            ("-delete", "int main(){::operator delete(nullptr);return 42;}"),
            ("-deferred", "inline void call(void* p){::operator delete(p);}" + entry),
            ("-address", "using F=void(*)(void*) noexcept; inline F take(){return &::operator delete;}" + entry),
            ("-throw", "int main(){throw std::bad_optional_access();}"),
        ]:
            observe(order, label, body)
    observe("o", "-no-provider", "inline void call(void* p){::operator delete(p);}" + entry,
            reason="unmatched exception deallocation provider")
    observe("ne", "-standalone-layout", "static_assert(sizeof(std::exception)==8);" + entry,
            reason="unmatched virtual deallocation layout")
    for sequence in itertools.permutations(names):
        observe("".join(sequence))
    print("exception declaration ordering pairs:", len(observations) // 2)


if __name__ == "__main__":
    main()
