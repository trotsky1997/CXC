#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Selected Linux descriptor APIs and metadata, errno, worker TLS and archive controls."""
import argparse
import json
import os
from pathlib import Path
import shutil
import stat
import struct
import subprocess
import tempfile

from native_s40_check import NativeCheck, ROOT, require
from native_s40_cp30_archive_controls_cli import elf


FIXTURE = ROOT / "dev/tests/fixtures/native_linux_io/main.cpp"
COMPONENT = "freestanding-platform"
HEADERS = {name: ROOT / "sdk/native-minimal/freestanding-platform/include" / name
           for name in ("sys/types.h", "sys/stat.h", "sys/file.h", "sys/mman.h", "fcntl.h", "unistd.h")}
HEADERS["cx/native_linux_io.hpp"] = ROOT / "sdk/runtime/include/cx/native_linux_io.hpp"


def corruptions(original):
    members = [b"platform.obj/", b"physmem.obj/", b"system.obj/", b"loopback.obj/"]
    for member, export in ((b"system.obj/", b"cx_sys_fd_flags"), (b"loopback.obj/", b"cx_net_wait")):
        _, _, _, table = elf(original, members, member)
        _, offset, kind, section, _, size = table[export]
        require(kind == 0x12 and section and size, f"bad foundation export {export}")
        damaged = bytearray(original)
        damaged[offset + 3] ^= 1
        yield export.decode(), damaged, b"unexpected or non-callable export"
    base, _, sections, symbols = elf(original, members, b"platform.obj/")
    _, name, info, section, value, size = symbols[b"cx_linux_openat"]
    require(info == 0x12 and section and size == 46, "unexpected openat extent")
    body = base + sections[section][4] + value
    damaged = bytearray(original)
    damaged[name + 3] ^= 1
    yield "export", damaged, b"unexpected or non-callable export"
    require(original[body+20:body+25] == b"\xbf\x01\x01\0\0", "unexpected openat selector")
    damaged = bytearray(original)
    damaged[body + 21] ^= 1
    yield "operation", damaged, b"unexpected Linux operation number"
    for key, selector, at in (("execve", 59, 17), ("getdents64", 217, 17),
                              ("chmod", 90, 14), ("chmod_nofollow", 452, 11),
                              ("socket", 41, 135), ("recvmsg", 47, 17)):
        _, _, kind, sec, start, _ = symbols[("cx_linux_" + key).encode()]
        pos = base + sections[sec][4] + start + at
        require(kind == 0x12 and original[pos:pos + 5] == b"\xbf" + struct.pack("<I", selector),
                f"wrong fixed selector for {key}")
        damaged = bytearray(original)
        damaged[pos + 1] ^= 1
        yield key, damaged, b"unexpected Linux operation number"
    for key, at in (("set_parent_signal", 9), ("map_file", 28), ("sync_file", 20),
                    ("willneed", 24), ("chmod_nofollow", 29)):
        _, _, kind, sec, start, extent = symbols[("cx_linux_" + key).encode()]
        require(kind == 0x12 and at < extent, f"bad provider for {key}")
        damaged = bytearray(original)
        damaged[base + sections[sec][4] + start + at] ^= 1
        yield "fixed-" + key, damaged, b"unexpected Linux suboperation"
    for key, at in (("socket", 34), ("socketpair", 58),
                    ("getsockopt", 61), ("setsockopt", 59)):
        _, _, kind, sec, start, extent = symbols[("cx_linux_" + key).encode()]
        require(kind == 0x12 and at < extent, f"bad provider for {key}")
        damaged = bytearray(original)
        damaged[base + sections[sec][4] + start + at] ^= 1
        yield "policy-" + key, damaged, b"unexpected Linux socket policy"
    calls = []
    for entry in sections:
        if entry[1] == 4 and entry[7] == section:
            for offset in range(0, entry[5], entry[9]):
                pos = base + entry[4] + offset
                at, ident, addend = struct.unpack_from("<QQq", original, pos)
                if value <= at < value + size:
                    require(at == value + 36 and ident & 0xffffffff == 4 and addend == -4, "wrong callsite")
                    calls.append(pos)
    (pos,) = calls
    damaged = bytearray(original)
    other = symbols[b"_ZN12_GLOBAL__N_16kernelElllllll"][0]
    require(struct.unpack_from("<Q", original, pos + 8)[0] == other << 32 | 4, "wrong call target")
    struct.pack_into("<Q", damaged, pos + 8, symbols[b"cx_linux_close"][0] << 32 | 4)
    yield "call", damaged, b"unexpected Linux operation callsite"
    index, _, info, section, value, size = symbols[b"_ZN12_GLOBAL__N_120restore_signal_frameEv"]
    require(info == 2 and section and size == 11, "missing local restorer")
    body = base + sections[section][4] + value
    damaged = bytearray(original)
    damaged[body + 3] ^= 1
    yield "restorer", damaged, b"unexpected Linux signal restorer"
    _, _, _, signal_section, signal, _ = symbols[b"cx_linux_signal"]
    refs = []
    for entry in sections:
        if entry[1] == 4 and entry[7] == signal_section:
            for offset in range(0, entry[5], entry[9]):
                pos = base + entry[4] + offset
                at, ident, addend = struct.unpack_from("<QQq", original, pos)
                if at == signal + 76:
                    require(ident == index << 32 | 2 and addend == -4, "wrong baseline restorer reference")
                    refs.append(pos)
    (pos,) = refs
    damaged = bytearray(original)
    struct.pack_into("<Q", damaged, pos + 8, other << 32 | 2)
    yield "restorer-reference", damaged, b"unexpected Linux signal restorer reference"


def inspect(check):
    with tempfile.TemporaryDirectory(dir=check.work) as temp:
        root = Path(temp) / "relocated"
        shutil.copytree(check.compiler.parent.parent, root)
        command = [root / "bin/cxc", "sdk", "inspect", "--root", root, "--target", "linux-x64",
                   "--component", "freestanding-runtime", "--json"]
        report = json.loads(check.run("inspect", command).stdout)
        component = report["components"][COMPONENT]
        require(report["accepted"] and component["scope"] == "native-linux-platform-paths-v13" and
                component["headerFiles"] == 49 and component["archiveMembers"] == 4,
                "unexpected selected Linux platform")
        archive = Path(component["archive"]).resolve(strict=True)
        require(archive.is_relative_to(root), "expected a private relocated installation")
        source = check.compiler.parent.parent / archive.relative_to(root)
        original = archive.read_bytes()
        refused = []
        for label, damaged, message in corruptions(original):
            archive.write_bytes(damaged)
            rejected = check.run("wrong-" + label, command, expected=2)
            require(not rejected.stdout.strip() and message in rejected.stderr,
                    f"unexpected rejection for {label}: {rejected.stderr}")
            refused.append(label)
        archive.write_bytes(original)
        restored = json.loads(check.run("restored", command).stdout)
        require(restored["accepted"] and source.read_bytes() == original, "incomplete restoration")
        return refused


def seed(root):
    root.mkdir()
    path = root / "input"
    path.write_bytes(b"ABCDE")
    os.link(path, root / "hard")
    (root / "alias").symlink_to("input")
    timestamp = 1700000000123456789
    os.utime(path, ns=(timestamp, timestamp))
    require(path.stat().st_mtime_ns == timestamp, "test requires nanosecond timestamps")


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
    include = check.sysroot / "usr/lib/cxc" / COMPONENT / "include"
    for name, source in HEADERS.items():
        require((include / name).read_bytes() == source.read_bytes(), f"stale {name}")
    obj = check.compile_source(FIXTURE, required=[include / name for name in HEADERS])
    native, host = check.work / "selected", check.work / "reference"
    for path in (native, host):
        seed(path)
    check.link_and_run("linux-io", [obj], args=[native])
    proof = json.loads((check.work / "linux-io.proof.json").read_text())["proof"]
    require(proof["sdkPlatformMembersDecoded"] == 4 and proof["sdkPlatformMembersSelected"] == 1 and
            proof["runtimeWorkerLease"] and proof["sdkWorkerMembersSelected"] == 2,
            "incorrect platform or worker provider")
    control = check.work / "control"
    build = [args.host_cxx, "-std=c++23", "-pthread", "-O0", str(FIXTURE), "-o", str(control)]
    subprocess.run(build, check=True, timeout=120)
    run = [args.host_runner.resolve(strict=True)] if args.host_runner else []
    result = subprocess.run([*run, control, host], capture_output=True, cwd=check.work, timeout=45)
    require(result.returncode == 42 and not result.stdout and not result.stderr, f"host failed: {result}")
    for path in (native, host):
        output = path / "out"
        require(output.read_bytes() == b"a\0b" and stat.S_IMODE(output.stat().st_mode) == 0o700 and
                not os.path.lexists(path / "alias") and (path / "input").read_bytes() == b"ABCDE" and
                (path / "input").samefile(path / "hard"), f"changed input or incorrect output from {path}")
    refused = inspect(check)
    summary = {"hostBuild": build, "exitCode": 42, "targetBytes": proof["executableBytes"],
               "archiveRefusals": refused, "sourceHeaders": False}
    (check.work / "comparison.json").write_text(json.dumps(summary, indent=2) + "\n")
    print(json.dumps(summary))


if __name__ == "__main__":
    main()
