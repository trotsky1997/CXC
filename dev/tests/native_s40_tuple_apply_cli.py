#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise direct tuple and pair application and C locale character queries."""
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
    runtime = ROOT / "sdk/runtime/include"
    sources = {"cx/native_tuple.hpp": runtime / "cx/native_tuple.hpp",
               "cctype": ROOT / "sdk/native-minimal/freestanding-headers/include/cctype"}
    check = NativeCheck(args.compiler, args.directory, args.runner,
                        None if args.installed else sources, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    installed = check.sysroot / "usr/lib/cxc/freestanding-headers/include"
    paths = []
    for name, source in sources.items():
        path = (installed if args.installed else check.headers) / name
        require(path.read_bytes() == source.read_bytes(), f"stale SDK input {name}")
        paths.append(path)
    fixture = ROOT / "dev/tests/fixtures/native_tuple_apply/main.cpp"
    obj = check.compile_source(fixture, required=paths)
    check.link_and_run("tuple-apply", [obj])


if __name__ == "__main__":
    main()
