#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check GPUI's selected owners and UTF-8 codec, then the explicit Linux math ABI."""

import argparse
import hashlib
import json
from pathlib import Path
import subprocess

from native_s40_check import NativeCheck, ROOT, require


def header(check, component, name):
    directory = f"freestanding-{component}/include"
    installed = check.sysroot / "usr/lib/cxc" / directory / name
    if name.startswith("cx/"):
        source = ROOT / "sdk/runtime/include" / name
    else:
        source = ROOT / "sdk/native-minimal" / directory / name
    require(installed.read_bytes() == source.read_bytes(), f"SDK mismatch for {name}")
    return installed.resolve(strict=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for option in ("compiler", "directory", "libm", "libc"):
        parser.add_argument("--" + option, required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    source = ROOT / "dev/tests/fixtures/native_gpui_owners"
    owners = check.compile_source(source / "main.cpp", required=[
        header(check, "memory", "deque"),
        header(check, "headers", "algorithm"),
        header(check, "functional", "cx/native_functional.hpp"),
        header(check, "fs-paths", "cx/native_shared_ptr.hpp"),
        header(check, "memory", "cx/unordered_map.hpp"),
        header(check, "platform", "cwchar"),
        header(check, "cstdlib", "cstdlib"),
    ], course_object=True)
    check.link_and_run("owners", [owners])
    proof = json.loads((check.work / "owners.proof.json").read_text())["proof"]
    require(not proof.get("sharedLibraries") and proof["sdkStdioMembersSelected"] > 0,
            "UTF-8 must use the selected static runtime")

    math = check.compile_source(source / "lround.cpp", required=[
        header(check, "headers", "cmath")], flags=["-D__CX_NATIVE_SYSTEM_ABI__=1"])
    undefined = subprocess.check_output(["readelf", "-Ws", math], text=True)
    symbols = {line.split()[-1] for line in undefined.splitlines() if " UND " in line}
    require({"lroundf", "lround", "lroundl"} <= symbols, "incorrect Linux math ABI")
    libraries = [args.libm.resolve(strict=True), args.libc.resolve(strict=True)]
    check.base.extend(f"--native-shared-library={path}" for path in libraries)
    check.base.append(f"--native-library-path={libraries[0].parent}")
    check.link_and_run("math", [math])
    proof = json.loads((check.work / "math.proof.json").read_text())["proof"]
    expected = {(str(path), hashlib.sha256(path.read_bytes()).hexdigest()) for path in libraries}
    actual = {(item["path"], item["sha256"]) for item in proof["sharedLibraries"]}
    require(proof["sharedReadback"] and actual == expected and
            proof["sharedRuntimePath"] == str(libraries[0].parent), "unexpected math libraries")


if __name__ == "__main__":
    main()
