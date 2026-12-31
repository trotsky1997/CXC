#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise stable linked-list owners, splice, failed insertion and adjusted shared-pointer equality."""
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
    public = ROOT / "sdk/native-minimal/freestanding-headers/include"
    runtime = ROOT / "sdk/runtime/include"
    owners = {"type_traits": "headers", "utility": "headers", "list": "memory",
              "cx/list.hpp": "memory", "cx/linked_container.hpp": "memory", "cx/forward_list.hpp": "memory",
              "cx/native_shared_ptr.hpp": "fs-paths", "cx/native_shared_count.hpp": "fs-paths"}
    sources = {name: (runtime if name.startswith("cx/") else public) / name for name in owners}
    check = NativeCheck(args.compiler, args.directory, args.runner,
                        None if args.installed else sources, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    required = []
    for name, component in owners.items():
        installed = check.sysroot / "usr/lib/cxc" / ("freestanding-" + component) / "include"
        path = (installed if args.installed else check.headers) / name
        require(path.read_bytes() == sources[name].read_bytes(), f"stale SDK input {name}")
        required.append(path)
    fixture = ROOT / "dev/tests/fixtures/native_linked_list/main.cpp"
    obj = check.compile_source(fixture, required=required)
    check.link_and_run("list", [obj])


if __name__ == "__main__":
    main()
