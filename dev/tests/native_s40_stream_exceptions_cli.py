#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check selected byte-stream masks and typed propagation of buffer failures."""
import argparse
from pathlib import Path

from native_s40_check import NativeCheck, ROOT


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    fixture = ROOT / "dev/tests/fixtures/native_stream_exceptions/main.cpp"
    required = [check.decimal_header(name) for name in ("native_ios.hpp", "ostream.hpp", "istream.hpp")]
    obj = check.compile_source(fixture, required=required, course_object=True)
    check.link_and_run("exceptions", [obj])


if __name__ == "__main__":
    main()
