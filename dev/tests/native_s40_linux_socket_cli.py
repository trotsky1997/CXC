#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Selected Linux sockets, CX IPC, resolver linkage and bounded network/system members."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess

from native_s40_check import NativeCheck, ROOT, require

FIXTURES = ROOT / "dev/tests/fixtures/native_linux_socket"


def foundations(check, cx, platform):
    tests, support = cx / "tests", cx / "support"
    flags = ["-I", str(support)]
    core = [support / "cx/core" / f"{n}.hpp"
            for n in ("byte_buffer", "byte_storage", "scalar_result", "scalar_result_storage")]
    bounded = support / "cx/net/native_loopback.hpp"
    (check.work / "child").mkdir()
    (check.work / "busy.tmp").write_bytes(b"untouched temporary")
    (check.work / "sentinel.bin").write_bytes(b"untouched symlink target")
    (check.work / "link.bin").symlink_to("sentinel.bin")
    cases = (
        ("s35_native_filesystem_unit", "system", ["fs", "system/filesystem"]),
        ("s36_native_event_loop_unit", "network", ["async", "system/event_loop", "system/event_storage"]),
        ("fixtures/s36-native-loopback/stream", "network", []),
    )
    for case, kind, extra in cases:
        source = tests / f"{case}.cpp"
        header = platform / "cxc" / f"{kind}.h"
        original = ROOT / f"sdk/native-minimal/{kind}/include/cxc/{kind}.h"
        require(header.read_bytes() == original.read_bytes(), f"stale {kind} declaration")
        inputs = core + [support / "cx" / f"{n}.hpp" for n in extra]
        if kind == "network":
            inputs.append(bounded)
        obj = check.compile_source(source, required=[header], flags=flags, external_inputs=inputs)
        check.link_and_run(source.stem, [obj])
        proof = json.loads((check.work / (source.stem + ".proof.json")).read_text())["proof"]
        require(proof["sdkPlatformMembersDecoded"] == 4 and proof["sdkPlatformMembersSelected"] == 1,
                f"unexpected {kind} selection")
    require((check.work / "target.bin").read_bytes() == bytes([*range(63), 255]) and
            (check.work / "empty.bin").read_bytes() == b"" and
            (check.work / "busy.tmp").read_bytes() == b"untouched temporary" and
            (check.work / "sentinel.bin").read_bytes() == b"untouched symlink target" and
            os.readlink(check.work / "link.bin") == "sentinel.bin" and
            not os.path.lexists(check.work / "write.tmp"), "incorrect CX bounded filesystem output")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("compiler", "directory", "cx-root", "libc"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--host-cxx", default="g++")
    parser.add_argument("--host-runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    cx = args.cx_root.resolve(strict=True)
    support = cx / "support"
    platform = check.sysroot / "usr/lib/cxc/freestanding-platform/include"
    needed = ("sys/socket.h", "sys/uio.h", "sys/un.h", "netinet/in.h", "netinet/tcp.h", "arpa/inet.h", "netdb.h")
    for name in needed:
        original = ROOT / "sdk/native-minimal/freestanding-platform/include" / name
        require((platform / name).read_bytes() == original.read_bytes(), f"stale {name}")
    foundations(check, cx, platform)
    flags = ["-I", str(support)]
    base = "core/bounded core/bounded_order core/buffer core/checked_integer_ops core/integer_concept " \
           "core/result core/result_format core/text core/utf8_validation safety"
    net = base + " core/memory_stream core/owned_text core/path core/prelude core/read core/ring " \
                 "core/static_vec core/stream core/transfer core/write net/endpoint"
    head = net + " net/error"
    public = head + " net net/tcp net/udp net/resolve net/deadline_io"
    ipc = base + " ipc/endpoint"
    common = ["sys/socket.h", "arpa/inet.h", "netinet/in.h"]
    cases = {
        "net/endpoint_impl": (net, "endpoint_impl", []),
        "net/tcp_native": (head + " net/tcp", "native_common tcp_native tcp_options", common + ["netinet/tcp.h"]),
        "net/udp_native": (head + " net/udp", "native_common udp_native udp_options", common),
        "net/deadline_io": (head + " net/tcp net/deadline_io", "", []),
        "ipc/endpoint": (ipc, "", []),
        "ipc/connection_linux": (ipc, "", ["sys/socket.h", "sys/un.h"]),
        "net/resolve_native": (head + " net/resolve", "native_common resolve_native", common + ["netdb.h"]),
    }
    sources, objects = {}, {}
    for owner, (headers, private, required) in cases.items():
        name = Path(owner).name
        sources[name] = support / "cx" / f"{owner}.cpp"
        inputs = [support / "cx" / f"{n}.hpp" for n in headers.split()]
        inputs += [support / "cx/net" / f"{n}.ipp" for n in private.split()]
        objects[name] = check.compile_source(sources[name], required=[platform / h for h in required],
                                             flags=flags, external_inputs=inputs)
    units = cx / "tests/core_network_units.cpp"
    clients = {
        "provider": ("", [], needed, 42),
        "client": (public + " ipc/endpoint", [n for n in objects if n != "resolve_native"], [], 42),
        "core_network_units": (public, ["endpoint_impl", "tcp_native", "udp_native"], [], 0),
        "nss": (net + " net/resolve", ["endpoint_impl", "resolve_native"], ["netdb.h"], 42),
    }
    report = {}
    runner = [args.host_runner.resolve(strict=True)] if args.host_runner else []
    for name, (headers, owners, required, rc) in clients.items():
        fixture = units if name == "core_network_units" else FIXTURES / f"{name}.cpp"
        inputs = [support / "cx" / f"{n}.hpp" for n in headers.split()]
        obj = check.compile_source(fixture, required=[platform / h for h in required],
                                   flags=flags, external_inputs=inputs)
        linked = [obj, *(objects[n] for n in owners)]
        executable = check.work / f"{name}.host"
        build = [args.host_cxx, "-std=c++23", "-O0", *flags, str(fixture),
                 *(str(sources[n]) for n in owners), "-o", str(executable)]
        subprocess.run(build, check=True, timeout=200)
        extra = []
        if name == "client":
            extra.append(check.work / "ipc.socket")
            require(len(os.fsencode(extra[0])) < 108, "use a shorter work directory for the Unix socket")
        control = subprocess.run([*runner, executable, *extra], cwd=check.work, capture_output=True, timeout=30)
        require(control.returncode == rc and not control.stderr and
                len(control.stdout) == (288 if name == "provider" else 0), f"host {name} failed: {control}")
        if extra:
            require(not os.path.lexists(extra[0]), "host leaked Unix socket")
        if name == "nss":
            missing = check.work / "without-libc"
            failed = check.run("without-libc", [*check.base, "--linker=cxclinker", *linked, "-o", missing], expected=1)
            require(not missing.exists() and b"undefined symbols" in failed.stderr and
                    b"getaddrinfo" in failed.stderr and b"freeaddrinfo" in failed.stderr, failed.stderr)
            linked.append("--native-shared-library=" + str(args.libc.resolve(strict=True)))
        check.link_and_run(name, linked, expected=rc, args=extra, stdout=control.stdout)
        if extra:
            require(not os.path.lexists(extra[0]), "Native leaked Unix socket")
        proof = json.loads((check.work / f"{name}.proof.json").read_text())["proof"]
        if name == "nss":
            actual = {row["name"] for row in proof["sharedImports"]}
            require(proof["sharedReadback"] and {"getaddrinfo", "freeaddrinfo"} <= actual, actual)
        else:
            require(proof["sdkPlatformMembersDecoded"] == 4 and proof["sdkPlatformMembersSelected"] == 1 and
                    not proof.get("sharedImports"), f"unexpected {name} providers")
        report[name] = {"hostBuild": build, "exit": rc, "targetBytes": proof["executableBytes"],
                        "stdoutSha256": hashlib.sha256(control.stdout).hexdigest()}
    (check.work / "comparison.json").write_text(json.dumps(report, indent=2) + "\n")
    print("CX TCP, UDP, IPC, bounded members and shared numeric resolver passed")


if __name__ == "__main__":
    main()
