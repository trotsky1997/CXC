#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Compile real driver/analysis owners and exercise their output and container providers."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

from native_s40_check import NativeCheck, ROOT, require

FIXTURE = ROOT / "dev/tests/fixtures"
SRC = ROOT / "dev/src"
OWNERS = [SRC / (name + ".cpp") for name in
          ("driver/make_dependencies", "lex/post_token_writer", "lex/token_kind", "types/fundamental_type")]
HEADERS = {"cx/" + name + ".hpp": ROOT / "sdk/runtime/include/cx" / (name + ".hpp") for name in
           ("array", "native_vector", "utility_core", "unordered_map", "unordered_set", "unordered_table",
            "linked_container")}
HEADERS.update({name: ROOT / "sdk/native-minimal" / ("freestanding-" + profile) / "include" / name
                for name, profile in (("array", "headers"), ("cstdlib", "cstdlib"))})


def reject(check, source, reason):
    obj = check.work / (source.stem + ".o")
    facts = check.work / (source.stem + ".diag.json")
    check.run(source.stem, [*check.base, f"--diagnostic-facts={facts}", "-c", source, "-o", obj], expected=1)
    report = json.loads(facts.read_text())
    require(not obj.exists() and report["complete"] and not report["accepted"] and
            any(row["stage"] == "semantic" and reason in row["message"] for row in report["diagnostics"]),
            f"wrong refusal for {source}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--host-cxx", default="c++")
    parser.add_argument("--host-runner", type=Path)
    parser.add_argument("--source-headers", action="store_true")
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, HEADERS if args.source_headers else {}, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    required = []
    for name, source in HEADERS.items():
        if args.source_headers:
            path = check.headers / name
        else:
            matches = list((check.sysroot / "usr/lib/cxc").glob("*/include/" + name))
            require(len(matches) == 1, f"expected one installed {name}")
            path = matches[0]
        require(path.read_bytes() == source.read_bytes(), f"stale {name}")
        required.append(path)
    # Compile-only boundary. Neither large owner below is linked into the
    # smaller targeted tests and no missing production symbols are shimmed.
    check.compile_source(SRC / "driver/toolchain.cpp", required=[*required, SRC / "driver/native_dump_output.h"])
    check.compile_source(SRC / "gpu_compile/lowir_facts_json.cpp", required=required)
    containers = FIXTURE / "native_driver_containers"
    check.link_and_run("containers", [check.compile_source(containers / "main.cpp", "containers")])
    reject(check, containers / "no_default.cpp", "no viable function")
    array = FIXTURE / "native_selected_array"
    check.link_and_run("array", [check.compile_source(array / (name + ".cpp"), "array-" + name)
                                 for name in ("provider", "main")])
    reject(check, array / "comparison_unavailable.cpp", "comparison")

    source = FIXTURE / "native_driver_dump/main.cpp"
    runner = [str(args.host_runner.resolve(strict=True))] if args.host_runner else []
    work = check.work
    hosted = work / "hosted"
    hosted.mkdir()
    control = hosted / "control"
    command = [args.host_cxx, "-std=c++23", "-O0", "-fno-strict-aliasing", f"-I{SRC}",
               str(source), *map(str, OWNERS), "-o", str(control)]
    subprocess.run(command, check=True, cwd=hosted, timeout=120)
    for path in (hosted, work):
        (path / "preserved").write_bytes(b"original")
        (path / "report").write_bytes(b"obsolete" * 500)
    q = subprocess.run([*runner, control], cwd=hosted, capture_output=True, timeout=60)
    require(q.returncode == 42 and not q.stdout and not q.stderr, f"host control failed: {q}")
    objects = [check.compile_source(unit) for unit in OWNERS]
    objects.append(check.compile_source(source, "driver-dump", required=[
        SRC / "driver/native_dump_output.h", SRC / "driver/native_module_bmi_json.h",
        SRC / "driver/native_output_transaction.h", SRC / "support/ostream_byte_output.h"]))
    check.link_and_run("driver-dump", objects)
    comparison = {}
    for file in ("report", "make.d", "tokens", "preserved"):
        actual = (work / file).read_bytes()
        require(actual and actual == (hosted / file).read_bytes(), f"different {file}")
        comparison[file] = {"bytes": len(actual), "sha256": hashlib.sha256(actual).hexdigest()}
    require((work / "preserved").read_bytes() == b"original" and not list(work.glob(".cxc-output-*")),
            "failed transaction changed the destination or leaked staging data")
    lines = (work / "report").read_bytes().splitlines()
    require(len(lines) == 2 and lines[0] == lines[1] and
            json.loads(lines[0])["exportRecords"][0]["file"] == "a\0b", "wrong binary JSON or append")
    require((work / "tokens").read_bytes().endswith(b"2aa\0b"), "formatted output or counted NUL changed")
    report = {"sourceHeaders": args.source_headers, "reference": command, "referenceReturn": q.returncode,
              "comparison": comparison}
    (work / "comparison.json").write_text(json.dumps(report, indent=2) + "\n")
    print("Driver and facts owner compile, container tests and counted output comparison PASS")


if __name__ == "__main__":
    main()
