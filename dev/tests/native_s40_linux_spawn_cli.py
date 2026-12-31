#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Run CX child.cpp through real file actions, status reporting and dual-pipe capture."""
import argparse
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile

from native_s40_check import NativeCheck, ROOT, require
from native_s40_cp30_archive_controls_cli import elf


FIXTURE = ROOT / "dev/tests/fixtures/native_linux_spawn/child.cpp"


def seed(work, image):
    directory = work / "next"
    directory.mkdir()
    (directory / "marker").touch()
    (work / "not-a-directory").touch()
    (directory / "owned-probe").symlink_to(image)


def corruptions(original):
    base, _, sections, symbols = elf(original, [b"platform.obj/", b"physmem.obj/", b"system.obj/", b"loopback.obj/"], b"platform.obj/")
    _, name, info, section, value, extent = symbols[b"cx_linux_spawn"]
    require(info == 0x12 and extent == 623 and section, "unexpected spawn entry")
    damaged = bytearray(original)
    damaged[name + 3] ^= 1
    yield "export", damaged, b"unexpected or non-callable export"
    calls = []
    for rel in sections:
        if rel[1] == 4 and rel[7] == section:
            for offset in range(0, rel[5], rel[9]):
                at = base + rel[4] + offset
                place, ident, addend = struct.unpack_from("<QQq", original, at)
                if value <= place < value + extent:
                    require(addend == -4 and ident & 0xffffffff == 4, "unexpected spawn relocation")
                    calls.append((at, place, ident))
    require(len(calls) == 10 and calls[1][2] != calls[0][2], "unexpected spawn call count or targets")
    damaged = bytearray(original)
    struct.pack_into("<Q", damaged, calls[1][0] + 8, calls[0][2])
    yield "target", damaged, b"unexpected spawn call target"
    damaged = bytearray(original)
    site = base + sections[section][4] + calls[1][1] - 1
    require(original[site] == 0xe8, "expected direct call")
    damaged[site] ^= 1
    yield "site", damaged, b"unexpected spawn callsite"


def inspect(check):
    with tempfile.TemporaryDirectory(dir=check.work) as tmp:
        root = Path(tmp) / "relocated"
        shutil.copytree(check.compiler.parent.parent, root)
        command = [root / "bin/cxc", "sdk", "inspect", "--root", root, "--target", "linux-x64",
                   "--component", "freestanding-runtime", "--json"]
        baseline = json.loads(check.run("baseline", command).stdout)
        platform = baseline["components"]["freestanding-platform"]
        require(platform["scope"] == "native-linux-platform-paths-v13" and platform["headerFiles"] == 49 and
                platform["archiveMembers"] == 4, "unexpected Linux platform")
        archive = Path(platform["archive"]).resolve(strict=True)
        require(archive.is_relative_to(root), "must use relocated archive")
        original = archive.read_bytes()
        for label, damaged, message in corruptions(original):
            archive.write_bytes(damaged)
            refused = check.run("wrong-" + label, command, expected=2)
            require(not refused.stdout.strip() and message in refused.stderr,
                    f"wrong refusal for {label}: {refused.stderr}")
        archive.write_bytes(original)
        require(json.loads(check.run("restored", command).stdout)["accepted"], "restoration failed")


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
    check.env.pop("CX_CHILD_PROBE", None)
    cx = args.cx_root.resolve(strict=True)
    src, support, vendor = cx / "src", cx / "support", cx / "third_party/include"
    flags = ("-I", src, "-I", support, "-I", vendor)
    common = [src / name for name in ("child.hpp", "cx.hpp", "filesystem.hpp", "machine.hpp")]
    common.append(vendor / "nlohmann/json.hpp")
    common.extend(support / f"cx/json_{name}.hpp" for name in ("profile", "linux_path", "hex", "decimal", "ascii"))
    include = check.sysroot / "usr/lib/cxc/freestanding-platform/include"
    required = []
    for name in ("poll.h", "spawn.h", "unistd.h", "fcntl.h", "sys/wait.h"):
        path = include / name
        source = ROOT / "sdk/native-minimal/freestanding-platform/include" / name
        require(path.read_bytes() == source.read_bytes(), f"stale {name}")
        required.append(path)
    required.append(include / "cx/native_spawn_actions.hpp")
    objects = [check.compile_source(src / "child.cpp", required=required, flags=flags, external_inputs=common),
               check.compile_source(FIXTURE, name="test", required=required, flags=flags, external_inputs=common)]
    seed(check.work, check.work / "spawn.app")
    check.link_and_run("spawn", objects)
    proof = json.loads((check.work / "spawn.proof.json").read_text())["proof"]
    require(proof["sdkPlatformMembersDecoded"] == 4 and proof["sdkPlatformMembersSelected"] == 1,
            "expected selected platform provider")
    reference = check.work / "reference"
    reference.mkdir()
    control = reference / "control"
    build = [args.host_cxx, "-std=c++23", "-O0", *map(str, flags), str(FIXTURE), str(src / "child.cpp"),
             "-o", str(control)]
    subprocess.run(build, check=True, timeout=150)
    seed(reference, control)
    env = dict(os.environ)
    env.pop("CX_CHILD_PROBE", None)
    # Native Linux host, even when the selected x86-64 runner uses Rosetta.
    # glibc's spawn error channel depends on unmodified clone/vfork semantics.
    result = subprocess.run([control], capture_output=True, cwd=reference, env=env, timeout=60)
    require(result.returncode == 42 and not result.stdout and not result.stderr, f"host failed: {result}")
    inspect(check)
    report = {"hostBuild": build, "exitCode": 42, "targetBytes": proof["executableBytes"],
              "sourceHeaders": False, "dualPipeBytesEach": 262144, "overLimitBytes": 16785408,
              "archiveRefusals": ["export", "target", "site"]}
    (check.work / "comparison.json").write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report))


if __name__ == "__main__":
    main()
