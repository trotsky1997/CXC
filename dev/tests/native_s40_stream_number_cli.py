#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Compare real Native classic stream formatting against Linux libstdc++."""
import argparse
import hashlib
import json
from pathlib import Path
import random
import struct
import subprocess

from native_s40_check import NativeCheck, ROOT, require

FIXTURE = ROOT / "dev/tests/fixtures/native_stream_number/main.cpp"
HEADERS = {name: ROOT / "sdk/runtime/include" / name
           for name in ("cx/native_stream_number.hpp", "cx/decimal_digits_core.hpp")}


def cases():
    values = [0, 1, (1 << 52) - 1, 1 << 52, 0x7fefffffffffffff, 0x7ff0000000000000,
              0x7ff0000000000001, 0x7ff8000000000001]
    for value in (0.1, 1., 2.5, 3.5, 0.125, 0.375, 9.99999, 99.999, 0.0001, 0.00009999999, 1e-5,
                  1e6, 999999.5, 1000000.5, 1.23456789e-100, 1.23456789e100):
        values.append(struct.unpack("<Q", struct.pack("<d", value))[0])
    for magnitude in values:
        for sign in (0, 1 << 63):
            for style in "gefa":
                for precision in (-1, 0, 1, 2, 6, 17, 24):
                    for flags in range(8):
                        yield magnitude | sign, style, precision, flags
    for style in "gefa":
        for magnitude in (1, 0x7fefffffffffffff, 0x3ff0000000000000):
            yield magnitude, style, 1100, 7
    for precision in range(1, 17):
        for exponent in (-5, -4, -3, 0, precision - 1, precision, precision + 1):
            power = 10.0 ** exponent
            for factor in (0.49, 0.5, 0.51):
                value = power * (1 - factor * 10.0 ** -precision)
                magnitude = struct.unpack("<Q", struct.pack("<d", value))[0]
                yield magnitude, "g", precision, 2
    generator = random.Random(0x40540)
    for _ in range(1024):
        yield generator.getrandbits(64), generator.choice("gefa"), generator.randrange(36), generator.randrange(8)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--host-cxx", default="c++")
    parser.add_argument("--host-runner", type=Path)
    parser.add_argument("--source-headers", action="store_true", help="Probe the two source headers before installation")
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, HEADERS if args.source_headers else {})
    records = list(cases())
    payload = b"".join(struct.pack("<QqQ", bits, precision, ord(style) | (flags << 8))
                       for bits, style, precision, flags in records)
    (check.work / "cases.bin").write_bytes(payload)
    hosted = check.work / "hosted"
    hosted.mkdir()
    (hosted / "cases.bin").write_bytes(payload)
    exe = hosted / "reference"
    cmd = [args.host_cxx, "-std=c++23", "-O0", str(FIXTURE), "-o", str(exe)]
    subprocess.run(cmd, cwd=hosted, check=True, timeout=90)
    runner = [str(args.host_runner.resolve(strict=True))] if args.host_runner else []
    result = subprocess.run([*runner, exe], cwd=hosted, capture_output=True, timeout=60)
    require(result.returncode == 42 and not result.stdout and not result.stderr, f"reference failed: {result}")
    expected = (hosted / "numbers.txt").read_bytes().splitlines()
    required = []
    for name, source in HEADERS.items():
        if args.source_headers:
            path = check.headers / name
        else:
            matches = list((check.sysroot / "usr/lib/cxc").glob("*/include/" + name))
            require(len(matches) == 1, f"expected one installed {name}, got {matches}")
            path = matches[0]
        require(source.read_bytes() == path.read_bytes(), f"stale {name}")
        required.append(path)
    obj = check.compile_source(FIXTURE, required=required)
    check.link_and_run("stream-number", [obj])
    data = (check.work / "numbers.txt").read_bytes()
    actual = data.splitlines()
    require(len(expected) == len(actual) == len(records), "truncated stream output")
    mismatches = [(fields, a[:96], b[:96]) for fields, a, b in zip(records, actual, expected) if a != b]
    require(not mismatches, f"{len(mismatches)} output differences: {mismatches[:6]}")
    report = {"cases": len(actual), "sourceHeaders": args.source_headers, "bytes": len(data),
              "sha256": hashlib.sha256(data).hexdigest(), "reference": cmd, "referenceReturn": result.returncode}
    (check.work / "comparison.json").write_text(json.dumps(report, indent=2) + "\n")
    print(f"Native classic floating stream output matches {len(actual)} hosted conversions")


if __name__ == "__main__":
    main()
