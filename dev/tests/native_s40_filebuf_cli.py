#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Verify the Linux selected filebuf with real files, FIFOs and isolated I/O errors."""
import argparse
import os
from pathlib import Path
import re
import shutil

from native_s40_check import NativeCheck, ROOT, require


def injected(check, strace, image, label, pathname, op, when, *args):
    trace = check.work / (label + ".trace")
    check.run(label, [strace, "-f", "-P", pathname, "-e", f"trace={op}", "-o", trace,
                      "-e", f"inject={op}:error=EIO:when={when}", image, *args])
    rows = trace.read_text().splitlines()
    failures = [row for row in rows if "(INJECTED)" in row]
    require(len(failures) == 1 and "EIO" in failures[0] and op+"(" in failures[0], failures)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--strace", type=Path, default=shutil.which("strace"))
    parser.add_argument("--source-filebuf", action="store_true")
    args = parser.parse_args()
    if not args.strace:
        parser.error("strace with syscall fault injection is required")
    source_header = ROOT / "sdk/runtime/include/cx/fstream.hpp"
    overrides = {"cx/fstream.hpp": source_header} if args.source_filebuf else {}
    check = NativeCheck(args.compiler, args.directory, args.runner, headers=overrides)
    check.env["CX_CXC"] = str(check.compiler)
    include = check.headers if overrides else check.sysroot / "usr/lib/cxc/freestanding-string/include"
    header = include / "cx/fstream.hpp"
    require(header.read_bytes() == source_header.read_bytes(), "selected filebuf differs from source")
    check.base.extend(["-nostdinc", "-nostdinc++"])
    source = ROOT / "dev/tests/fixtures/native_filebuf/main.cpp"
    obj = check.compile_source(source, "filebuf", required=[header])
    check.link_and_run("filebuf", [obj], expected=0)
    app, work = check.work / "filebuf.app", check.work

    # Exercise the unchanged SDK-owned tests with the same header and ABI.
    suite = ROOT / "sdk/tests/special"
    for kind in ("binary", "modes", "move"):
        case = suite / ("fstream_" + kind + "_owned_unit.cpp")
        obj = check.compile_source(case, required=[header], external_inputs=[suite / "runtime_ieee_test.hpp"])
        check.link_and_run(kind, [obj], expected=0)

    # s << input.rdbuf() and a mix of put() and operator<<(char) reproduce
    # the CX report ingest path and byte-at-a-time file output.
    path, result = work / "report.bin", work / "copy.bin"
    data = bytes((i * 31 + 127) & 255 for i in range(250003))
    path.write_bytes(data)
    trace = work / "transfer.trace"
    check.run("transfer", [args.strace, "-f", "-P", path, "-P", result, "-s", 1,
                            "-e", "trace=read,write", "-o", trace, app, "transfer", result])
    require(result.read_bytes() == data, "corrupt byte transfer")
    raw = trace.read_text()
    for operation in ("read", "write"):
        counts = re.findall(r"\b" + operation + r"\(.*?\)\s+=\s+(-?\d+)", raw)
        require(1 <= len(counts) <= 64 and sum(map(int, counts)) == len(data),
                f"unexpected {operation} grouping: {len(counts)} calls")
        print(operation, len(counts), "calls", flush=True)

    # There must be no second-byte read before the peer receives a reply.
    for name in ("incoming", "outgoing"):
        os.mkfifo(work / name)
    handshake = """set -eu
"$1" fifo & child=$!
exec 8>incoming 9<outgoing
printf a >&8
read -N1 -u9 first
test "$first" = b
printf c >&8
read -N1 -u9 second
test "$second" = d
wait "$child"
"""
    check.run("handshake", ["/usr/bin/timeout", "10", "/bin/bash", "-c", handshake, "control", app])
    check.run("short-write", ["/bin/bash", "-c", 'trap "" XFSZ; ulimit -f 1; exec "$1" short-write',
                              "control", app])
    require((work / "limited").read_bytes() == bytes(range(256)) * 4, "corrupt partial write")

    # A read error after a successful prefix must reach badbit. Test clean
    # EOF separately with the same file. The app also verifies recovery.
    partial = work / "partial"
    partial.write_bytes(b"abc")
    for mode in ("get", "small", "direct"):
        check.run("normal-" + mode, [app, "read", mode, "normal"])
        injected(check, args.strace, app, "read-" + mode, partial, "read", 2, "read", mode, "error")

    # Seek, pubsync, switching direction, flushing and closing all have
    # distinct failure boundaries. Failed flush must allow exactly one retry.
    interrupted = work / "interrupted"
    for mode in ("move", "seek", "rewind", "flush", "write", "close"):
        interrupted.write_bytes(b"abcdefg")
        op = "write" if mode in ("flush", "write", "close") else "lseek"
        injected(check, args.strace, app, "position-" + mode, interrupted, op, 1, "position", mode)
        expected = b"PREFIX!" if mode in ("flush", "write") else b"abcdefg"
        require(interrupted.read_bytes() == expected, "incorrect recovery after " + mode)
    print("Native filebuf regular-file batching, binary roundtrip, positions, FIFO and I/O failures PASS")


if __name__ == "__main__":
    main()
