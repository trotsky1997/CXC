#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check current definitions for the eight original CPPgm dependencies under one C++29 profile."""
import argparse
from pathlib import Path

from native_s40_check import NativeCheck, ROOT, require, selected_order_headers
from native_s40_cppgm_roles import spec


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path, help="Linux x64 runner preserving absolute paths and cwd")
    parser.add_argument("--installed", action="store_true", help="Use only installed target headers")
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, headers=None if args.installed else selected_order_headers(), edition=29)
    require(len(spec) == 8 and sum(len(row[3]) for row in spec) == 11, "incomplete CPPgm role list")
    for name, role, _, symbols in spec:
        check.compile_source(ROOT / "dev/src" / (role + ".cpp"), name, symbols=symbols)


if __name__ == "__main__":
    main()
