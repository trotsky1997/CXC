#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check assignment operand sequencing, references and cleanups across editions."""
import argparse
import json
from pathlib import Path
import subprocess

from native_s40_check import NativeCheck, ROOT, require

FIXTURE = ROOT / "dev/tests/fixtures/native_assignment_order"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--host-cxx", default="c++")
    parser.add_argument("--host-runner", type=Path)
    parser.add_argument("--constexpr-cxx", help="Additional compiler for compile-time sequencing (e.g. clang++)")
    args = parser.parse_args()
    runner = [str(args.host_runner.resolve(strict=True))] if args.host_runner else []
    args.directory.mkdir(parents=True, exist_ok=False)
    for edition in (11, 14, 17, 20, 23):
        check = NativeCheck(args.compiler, args.directory / f"cxx{edition}", args.runner, edition=edition)
        for name in (["main"] if edition == 11 else ["main", "constant"]):
            source = FIXTURE / (name + ".cpp")
            # Do not require another implementation to match the course's
            # unspecified receiver-first choice before C++17.
            if edition >= 17 and name == "constant" and args.constexpr_cxx:
                subprocess.run([args.constexpr_cxx, f"-std=c++{edition}", "-fsyntax-only", source],
                               check=True, cwd=check.work, timeout=60)
            # GCC 15.2 evaluates the overloaded LHS first in its constant
            # interpreter, even though the generated program uses RHS first.
            if edition >= 17 and name == "main":
                control = check.work / (name + "-host")
                argv = [args.host_cxx, f"-std=c++{edition}", "-O0", str(source), "-o", str(control)]
                subprocess.run(argv, check=True, cwd=check.work, timeout=60)
                q = subprocess.run([*runner, control], cwd=check.work, capture_output=True, timeout=60)
                require(q.returncode == 42 and not q.stdout and not q.stderr, f"host control failed: {q}")
                (check.work / (name + "-host.json")).write_text(
                    json.dumps({"argv": argv, "runner": runner, "rc": q.returncode}, indent=2) + "\n")
            obj = check.compile_source(source)
            check.link_and_run(f"cxx{edition}-{name}", [obj])
    print("Native C++11/14 course behavior and C++17/20/23 assignment sequencing PASS")


if __name__ == "__main__":
    main()
