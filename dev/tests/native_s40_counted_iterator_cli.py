#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise counted iterators and the default sentinel in the selected SDK."""
import argparse
import json
from pathlib import Path
import subprocess

from native_s40_check import NativeCheck, ROOT, require


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    fixture = ROOT / "dev/tests/fixtures/native_counted_iterator"
    header = check.sysroot / "usr/lib/cxc/freestanding-headers/include/iterator"
    require(header.read_bytes() == (ROOT / "sdk/native-minimal/freestanding-headers/include/iterator").read_bytes(),
            "installed iterator differs from the selected header")
    obj = check.compile_source(fixture / "main.cpp", required=[header], course_object=True)
    check.link_and_run("counted", [obj])
    check.reject_semantic(fixture / "immutable.cpp", "assignment to something that is not a modifiable lvalue")
    for code in ("negative", "exhausted", "range", "overflow"):
        argv = [*check.runner, str(check.work / "counted.app"), code]
        run = subprocess.run(argv, cwd=check.work, capture_output=True, env=check.env, timeout=30)
        (check.work / (code + ".json")).write_text(json.dumps({
            "argv": argv, "rc": run.returncode, "stdout": run.stdout.decode(errors="replace"),
            "stderr": run.stderr.decode(errors="replace")}, indent=2) + "\n")
        require(not run.stdout and run.returncode in (-4, 132), f"{code} did not trap: {run.returncode}")
        print(code, "SIGILL")


if __name__ == "__main__":
    main()
