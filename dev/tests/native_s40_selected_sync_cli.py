#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Selected CPU concurrency through the real worker lease, kernel waits and native atomics."""
import argparse
import json
from pathlib import Path
import subprocess

from native_s40_check import NativeCheck, ROOT, require

FIXTURE = ROOT / "dev/tests/fixtures/native_selected_sync"
HEADERS = {name: ROOT / "sdk/native-minimal/freestanding-worker/include" / name
           for name in ("thread", "mutex", "condition_variable", "stop_token")}
for header in ("mutex.hpp", "stop_token.hpp", "jthread.hpp", "condition_state.hpp", "condition_variable.hpp"):
    HEADERS["cx/" + header] = ROOT / "sdk/runtime/include/cx" / header
HEADERS["atomic"] = ROOT / "sdk/native-minimal/freestanding-headers/include/atomic"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--host-cxx", default="c++")
    parser.add_argument("--host-runner", type=Path)
    parser.add_argument("--source-headers", action="store_true")
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, HEADERS if args.source_headers else {}, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    components = check.sysroot / "usr/lib/cxc"
    worker = components / "freestanding-worker/include"
    inputs = [worker / "cx/native_worker.hpp"]
    for name, source in HEADERS.items():
        parent = components / "freestanding-headers/include" if name == "atomic" else worker
        path = (check.headers if args.source_headers else parent) / name
        require(source.read_bytes() == path.read_bytes(), f"stale selected {name}")
        inputs.append(path)
    obj = check.compile_source(FIXTURE / "main.cpp", required=inputs)
    host = check.work / "control"
    subprocess.run([args.host_cxx, "-std=c++23", "-O0", "-pthread", FIXTURE / "main.cpp", "-o", host],
                   cwd=check.work, check=True, timeout=120)
    runner = [args.host_runner.resolve(strict=True)] if args.host_runner else []
    result = subprocess.run([*runner, host], cwd=check.work, capture_output=True, timeout=45)
    require(result.returncode == 42 and not result.stdout, f"host failed: {result}")
    check.link_and_run("workers", [obj])
    proof = json.loads((check.work / "workers.proof.json").read_text())["proof"]
    require(proof["runtimeWorkerLease"] and proof["sdkWorkerMembersDecoded"] == 4 and proof["sdkWorkerMembersSelected"] == 3
            and proof["sdkStdioMembersSelected"] > 0, "missing worker leases, TLS or runtime waits")
    for i in range(4):
        check.run("repeat-" + str(i), [check.work / "workers.app"], expected=42)
    for case in ("copy", "bool_arithmetic", "detach"):
        source = FIXTURE / (case + ".cpp")
        product = check.work / (case + ".o")
        diag = check.work / (case + ".diag.json")
        check.run(case, [*check.base, f"--diagnostic-facts={diag}", "-c", source, "-o", product], expected=1)
        report = json.loads(diag.read_text())
        require(report["complete"] and not report["accepted"] and not product.exists() and
                any(row["stage"] == "semantic" and row["location"]["file"] == str(source)
                    for row in report["diagnostics"]), f"incorrect refusal of {case}")
    print("5 runs of 4 live workers and 4096 synchronized increments, 3 refusal controls passed")


if __name__ == "__main__":
    main()
