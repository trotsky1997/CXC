#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Test ordinal keys, ordered coordinates and vector span deduction."""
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
    owners = {"utility": "headers", "cx/utility_core.hpp": "headers", "array": "headers",
              "cx/array.hpp": "headers", "cx/native_span.hpp": "headers",
              "cx/native_functional.hpp": "functional", "cx/native_tuple.hpp": "headers",
              "cx/native_optional.hpp": "memory", "cx/native_variant.hpp": "memory",
              "cx/native_char_string.hpp": "string", "cx/native_vector.hpp": "vector"}
    sources = {name: (sdk / "runtime/include" if name.startswith("cx/")
                      else sdk / ("native-minimal/freestanding-" + component) / "include") / name
               for name, component in owners.items()}
    check = NativeCheck(args.compiler, args.directory, args.runner,
                        None if args.installed else sources, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    paths = {}
    for name, component in owners.items():
        installed = check.sysroot / "usr/lib/cxc" / ("freestanding-" + component) / "include"
        path = (installed if args.installed else check.headers) / name
        require(path.read_bytes() == sources[name].read_bytes(), f"stale SDK input {name}")
        paths[name] = path
    fixture = ROOT / "dev/tests/fixtures/native_consumer_keys/main.cpp"
    models = {"cx/native_optional.hpp", "cx/native_tuple.hpp", "cx/native_variant.hpp", "cx/native_char_string.hpp",
              "cx/native_vector.hpp", "cx/native_span.hpp"}
    basic = ("utility", "cx/utility_core.hpp", "array", "cx/array.hpp", "cx/native_span.hpp",
             "cx/native_functional.hpp")
    obj = check.compile_source(fixture, required=[paths[k] for k in basic])
    check.link_and_run("consumer-keys", [obj])
    obj = check.compile_source(fixture.with_name("models.cpp"), required=[paths[k] for k in models])
    check.link_and_run("models", [obj])


if __name__ == "__main__":
    main()
