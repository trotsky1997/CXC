# SPDX-License-Identifier: Apache-2.0
"""Common harness for selected ordinary Native SDK headers and a separate C++23 control."""
import argparse
import json
from pathlib import Path
import subprocess

from native_s40_check import NativeCheck, ROOT, require


def run_cases(group, cases, *, component=None, workers=(), refusals=()):
    parser = argparse.ArgumentParser()
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--host-cxx", default="c++")
    parser.add_argument("--host-runner", type=Path)
    args = parser.parse_args()
    fixture = ROOT / "dev/tests/fixtures" / ("native_" + group)
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    runner = [args.host_runner.resolve(strict=True)] if args.host_runner else []
    for name, headers in cases.items():
        inputs = []
        for header in headers:
            prefix = Path("freestanding-" + component) / "include"
            installed = check.sysroot / "usr/lib/cxc" / prefix / header
            source = ROOT / "sdk/native-minimal" / prefix / header
            if header.startswith("cx/"):
                source = ROOT / "sdk/runtime/include" / header
            require(source.read_bytes() == installed.read_bytes(), f"stale selected {header}")
            inputs.append(installed)
        src = fixture / (name + ".cpp")
        obj = check.compile_source(src, required=inputs)
        check.link_and_run(name, [obj])
        if name in workers:
            proof = json.loads((check.work / (name + ".proof.json")).read_text())["proof"]
            require(proof["runtimeWorkerLease"] and proof["sdkWorkerMembersDecoded"] == 4 and
                    2 <= proof["sdkWorkerMembersSelected"] <= 4, f"missing worker for {name}")
            for repeat in range(2):
                check.run(f"{name}-repeat-{repeat}", [check.work / (name + ".app")], expected=42)
        host = check.work / (name + ".control")
        command = [args.host_cxx, "-std=c++23", "-O0", "-pthread", src, "-o", host]
        subprocess.run(command, cwd=check.work, check=True, timeout=120)
        result = subprocess.run([*runner, host], cwd=check.work, capture_output=True, timeout=45)
        require(result.returncode == 42 and not result.stdout, f"control failed: {result}")
        (check.work / (name + ".control.json")).write_text(json.dumps({
            "argv": list(map(str, command)), "rc": result.returncode}) + "\n")
    for name, message in refusals:
        src = fixture / (name + ".cpp")
        check.reject_semantic(src, message)
        control = subprocess.run([args.host_cxx, "-std=c++23", "-fsyntax-only", src],
                                 cwd=check.work, capture_output=True, timeout=90)
        require(control.returncode == 1, f"control did not reject {name}")
        (check.work / (name + ".control.stderr")).write_bytes(control.stderr)
    print(group, len(cases), "Native and host checks,", len(refusals), "refusals passed")
