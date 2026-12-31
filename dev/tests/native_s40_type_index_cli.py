#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check Native RTTI and linked pointer, name and hash identity across translation units."""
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
    sources = {name: sdk / "native-minimal/freestanding-headers/include" / name
               for name in ("typeinfo", "typeindex")}
    check = NativeCheck(args.compiler, args.directory, args.runner,
                        None if args.installed else sources, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    folder = check.sysroot / "usr/lib/cxc/freestanding-headers/include" if args.installed else check.headers
    for name, src in sources.items():
        require((folder / name).read_bytes() == src.read_bytes(), f"stale SDK input {name}")
    fixtures = ROOT / "dev/tests/fixtures/native_type_index"
    required = [folder / name for name in sources] + [fixtures / "identity.hpp"]
    objects = [check.compile_source(fixtures / name, required=required) for name in ("other.cpp", "main.cpp")]
    check.link_and_run("same-type", objects)
    check.link_and_run("reverse-order", list(reversed(objects)))


if __name__ == "__main__":
    main()
