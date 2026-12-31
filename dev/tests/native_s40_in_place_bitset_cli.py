#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check optional in-place lifetimes, callback registration, bit masks and array deduction."""
import argparse
import json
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
    names = {
        "utility": ("headers", sdk / "native-minimal/freestanding-headers/include/utility"),
        "bitset": ("string", sdk / "native-minimal/freestanding-string/include/bitset"),
        "cx/native_optional.hpp": ("memory", sdk / "runtime/include/cx/native_optional.hpp"),
        "cx/array.hpp": ("headers", sdk / "runtime/include/cx/array.hpp"),
    }
    overrides = {name: src for name, (_, src) in names.items()}
    check = NativeCheck(args.compiler, args.directory, args.runner,
                        None if args.installed else overrides, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    paths = {}
    for name, (component, source) in names.items():
        installed = check.sysroot / "usr/lib/cxc" / ("freestanding-" + component) / "include"
        path = (installed if args.installed else check.headers) / name
        require(path.read_bytes() == source.read_bytes(), f"stale SDK input {name}")
        paths[name] = path
    fixtures = ROOT / "dev/tests/fixtures"
    for label, src, required in (
        ("owner", "native_owning_optional/main.cpp", ["cx/native_optional.hpp", "utility"]),
        ("callbacks", "native_owning_optional/in_place.cpp", ["cx/native_optional.hpp", "utility"]),
        ("mask", "native_bitset/main.cpp", ["bitset", "cx/array.hpp"]),
    ):
        obj = check.compile_source(fixtures / src, label, [paths[key] for key in required])
        check.link_and_run(label + "-test", [obj])
    for src in ("native_owning_optional/throwing_move.cpp", "native_owning_optional/copy_deleted.cpp",
                "native_owning_optional/incompatible_fallback.cpp", "native_bitset/array_mixed.cpp"):
        path = fixtures / src
        diag = check.work / (path.stem + ".diag.json")
        obj = check.work / (path.stem + ".o")
        check.run(path.stem, [*check.base, "--diagnostic-facts=" + str(diag), "-c", path, "-o", obj], 1)
        data = json.loads(diag.read_bytes())
        require(not obj.exists() and data["complete"] and not data["accepted"] and data["source"] == str(path)
                and data["diagnostics"] and all(row["stage"] == "semantic" for row in data["diagnostics"]), path)
        if path.stem == "throwing_move":
            require(any("static assertion" in row["message"] and row["location"]["file"] ==
                        str(paths["cx/native_optional.hpp"]) for row in data["diagnostics"]), data)
        else:
            require(any(row["location"]["file"] == str(path) for row in data["diagnostics"]), data)


if __name__ == "__main__":
    main()
