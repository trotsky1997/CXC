#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise Linux watch events, supervised child, real CX mappings and mtime receipts."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess

from native_s40_check import NativeCheck, ROOT, require

FIXTURES = ROOT / "dev/tests/fixtures/native_linux_watch"


def seed(root):
    (root / "watch").mkdir()
    (root / "alias").symlink_to("watch")
    for name, stamp in (("newest", 1700000000123456789), ("prior", 1700000000123456788),
                        ("before", -1), ("zero", 0)):
        path = root / name
        path.touch()
        os.utime(path, ns=(stamp, stamp))
        require(path.stat().st_mtime_ns == stamp, "test requires a nanosecond-resolution filesystem")
    (root / "cycle").symlink_to("cycle")
    (root / "newest-link").symlink_to("newest")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--cx-root", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--host-cxx", default="g++")
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    reference = check.work / "reference"
    reference.mkdir()
    for directory in (check.work, reference):
        seed(directory)
    includes = check.sysroot / "usr/lib/cxc"
    platform = includes / "freestanding-platform/include"
    filesystem = includes / "freestanding-fs-paths/include/cx/native_filesystem.hpp"
    unique = includes / "freestanding-memory/include/cx/native_unique_ptr.hpp"
    for name in ("sys/inotify.h", "sys/prctl.h", "sys/mman.h", "unistd.h", "fcntl.h"):
        source = ROOT / "sdk/native-minimal/freestanding-platform/include" / name
        require((platform / name).read_bytes() == source.read_bytes(), f"stale {name}")
    for path in (filesystem, unique, platform / "cx/native_linux_io.hpp"):
        source = ROOT / "sdk/runtime/include/cx" / path.name
        require(path.read_bytes() == source.read_bytes(), f"stale {path.name}")
    support = args.cx_root.resolve(strict=True) / "support"
    cx, core, fs = (support / name for name in ("cx", "cx/core", "cx/fs"))
    flags = ["-I", str(support)]
    base = [cx / "safety.hpp", *(core / (name + ".hpp") for name in
                                ("text", "bounded", "integer_concept", "result", "result_format",
                                 "checked_integer_ops", "bounded_order", "utf8_validation"))]
    read = [fs / "mapped_file.hpp"]
    write = [fs / "mapped_write.hpp", fs / "file.hpp", core / "path.hpp", core / "owned_text.hpp", core / "stream.hpp"]
    mapping = [platform / "sys/mman.h", platform / "unistd.h", platform / "fcntl.h", filesystem, unique]
    sources = [fs / "mapped_file.cpp", fs / "mapped_write.cpp"]
    providers = [check.compile_source(src, required=mapping, flags=flags, external_inputs=base + deps)
                 for src, deps in zip(sources, (read, write), strict=True)]
    report = {}
    for role, required in (("watch", [platform / name for name in ("sys/inotify.h", "sys/prctl.h", "unistd.h")]),
                           ("map", mapping), ("mtime", [filesystem])):
        fixture = FIXTURES / (role + ".cpp")
        external = base + read + write if role == "map" else []
        obj = check.compile_source(fixture, required=required, flags=flags, external_inputs=external)
        check.link_and_run(role, [obj, *providers] if role == "map" else [obj])
        proof = json.loads((check.work / (role + ".proof.json")).read_text())["proof"]
        require(proof["sdkPlatformMembersDecoded"] == 4 and proof["sdkPlatformMembersSelected"] == 1,
                f"missing {role} Linux provider")
        control = reference / (role + ".host")
        build = [args.host_cxx, "-std=c++23", "-O0", *flags, str(fixture)]
        if role == "map":
            build.extend(map(str, sources))
        build += ["-o", str(control)]
        subprocess.run(build, check=True, timeout=150)
        result = subprocess.run([control], capture_output=True, cwd=reference, timeout=60)
        require(result.returncode == 42 and not result.stdout and not result.stderr, f"host {role}: {result}")
        report[role] = {"exitCode": result.returncode, "hostBuild": build, "targetBytes": proof["executableBytes"]}
    expected = bytearray(4096) + bytearray((n * 19 + 3) & 255 for n in range(8193))
    expected[4089], expected[8195] = 15, 37
    for directory in (check.work, reference):
        require((directory / "map").read_bytes() == expected, "file mapping contents differ")
        require(not any((directory / "watch").iterdir()), "watch directory must be empty")
    report["map"].update({"size": len(expected), "sha256": hashlib.sha256(expected).hexdigest()})
    (check.work / "comparison.json").write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report))


if __name__ == "__main__":
    main()
