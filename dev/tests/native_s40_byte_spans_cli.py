#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check model value carriers and borrowing the object representation of typed spans."""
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
    sources = {
        "complex": sdk / "native-minimal/freestanding-headers/include/complex",
        "cx/native_concepts.hpp": sdk / "runtime/include/cx/native_concepts.hpp",
        "cx/native_span.hpp": sdk / "runtime/include/cx/native_span.hpp",
    }
    check = NativeCheck(args.compiler, args.directory, args.runner,
                        None if args.installed else sources, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    folder = check.sysroot / "usr/lib/cxc/freestanding-headers/include" if args.installed else check.headers
    for name, src in sources.items():
        require((folder / name).read_bytes() == src.read_bytes(), f"stale SDK input {name}")
    fixtures = ROOT / "dev/tests/fixtures/native_byte_spans"
    obj = check.compile_source(fixtures / "main.cpp", required=[folder / name for name in sources])
    check.link_and_run("byte-spans", [obj])
    for name in ("const_write", "mutable_view", "mutable_array"):
        path = fixtures / (name + ".cpp")
        diag = check.work / (name + ".diag.json")
        obj = check.work / (name + ".o")
        check.run(name, [*check.base, "--diagnostic-facts=" + str(diag), "-c", path, "-o", obj], 1)
        data = json.loads(diag.read_bytes())
        require(not obj.exists() and data["complete"] and not data["accepted"] and data["source"] == str(path)
                and any(row["stage"] == "semantic" and row["location"]["file"] == str(path)
                        for row in data["diagnostics"]), data)


if __name__ == "__main__":
    main()
