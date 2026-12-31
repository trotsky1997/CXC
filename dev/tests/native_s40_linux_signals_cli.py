#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Signal delivery and restoration, child wait status, and real Linux randomness for CX nonce()."""
import argparse
import json
from pathlib import Path
import subprocess

from native_s40_check import NativeCheck, ROOT, require


FIXTURE = ROOT / "dev/tests/fixtures/native_linux_signals"


def nonce(check, project, random):
    cx = project.resolve(strict=True)
    src, support, vendor = cx / "src", cx / "support", cx / "third_party/include"
    flags = ("-I", src, "-I", support, "-I", vendor)
    common = [src / name for name in ("cx.hpp", "filesystem.hpp", "machine.hpp")]
    common.append(vendor / "nlohmann/json.hpp")
    common.extend(support / f"cx/json_{name}.hpp" for name in ("profile", "linux_path", "hex", "decimal", "ascii"))
    sources = [check.compile_source(src / "system_primitives.cpp", required=[random], flags=flags,
                                    external_inputs=[*common, src / "codec.hpp"]),
               check.compile_source(src / "codec.cpp", flags=flags,
                                    external_inputs=[src / "codec.hpp", src / "codec_padding.hpp"]),
               check.compile_source(FIXTURE / "nonce.cpp", flags=flags, external_inputs=common)]
    check.link_and_run("nonce", sources)
    proof = json.loads((check.work / "nonce.proof.json").read_text())["proof"]
    require(proof["sdkPlatformMembersSelected"] == 1, "missing getrandom provider")
    return proof["executableBytes"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--host-cxx", default="g++")
    parser.add_argument("--host-runner", type=Path)
    parser.add_argument("--cx-root", type=Path, help="Also build and execute production CX nonce and hex encoding")
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    include = check.sysroot / "usr/lib/cxc/freestanding-platform/include"
    required = []
    for name in ("sys/random.h", "sys/wait.h", "signal.h", "csignal", "unistd.h"):
        path = include / name
        source = ROOT / "sdk/native-minimal/freestanding-platform/include" / name
        require(path.read_bytes() == source.read_bytes(), f"stale {name}")
        required.append(path)
    runtime = ROOT / "sdk/runtime"
    required.extend([include / "cx/native_linux_io.hpp", runtime / "kernel.hpp"])
    source = FIXTURE / "main.cpp"
    obj = check.compile_source(source, required=required, flags=("-I", runtime))
    check.link_and_run("signals", [obj])
    proof = json.loads((check.work / "signals.proof.json").read_text())["proof"]
    require(proof["sdkPlatformMembersDecoded"] == 4 and proof["sdkPlatformMembersSelected"] == 1,
            "expected selected platform provider")
    control = check.work / "control"
    build = [args.host_cxx, "-std=c++23", "-O0", str(source), "-o", str(control)]
    subprocess.run(build, check=True, timeout=120)
    prefix = [args.host_runner.resolve(strict=True)] if args.host_runner else []
    result = subprocess.run([*prefix, control], capture_output=True, cwd=check.work, timeout=45)
    require(result.returncode == 42 and not result.stdout and not result.stderr, f"host failed: {result}")
    report = {"hostBuild": build, "exitCode": 42, "targetBytes": proof["executableBytes"],
              "sourceHeaders": False, "internalForkFixture": True}
    if args.cx_root:
        report["nonceBytes"] = nonce(check, args.cx_root, include / "sys/random.h")
        report["nonceFormatChecks"] = 32
    (check.work / "comparison.json").write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report))


if __name__ == "__main__":
    main()
