#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Explicit key conversion and multi-argument mapped construction in installed containers."""
import argparse
from pathlib import Path
import subprocess

from native_s40_check import NativeCheck, ROOT, require


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--host-cxx", default="g++")
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    sdk = check.sysroot / "usr/lib/cxc"
    required = [sdk / "freestanding-headers/include/cx/utility_core.hpp",
                sdk / "freestanding-memory/include/cx/native_map.hpp"]
    for name in ("map", "many"):
        if name == "many":
            required.append(sdk / "freestanding-memory/include/cx/unordered_map.hpp")
        for path in required:
            require(path.read_bytes() == (ROOT / "sdk/runtime/include/cx" / path.name).read_bytes(), f"stale {path}")
        fixture = ROOT / f"dev/tests/fixtures/native_mapping_emplace/{name}.cpp"
        obj = check.compile_source(fixture, required=required)
        check.link_and_run(name, [obj])
        host = check.work / f"{name}.host"
        subprocess.run([args.host_cxx, "-std=c++23", "-O0", fixture, "-o", host], check=True, timeout=120)
        result = subprocess.run([host], capture_output=True, timeout=20)
        require(result.returncode == 42 and not result.stdout and not result.stderr, result)
    print("Explicit key construction, duplicate handling and checked in-place rollback passed")


if __name__ == "__main__":
    main()
