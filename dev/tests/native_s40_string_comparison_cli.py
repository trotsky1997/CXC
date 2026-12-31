#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Verify narrow string comparison deduction and the CX artifact report's package filter."""
import argparse
from pathlib import Path

from native_s40_check import NativeCheck, ROOT


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--installed", action="store_true")
    parser.add_argument("--cx-root", type=Path, help="Also compile and run the CX artifact report")
    args = parser.parse_args()
    name = "cx/native_char_string.hpp"
    overlay = None if args.installed else {name: ROOT / "sdk/runtime/include" / name}
    check = NativeCheck(args.compiler, args.directory, args.runner, overlay, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    selected = check.order_header(name)
    cases = ROOT / "dev/tests/fixtures/native_s40_string_comparison"
    test = check.compile_source(cases / "comparison.cpp", required=[selected])
    check.link_and_run("comparison", [test])
    check.reject_semantic(cases / "ambiguous.cpp", "ambiguous overloaded comparison")
    check.reject_semantic(cases / "conversion_only.cpp", "invalid operands to a comparison")
    if args.cx_root:
        root = args.cx_root.resolve(strict=True)
        src, support, vendor = root / "src", root / "support", root / "third_party/include"
        files = [src / file for file in ("cx.hpp", "filesystem.hpp", "machine.hpp", "msvc_backend.hpp",
                                         "msvc_artifacts.hpp")]
        files.extend(support / f"cx/json_{file}.hpp" for file in ("profile", "linux_path", "hex", "decimal", "ascii"))
        files.append(vendor / "nlohmann/json.hpp")
        flags = ("-I", src, "-I", support, "-I", vendor)
        objects = [check.compile_source(file, required=[selected], flags=flags, external_inputs=files)
                   for file in (src / "msvc_artifacts.cpp", cases / "project.cpp")]
        check.link_and_run("project", objects)


if __name__ == "__main__":
    main()
