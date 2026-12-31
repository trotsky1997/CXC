#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise the selected UTF-8 path API and copy complete private directory trees."""
import argparse
import json
import os
from pathlib import Path
import stat
import subprocess

from native_s40_check import NativeCheck, ROOT, require
from native_s40_weakly_canonical_cli import HEADERS


def seed(root):
    (root / "source/sub/deep").mkdir(parents=True)
    (root / "source").chmod(0o700)
    (root / "source/file").write_bytes(b"top\0level")
    (root / "source/sub/deep/file").write_bytes(bytes(range(256)) * 33)
    (root / "source/alias").symlink_to("sub/deep/file")
    (root / "source/broken").symlink_to("no-file")


def snapshot(root):
    records = {}
    for item in sorted(root.rglob("*")):
        name = str(item.relative_to(root))
        # Self-copy and cycles are selected-only rejection tests.
        if name.split("/", 1)[0] in ("cycle", "cycle-out", "cycle-preserved"):
            continue
        mode = stat.S_IMODE(item.lstat().st_mode)
        if item.is_symlink():
            target = os.readlink(item)
            if target.startswith(str(root) + "/"):
                target = "$ROOT" + target[len(str(root)):]
            records[name] = ("link", mode, target)
        elif item.is_file():
            records[name] = ("file", mode, item.read_bytes())
        else:
            require(item.is_dir(), f"unexpected directory entry {item}")
            records[name] = ("directory", mode)
    for name in ("kept", "skip", "mode"):
        require(records[name] == ("directory", 0o700), f"lost source mode: {name}")
    require(records["all/sub/deep/file"] == records["source/sub/deep/file"], "lost copied data")
    return records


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
    lib = check.sysroot / "usr/lib/cxc"
    include = lib / "freestanding-fs-paths/include"
    inputs = []
    for name, source in HEADERS.items():
        inputs.append(include / name)
        require(source.read_bytes() == inputs[-1].read_bytes(), f"stale installed {name}")
    units = lib / "freestanding-string/include/cx/native_code_unit_string.hpp"
    require(units.read_bytes() == (ROOT / "sdk/runtime/include/cx" / units.name).read_bytes(),
            "stale code unit strings")
    inputs.append(units)
    native = check.work / "selected"
    reference = check.work / "reference"
    seed(native)
    seed(reference)
    report = {}
    for name in ("utf8", "copy"):
        source = ROOT / ("dev/tests/fixtures/native_fs_" + name) / "main.cpp"
        obj = check.compile_source(source, name=name, required=inputs)
        check.link_and_run(name, [obj], args=[native] if name == "copy" else [])
        proof = json.loads((check.work / (name + ".proof.json")).read_text())["proof"]
        if name == "copy":
            require(proof["sdkFsPathsMembersDecoded"] == 4 and proof["sdkFsPathsMembersSelected"] == 3,
                    "expected the selected path, canonical and directory providers")
        target = check.work / (name + ".control")
        build = [args.host_cxx, "-std=c++23", "-Wno-deprecated-declarations", "-O0", str(source), "-o", str(target)]
        subprocess.run(build, check=True, timeout=150)
        host_prefix = [args.host_runner.resolve(strict=True)] if args.host_runner else []
        run = [*host_prefix, target]
        if name == "copy":
            run.append(reference)
        result = subprocess.run(run, cwd=check.work, capture_output=True, timeout=45)
        require(result.returncode == 42 and not result.stdout and not result.stderr, f"host failed: {result}")
        report[name] = {"build": build, "exitCode": 42, "targetBytes": proof["executableBytes"]}
    expected = snapshot(reference)
    actual = snapshot(native)
    mismatch = [name for name in sorted(set(expected) | set(actual)) if expected.get(name) != actual.get(name)]
    require(not mismatch, f"copy differential mismatch: {mismatch}")
    report["entries"] = len(expected)
    (check.work / "comparison.json").write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report))


if __name__ == "__main__":
    main()
