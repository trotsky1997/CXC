#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Test make_shared observer lifetime and last-owner release on another thread."""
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
    sources = {key: runtime / key for key in ("cx/native_shared_ptr.hpp", "cx/native_shared_count.hpp")}
    check = NativeCheck(args.compiler, args.directory, args.runner,
                        None if args.installed else sources, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    installed = check.sysroot / "usr/lib/cxc/freestanding-fs-paths/include"
    paths = []
    for name, source in sources.items():
        path = (installed if args.installed else check.headers) / name
        require(path.read_bytes() == source.read_bytes(), f"stale SDK input {name}")
        paths.append(path)
    fixture = ROOT / "dev/tests/fixtures/native_weak_owner/main.cpp"
    obj = check.compile_source(fixture, required=paths)
    check.link_and_run("weak-owner", [obj])


if __name__ == "__main__":
    main()
