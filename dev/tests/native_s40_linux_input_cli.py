#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise the installed Linux input provider with real compiler readers and image writers."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import stat
import subprocess
import tempfile

from native_s40_check import NativeCheck, ROOT, require
from native_s40_output_transaction_archive_cli import wrong_export

SRC = ROOT / "dev/src"
MAIN = ROOT / "dev/tests/fixtures/native_linux_input/main.cpp"
OWNERS = ["driver/native_cpp2", "driver/native_cpp2_source_map",
          "native/image/executable_file", "native/image/arm64_macho", "native/image/macho_executable",
          "native/image/macho_signature", "native/object/elf_object_reader", "native/object/object_file",
          "preprocess/source/source_files", "preprocess/source/source_buffer", "preprocess/source/translation_reader",
          "preprocess/source/tu_dependency_facts", "support/unicode/utf8"]
EXPORTS = {"open": b"_ZN2cx6native15open_read_inputEPKcm",
           "stat": b"_ZN2cx6native18regular_input_infoEiRNS0_16RegularInputInfoE",
           "mode": b"_ZN2cx6native19set_executable_modeEPKcm",
           "realtime-ns": b"_ZN2cx6native16read_realtime_nsERy"}


def inspect(check):
    sdk = check.compiler.parent.parent
    args = ["sdk", "inspect", "--root", sdk, "--target", "linux-x64", "--json", "--component", "freestanding-runtime"]
    report = json.loads(check.run("inspect", [check.compiler, *args]).stdout)
    platform = report["components"]["freestanding-platform"]
    require(report["accepted"] and platform["scope"] == "native-linux-platform-paths-v13" and
            platform["headerFiles"] == 49 and platform["archiveMembers"] == 4, "unexpected installed platform")
    header = Path(platform["includePath"]) / "cx/native_platform_linux.hpp"
    require(header.read_bytes() == (ROOT / "sdk/runtime/include/cx/native_platform_linux.hpp").read_bytes(),
            "stale platform declarations")
    with tempfile.TemporaryDirectory(dir=check.work) as temp:
        copy = Path(temp) / "sdk"
        shutil.copytree(sdk, copy)
        archive = copy / Path(platform["archive"]).relative_to(sdk)
        original = archive.read_bytes()
        args[3] = copy
        for label, symbol in EXPORTS.items():
            archive.write_bytes(wrong_export(original, symbol))
            result = check.run("wrong-" + label, [copy / "bin/cxc", *args], expected=2)
            require(not result.stdout.strip() and b"unexpected or non-callable export" in result.stderr,
                    "altered platform callable passed discovery or produced the wrong refusal")
    return header


def seed(work, sample):
    (work / "source").write_bytes(b"main: () -> int = 42;\n")
    os.link(work / "source", work / "hard")
    (work / "symlink").symlink_to("source")
    (work / "loop").symlink_to("loop")
    os.mkfifo(work / "fifo")
    for name in ("empty", "denied", "mode"):
        (work / name).touch()
    (work / "denied").chmod(0)
    (work / "mode-link").symlink_to("mode")
    (work / "replace").write_bytes(b"wasold")
    data = bytes(range(256)) * 1024
    (work / "exact").write_bytes(data)
    (work / "too-big").write_bytes(data + b"x")
    shutil.copyfile(sample, work / "sample.o")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--host-cxx", default="c++")
    parser.add_argument("--host-runner", type=Path)
    parser.add_argument("--check-permissions", action="store_true",
                        help="require EACCES; both runners must lack permission-bypass capabilities")
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base.extend(["-nostdinc", "-nostdinc++"])
    header = inspect(check)
    # These three consumers are compiled independently; the focused program
    # links the actual readers and all platform-specific image writers below.
    for unit in ("preprocess/resource_embedding", "wasm/archive", "wasm/backend"):
        check.compile_source(SRC / (unit + ".cpp"))
    sources = [SRC / (unit + ".cpp") for unit in OWNERS]
    objects = [check.compile_source(source) for source in sources]
    objects.append(check.compile_source(MAIN, "input", required=[header, SRC / "support/native_regular_input.h"]))
    hosted = check.work / "hosted"
    hosted.mkdir()
    control = hosted / "control"
    subprocess.run([args.host_cxx, "-std=c++23", "-O0", "-fno-strict-aliasing", f"-I{SRC}",
                    MAIN, *sources, "-o", control], cwd=hosted, timeout=180, check=True)
    for work in (hosted, check.work):
        seed(work, check.work / "object_file.o")
    extra = ["permissions"] if args.check_permissions else []
    runner = [args.host_runner.resolve(strict=True)] if args.host_runner else []
    host = subprocess.run([*runner, control, *extra], cwd=hosted, capture_output=True, timeout=60)
    require(host.returncode == 42 and not host.stdout and not host.stderr, f"hosted control failed: {host}")
    check.link_and_run("linux-input", objects, args=extra)
    require((check.work / "replace").read_bytes() == b"new" and
            not (check.work / "source").stat().st_mode & 0o111, "invalid replacement or malformed-path mutation")
    results = {"permissions": args.check_permissions, "images": {}}
    for name in ("elf", "arm64-elf", "macho", "arm64-macho", "mode"):
        current, reference = check.work / name, hosted / name
        require(stat.S_IMODE(current.stat().st_mode) == stat.S_IMODE(reference.stat().st_mode) == 0o755,
                f"incorrect mode for {name}")
        data = current.read_bytes()
        require(data == reference.read_bytes() and (data or name == "mode"), f"image mismatch for {name}")
        if name != "mode":
            results["images"][name] = {"bytes": len(data), "sha256": hashlib.sha256(data).hexdigest()}
    (check.work / "comparison.json").write_text(json.dumps(results, indent=2) + "\n")
    print("4 matching image encodings, mode 0755 and 4 platform export refusals passed")


if __name__ == "__main__":
    main()
