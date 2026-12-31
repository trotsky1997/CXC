#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check promise construction and destruction in nonzero Native coroutine frames."""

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
    check.base.extend(("-nostdinc", "-nostdinc++"))
    fixtures = ROOT / "dev/tests/fixtures/native_coroutine_promise"
    coroutine = check.sysroot / "usr/lib/cxc/freestanding-headers/include/coroutine"
    obj = check.compile_source(fixtures / "initialized.cpp", required=[coroutine])
    check.link_and_run("promise", [obj])
    check.reject_semantic(fixtures / "deleted.cpp", "use of a deleted function")


if __name__ == "__main__":
    main()
