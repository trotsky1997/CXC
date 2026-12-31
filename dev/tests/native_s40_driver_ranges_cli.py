#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise production CPU loop discovery, SmallList moves and selected ranges."""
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
    parser.add_argument("--host-cxx", default="g++")
    parser.add_argument("--host-runner", type=Path)
    args = parser.parse_args()

    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    fixture = ROOT / "dev/tests/fixtures/native_driver_ranges"
    sources = [fixture / "main.cpp", *(ROOT / "dev/src/gpu_compile" / (name + ".cpp") for name in
                                      ("lowir_loops", "dominators", "reachability"))]
    objects = [check.compile_source(path) for path in sources]
    check.link_and_run("ranges", objects)
    rejected = check.work / "cv.o"
    result = check.run("reject-cv", [*check.base, "-c", fixture / "cv.cpp", "-o", rejected], expected=1)
    require(not rejected.exists() and b"cv.cpp" in result.stderr and b"include file" not in result.stderr,
            "vector<int*> accepted an input that discards const or failed before overload resolution")

    host = check.work / "control"
    command = [args.host_cxx, "-std=c++23", "-O0", "-I" + str(ROOT / "dev/src"),
               *map(str, sources), "-o", str(host)]
    subprocess.run(command, check=True, timeout=180)
    run = ([str(args.host_runner.resolve(strict=True))] if args.host_runner else []) + [str(host)]
    reference = subprocess.run(run, cwd=check.work, capture_output=True, timeout=60)
    require(reference.returncode == 42 and not reference.stdout, f"host failure: {reference}")
    report = {"reference": command, "run": run, "rc": reference.returncode,
              "objects": [item.name for item in objects], "rejected": ["cv.cpp"]}
    (check.work / "comparison.json").write_text(json.dumps(report, indent=2) + "\n")
    print("ranges: hosted and Native CPU loop forests, ownership and ranges agree")


if __name__ == "__main__":
    main()
