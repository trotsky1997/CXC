#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise the storage, path and view operations used by ordinary CX consumers."""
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
    sdk = ROOT / "sdk"
    owners = {"type_traits": "headers", "deque": "memory", "queue": "memory", "algorithm": "headers",
              "cx/algorithm_primitives.hpp": "headers", "cx/native_vector.hpp": "vector", "cx/native_map.hpp": "memory",
              "cx/native_optional.hpp": "memory", "cx/native_code_unit_string.hpp": "string",
              "cx/native_char_traits.hpp": "headers", "cx/native_string_view.hpp": "headers"}
    sources = {name: (sdk / "runtime/include" if name.startswith("cx/")
                      else sdk / ("native-minimal/freestanding-" + component) / "include") / name
               for name, component in owners.items()}
    check = NativeCheck(args.compiler, args.directory, args.runner,
                        None if args.installed else sources, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    paths = []
    for name, component in owners.items():
        installed = check.sysroot / "usr/lib/cxc" / ("freestanding-" + component) / "include"
        path = (installed if args.installed else check.headers) / name
        require(path.read_bytes() == sources[name].read_bytes(), f"stale SDK input {name}")
        paths.append(path)
    fixture = ROOT / "dev/tests/fixtures/native_editor_containers/main.cpp"
    obj = check.compile_source(fixture, required=paths)
    check.link_and_run("editor-containers", [obj])


if __name__ == "__main__":
    main()
