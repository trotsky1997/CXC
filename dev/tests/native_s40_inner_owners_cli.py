#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Cold ordinary Native G1 checks for the CP170 inner compiler dependencies."""
import argparse
import os
from pathlib import Path

from native_s40_check import NativeCheck


ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / "dev/src"
FIXTURES = ROOT / "dev/tests/fixtures/native_inner_owners"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path, help="Linux x64 runner preserving absolute paths and cwd")
    parser.add_argument("--installed", action="store_true", help="Verify installed headers without an overlay")
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, headers=None if args.installed else {
        "algorithm": ROOT / "sdk/native-minimal/freestanding-headers/include/algorithm",
        "cx/algorithm_primitives.hpp": ROOT / "sdk/runtime/include/cx/algorithm_primitives.hpp",
    })
    calls = [check.order_header("algorithm"), check.order_header("cx/algorithm_primitives.hpp")]
    paths = [SRC / "support/compile_facts_path.h"]
    check.compile_source(SRC / "gpu_compile/native_compile_facts.cpp", required=paths,
                         symbols=["_ZN3cxc11gpu_compile23same_compile_facts_pathERKSsS2_"])
    check.compile_source(SRC / "syntax/parser_state.cpp", required=calls,
                         symbols=["_ZNK6syntax11ParserState8countersEv"])
    check.compile_source(SRC / "sema/lookup.cpp", required=calls,
                         symbols=["_ZN4sema10NameLookup7reserveEj"])

    work = check.work
    (work / "real/child").mkdir(parents=True)
    (work / "real/leaf").write_bytes(b"body")
    (work / "real/other").write_bytes(b"body")
    os.link(work / "real/leaf", work / "hard-link")
    (work / "file-link").symlink_to("real/leaf")
    (work / "dir-link").symlink_to("real/child")
    (work / "loop").symlink_to("loop")
    check.link_and_run("paths", [check.compile_source(FIXTURES / "paths.cpp", required=paths)])
    if (work / "real/out").exists() or (work / "out").exists():
        raise SystemExit("alias check unexpectedly created an output file")
    check.link_and_run("merge", [check.compile_source(FIXTURES / "merge.cpp", required=calls)])


if __name__ == "__main__":
    main()
