#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Real input-calendar, directory and file operations against a Linux host."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess

from native_s40_check import NativeCheck, ROOT, require


FIXTURES = ROOT / "dev/tests/fixtures/native_linux_calendar"
ZONES = ("America/New_York", "Asia/Kathmandu", "Australia/Lord_Howe", "Pacific/Apia",
         "Europe/London", "Africa/Casablanca")


def seed(parent):
    # The selected runner and host use exactly the same bytes, independent
    # of whether the compiler's container image ships a zone database.
    zones = parent / "zones"
    for name in ZONES:
        target = zones / name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(Path("/usr/share/zoneinfo") / name, target)
    image = (zones / ZONES[0]).read_bytes()
    (zones / "bad-size").write_bytes(image[:28] + b"\xff" * 16)
    (zones / "truncated").write_bytes(image[:98])
    (zones / "bad-footer").write_bytes(image[:-1] + b"X")
    header = b"TZif" + bytes(16) + struct.pack(">6I", 0, 0, 0, 1, 1, 4)
    (zones / "bad-index").write_bytes(header + bytes(4) + b"\x02" + bytes(6) + b"UTC\0")
    entries = parent / "entries"
    (entries / "child").mkdir(parents=True)
    (entries / "file").write_bytes(b"x")
    (entries / "alias").symlink_to("file")
    (entries / ("x" * 255)).touch()
    for i in range(512):
        (entries / f"file-{i}").touch()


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
    for parent in (check.work, reference):
        seed(parent)
    includes = check.sysroot / "usr/lib/cxc"
    platform = includes / "freestanding-platform/include"
    files = includes / "freestanding-fs-paths/include/cx/native_filesystem.hpp"
    view = includes / "freestanding-headers/include/cx/native_string_view.hpp"
    lookup = (args.cx_root / "src/lookup.hpp").resolve(strict=True)
    dependencies = {
        "calendar": [platform / path for path in ("ctime", "cx/native_linux_calendar.hpp", "cx/calendar_civil.hpp")],
        "files": [platform / "dirent.h", platform / "unistd.h", platform / "sys/stat.h", files],
        "lookup": [view],
    }
    report = {}
    for name, required in dependencies.items():
        for path in required:
            source = (ROOT / "sdk/runtime/include/cx" / path.name if path.parent.name == "cx" else
                      ROOT / "sdk/native-minimal/freestanding-platform/include" / path.relative_to(platform))
            require(path.read_bytes() == source.read_bytes(), f"stale {path.name}")
        ext = [lookup] if name == "lookup" else []
        flags = ["-I", str(lookup.parent)] if ext else []
        fixture = FIXTURES / (name + ".cpp")
        obj = check.compile_source(fixture, required=required, flags=flags, external_inputs=ext)
        check.link_and_run(name, [obj])
        proof = json.loads((check.work / (name + ".proof.json")).read_text())["proof"]
        if name != "lookup":
            require(proof["sdkPlatformMembersDecoded"] == 4 and proof["sdkPlatformMembersSelected"] == 1,
                    "expected the selected Linux provider")
        control = reference / (name + ".host")
        build = [args.host_cxx, "-std=c++23", "-O0", *flags, str(fixture), "-o", str(control)]
        subprocess.run(build, check=True, timeout=120)
        result = subprocess.run([control], capture_output=True, cwd=reference, timeout=45)
        require(result.returncode == 42 and not result.stdout and not result.stderr, f"host {name}: {result}")
        report[name] = {"exitCode": result.returncode, "hostBuild": build, "targetBytes": proof["executableBytes"]}
    actual = (check.work / "calendar.bin").read_bytes()
    require(len(actual) == 9360 * 40 and actual == (reference / "calendar.bin").read_bytes(), "calendar mismatch")
    for path in (check.work, reference):
        file = path / "entries/file"
        require(file.stat().st_mode & 0o7777 == 0o400 and file.read_bytes() == b"x", "incorrect permissions")
    report["calendar"].update({"records": 9360, "bytes": len(actual),
                               "sha256": hashlib.sha256(actual).hexdigest(),
                               "tzif": {z: hashlib.sha256((check.work / "zones" / z).read_bytes()).hexdigest()
                                        for z in ZONES}})
    (check.work / "comparison.json").write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report))


if __name__ == "__main__":
    main()
