#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Run the SDK's original mathematical-constants unit on three Native dialects."""
import argparse
from pathlib import Path

from native_s40_check import NativeCheck, ROOT, require


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--installed", action="store_true")
    args = parser.parse_args()
    headers = {"numbers": ROOT / "sdk/native-minimal/freestanding-headers/include/numbers",
               "cx/numbers.hpp": ROOT / "sdk/runtime/include/cx/numbers.hpp"}
    args.directory.mkdir(parents=True, exist_ok=False)
    for version in (20, 23, 29):
        check = NativeCheck(args.compiler, args.directory / f"cxx{version}", args.runner,
                            None if args.installed else headers, edition=version)
        check.base.extend(("-nostdinc", "-nostdinc++"))
        root = check.sysroot / "usr/lib/cxc/freestanding-headers/include" if args.installed else check.headers
        for name, path in headers.items():
            require((root / name).read_bytes() == path.read_bytes(), f"stale SDK input {name}")
        obj = check.compile_source(ROOT / "sdk/tests/numbers_owned_unit.cpp", required=[root / name for name in headers])
        check.link_and_run("numbers", [obj], expected=0)


if __name__ == "__main__":
    main()
