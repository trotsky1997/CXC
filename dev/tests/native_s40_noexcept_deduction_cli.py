#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Deduce a return type through a noexcept member pointer and preserve conditional noexcept deduction."""
import argparse
from pathlib import Path
from native_s40_check import NativeCheck, ROOT


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--cx-root", type=Path, help="Also exercise the original CX ByteCursor")
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    cases = ROOT / "dev/tests/fixtures/native_noexcept_deduction"
    check.link_and_run("fixed", [check.compile_source(cases / "main.cpp")])
    check.reject_semantic(cases / "throwing.cpp", "no viable function for the call")
    if args.cx_root:
        support = args.cx_root.resolve(strict=True) / "support"
        headers = [support / "cx/safety.hpp"]
        headers.extend(support / "cx/core" / f"{name}.hpp" for name in (
            "byte_cursor", "binary", "text", "bounded", "integer_concept", "result", "result_format",
            "checked_integer_ops", "bounded_order", "utf8_validation", "buffer"))
        obj = check.compile_source(cases / "cursor.cpp", flags=("-I", support), external_inputs=headers)
        check.link_and_run("cursor", [obj])


if __name__ == "__main__":
    main()
