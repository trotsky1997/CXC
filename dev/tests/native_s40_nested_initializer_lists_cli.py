#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Compare nested list construction, exceptional cleanup and rethrow on selected Linux Native."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

from native_s40_check import NativeCheck, ROOT, reject_source, require


CASES = ROOT / "dev/tests/fixtures/native_nested_initializer_lists"
# Both branches, including the nonthrowing execution used to locate all throw sites.
PATHS = (16, 54, 60, 34, 24, 12, 34, 50, 16, 22, 36, 62, 12, 18, 36)
EXTRA = (11, 16, 22, 44, 18, 20, 32, 44, 42)


def validate_trace(data, paths, rethrow):
    rows = data.split(bytes([220]))
    require(rows[-1] == b"" and len(rows) == 1 + sum(paths), "incomplete event trace")
    at = 0
    for shape, count in enumerate(paths, 1 if paths == PATHS else 16):
        request = branch = 0
        for row in rows[at:at + count]:
            # The local tracker must be last. On a rethrow its destruction
            # follows the inner catch. No live object may reach the caller.
            if len(row) >= 3 and row[-2] == 128:
                branch += 1
                request = 0
            tail = bytes([127, 128 + request, 200])
            if rethrow and request:
                tail = bytes([122]) + tail
            require(row.endswith(tail), f"invalid cleanup in shape {shape}, throw site {request}")
            request += 1
        require(branch == 2, f"incomplete conditional for shape {shape}")
        at += count


def host_trace(check, args, label, flags, paths):
    # The independent host reference gets no selected headers, objects or archives.
    host = check.work / (label + ".host")
    command = [args.host_cxx, "-std=c++23", "-O0", *flags, CASES / "nested.cpp", "-o", host]
    subprocess.run(command, check=True, timeout=120)
    runner = [args.host_runner.resolve(strict=True)] if args.host_runner else []
    result = subprocess.run([*runner, host], cwd=check.work, capture_output=True, timeout=30)
    require(result.returncode == 42, f"host failed: {result!r}")
    (check.work / (label + ".trace")).write_bytes(result.stdout)
    validate_trace(result.stdout, paths, "-DINNER_TRY" in flags)
    return result.stdout


def reductions(check, header):
    for name, source, flags in (
            ("lean", "lean.cpp", []), ("partial", "partial.cpp", []),
            ("catches", "catches.cpp", []), ("catchflip", "catches.cpp", ["-DFLIP"])):
        obj = check.compile_source(CASES / source, name, [header], flags=flags, course_object=True)
        check.link_and_run(name, [obj])
        if name != "partial":
            result = check.run(name + "-alias", [check.work / (name + ".app"), "with", "alias"], expected=42)
            require(not result.stdout, f"unexpected output from {name}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--host-cxx", default="g++", help="independent reference compiler")
    parser.add_argument("--host-runner", type=Path, help="optional runner for cross-compiled reference")
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    root = check.sysroot / "usr/lib/cxc"
    header = root / "freestanding-headers/include/initializer_list"
    reject_source(check, "copy", "#include <initializer_list>\n"
                  "struct N{N(int);N(const N&)=delete;~N();};void consume(std::initializer_list<N>);"
                  "void f(N& a){consume({1,a});}", "semantic", "use of a deleted function")
    reject_source(check, "narrow", "#include <initializer_list>\n"
                  "void consume(std::initializer_list<int>);void f(bool b){consume({1,b?2.0:3.0});}",
                  "semantic", "narrowing conversion in list-initialization")
    reductions(check, header)
    required = [header, root / "freestanding-platform/include/unistd.h"]
    proof = {}
    for label, flags, paths in (
            ("direct", [], PATHS), ("rethrow", ["-DINNER_TRY"], PATHS),
            ("extra", ["-DEXTRA"], EXTRA), ("extra-rethrow", ["-DEXTRA", "-DINNER_TRY"], EXTRA)):
        data = host_trace(check, args, label, flags, paths)
        for level in (0, 2):
            name = f"{label}-O{level}"
            obj = check.compile_source(CASES / "nested.cpp", name, required,
                                       flags=[*flags, f"-O{level}"], course_object=level == 0)
            check.link_and_run(name, [obj], stdout=data)
            proof[name] = {"paths": sum(paths), "throws": sum(paths) - 2 * len(paths),
                           "bytes": len(data), "sha256": hashlib.sha256(data).hexdigest()}
    (check.work / "comparison.json").write_text(json.dumps(proof, indent=2) + "\n")


if __name__ == "__main__":
    main()
