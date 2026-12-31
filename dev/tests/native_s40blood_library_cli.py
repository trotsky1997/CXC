#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise the installed Linux ordinary Native SDK, including real files and workers."""

import argparse
import json
from pathlib import Path
import subprocess

from native_s40_check import NativeCheck, ROOT, require


FIXTURES = ROOT / "dev/tests/fixtures/native_library_extensions"
CASES = {
    "pointers": ("headers/atomic",),
    "synchronized": ("headers/any", "headers/cx/any.hpp", "headers/atomic", "functional/exception",
                     "worker/latch", "worker/cx/latch.hpp", "worker/thread"),
    "features": ("string/version", "string/cx/native_ios.hpp", "headers/bit", "vector/random",
                 "platform/cx/native_linux_io.hpp", "platform/cx/native_chrono.hpp",
                 "stdexcept/cx/native_stdexcept.hpp"),
    "exclusive": ("string/version", "string/fstream", "string/cx/fstream.hpp", "stdio/cx/stdio.hpp"),
    "containers": ("headers/algorithm", "headers/cx/algorithm_primitives.hpp", "memory/cx/native_map.hpp",
                   "memory/cx/unordered_map.hpp", "memory/cx/unordered_table.hpp",
                   "memory/cx/unordered_set.hpp", "vector/cx/native_vector_bool.hpp"),
    "placement": ("memory/new",),
    "version20": ("string/version",),
}
ABI = {
    "synchronized": ("sdkWorkerMembersSelected", {"_ZSt9terminatev"}),
    "exclusive": ("sdkStdioMembersSelected", {"fopen", "cx_fseek64", "cx_ftell64", "rename"}),
    "features": ("sdkPlatformMembersSelected", {"cx_linux_getrandom"}),
}


def installed(check, key):
    component, name = key.split("/", 1)
    path = Path("freestanding-" + component) / "include" / name
    source = ROOT / "sdk" / ("runtime/include" if name.startswith("cx/") else "native-minimal")
    source /= name if name.startswith("cx/") else path
    target = check.sysroot / "usr/lib/cxc" / path
    require(target.read_bytes() == source.read_bytes(), f"selected SDK header differs: {key}")
    return target.resolve(strict=True)


def exercise(check, name):
    required = [installed(check, key) for key in CASES[name]]
    obj = check.compile_source(FIXTURES / (name + ".cpp"), required=required, course_object=True)
    check.link_and_run(name, [obj])
    proof = json.loads((check.work / (name + ".proof.json")).read_bytes())["proof"]
    require(not proof.get("sharedLibraries"), f"unexpected shared library for {name}")
    if name in ABI:
        member, expected = ABI[name]
        table = subprocess.check_output(["readelf", "-Ws", obj], text=True)
        undefined = {line.split()[-1] for line in table.splitlines() if " UND " in line}
        require(expected <= undefined and proof[member] > 0,
                f"missing selected provider for {name}: {expected - undefined}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=23)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    work = check.work
    (work / "dangling.bin").symlink_to("absent.bin")
    for name in CASES:
        if name != "version20":
            exercise(check, name)
    require((work / "moved.bin").read_bytes() == b"x\0y" and
            (work / "update.bin").read_bytes() == b"update", "exclusive create changed bytes")
    require((work / "dangling.bin").is_symlink() and
            all(not (work / name).exists() for name in ("absent.bin", "append.bin", "created.bin")),
            "unexpected output after failed or exclusive open")
    for name in ("atomic_copy", "random_copy", "over_aligned"):
        check.reject_semantic(FIXTURES / (name + ".cpp"), "use of a deleted function")
    previous = NativeCheck(args.compiler, work / "edition20", args.runner, edition=20)
    previous.base.extend(("-nostdinc", "-nostdinc++"))
    exercise(previous, "version20")


if __name__ == "__main__":
    main()
