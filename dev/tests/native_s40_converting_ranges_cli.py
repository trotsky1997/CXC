#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Verify selected converting map and vector constructors and byte-preserving string assignment."""
import argparse
from pathlib import Path

from native_s40_check import NativeCheck, ROOT, selected_order_headers


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--installed", action="store_true")
    parser.add_argument("--cx-root", type=Path, help="Also run conversions through CX's production JSON profile")
    args = parser.parse_args()
    headers = selected_order_headers()
    sources = {path: headers[path] for path in ("cx/native_map.hpp", "cx/native_vector.hpp", "cx/native_char_string.hpp")}
    check = NativeCheck(args.compiler, args.directory, args.runner, None if args.installed else sources, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    required = [check.order_header(name) for name in sources]
    cases = ROOT / "dev/tests/fixtures/native_s40_converting_ranges"
    test = check.compile_source(cases / "lifetimes.cpp", required=required)
    check.link_and_run("lifetimes", [test])
    for name in ("not_pair", "proxy"):
        check.reject_semantic(cases / (name + ".cpp"), "no viable function for the call")
    for name in ("mutable", "widen"):
        check.reject_semantic(cases / (name + ".cpp"), "static assertion failed",
                              location=check.order_header("cx/native_vector.hpp"))
    if args.cx_root:
        root = args.cx_root.resolve(strict=True)
        support, vendor = root / "support", root / "third_party/include"
        files = [support / f"cx/json_{file}.hpp" for file in ("profile", "linux_path", "hex", "decimal", "ascii")]
        files.append(vendor / "nlohmann/json.hpp")
        obj = check.compile_source(cases / "project.cpp", required=required,
                                   flags=("-I", support, "-I", vendor), external_inputs=files)
        check.link_and_run("project", [obj])


if __name__ == "__main__":
    main()
