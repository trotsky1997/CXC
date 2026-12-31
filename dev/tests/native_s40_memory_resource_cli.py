#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check borrowed memory resources, cross-unit defaults and real Native allocation failures."""
import argparse
from pathlib import Path
from native_s40_check import NativeCheck, ROOT, require


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--compiler", required=True, type=Path)
    ap.add_argument("--directory", required=True, type=Path)
    ap.add_argument("--runner", type=Path)
    ap.add_argument("--installed", action="store_true")
    args = ap.parse_args()
    headers = {
        "type_traits": ROOT / "sdk/native-minimal/freestanding-headers/include/type_traits",
        "memory_resource": ROOT / "sdk/native-minimal/freestanding-memory/include/memory_resource",
        "cx/native_allocator.hpp": ROOT / "sdk/runtime/include/cx/native_allocator.hpp",
    }
    check = NativeCheck(args.compiler, args.directory, args.runner, None if args.installed else headers)
    directory = (check.sysroot / "usr/lib/cxc/freestanding-memory/include" if args.installed else check.headers)
    required = []
    for name, source in headers.items():
        path = directory / name
        if args.installed and name == "type_traits":
            path = check.sysroot / "usr/lib/cxc/freestanding-headers/include/type_traits"
        require(path.read_bytes() == source.read_bytes(), f"stale SDK input {name}")
        required.append(path)
    fixtures = ROOT / "dev/tests/fixtures/native_memory_resource"
    flags = ("-nostdinc", "-nostdinc++")
    objects = [check.compile_source(fixtures / "observer.cpp", required=required[1:], flags=flags),
               check.compile_source(fixtures / "main.cpp", required=required, flags=flags)]
    check.link_and_run("resources", objects)


if __name__ == "__main__":
    main()
