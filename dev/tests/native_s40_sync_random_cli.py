#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Cross-TU synchronized emission under contention and exact deterministic engine sequences."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

from native_s40_check import NativeCheck, ROOT, require


FIXTURE = ROOT / "dev/tests/fixtures/native_sync_random"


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
    summary = {}
    for group, component, public, header, files in (
            ("sync", "worker", "syncstream", "syncstream.hpp", ["streams.cpp", "writer.cpp"]),
            ("engines", "vector", "random", "random_engines.hpp", ["engines.cpp"])):
        rel = f"freestanding-{component}/include"
        include = check.sysroot / "usr/lib/cxc" / rel
        inputs = [include / public, include / "cx" / header]
        originals = [ROOT / "sdk/native-minimal" / rel / public, ROOT / "sdk/runtime/include/cx" / header]
        for installed, original in zip(inputs, originals):
            require(installed.read_bytes() == original.read_bytes(), f"stale installed {installed.name}")
        sources = [FIXTURE / file for file in files]
        objects = [check.compile_source(source, required=inputs) for source in sources]
        target = check.work / (group + ".app")
        facts = check.work / (group + ".proof.json")
        check.run(group + "-link", [*check.base, "--linker=cxclinker", "--link-facts", facts,
                                    *objects, "-o", target])
        proof = json.loads(facts.read_text())["proof"]
        require(proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and
                proof["linker"] == "cxclinker" and proof["sdkSysroot"] == str(check.sysroot) and
                proof["target"] == "linux-x86_64" and proof["executableBytes"] == target.stat().st_size,
                f"wrong link provider: {group}")
        control = check.work / (group + ".host")
        command = [args.host_cxx, "-std=c++23", "-O0", "-pthread", *map(str, sources), "-o", str(control)]
        subprocess.run(command, check=True, timeout=120)
        run = [args.host_runner.resolve(strict=True)] if args.host_runner else []
        host = subprocess.run([*run, control], capture_output=True, cwd=check.work, timeout=45)
        require(host.returncode == 42, f"host failed: {host.returncode}")
        (check.work / (group + ".reference")).write_bytes(host.stdout)
        result = check.run(group + "-run", [target], expected=42)
        require(host.stdout == result.stdout, f"byte mismatch: {group}")
        if group == "sync":
            require(not result.stdout and proof["runtimeWorkerLease"], "missing worker lease")
            for i in range(11):
                repeat = check.run("repeat-" + str(i), [target], expected=42)
                require(not repeat.stdout, "unexpected synchronized emission")
        else:
            require(len(result.stdout.splitlines()) == 24576, "missing engine results")
        summary[group] = {"bytes": len(host.stdout), "targetBytes": target.stat().st_size,
                          "sha256": hashlib.sha256(host.stdout).hexdigest(), "command": command,
                          "exitCode": 42, "runs": 12 if group == "sync" else 1}
    (check.work / "comparison.json").write_text(json.dumps(summary, indent=2) + "\n")
    print(json.dumps(summary))


if __name__ == "__main__":
    main()
