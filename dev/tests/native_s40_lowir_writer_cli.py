#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Link the complete Linux x86-64 Native LowIR writer and compare with hosted x87 printf."""
import argparse
import hashlib
import json
from pathlib import Path
import random
import struct
import subprocess

from native_s40_check import NativeCheck, ROOT, require
from native_s40_lowir_definition_text_cli import WRITER_SYMBOLS

SRC = ROOT / "dev/src"
FIXTURE = ROOT / "dev/tests/fixtures/native_lowir_writer"
PROVIDERS = ("lowir/literals", "lowir/text_writer", "lowir/assembly_writer", "lowir/local_names",
             "lowir/name_table", "lowir/program", "support/memory/arena", "asm/registers")


def cases():
    generator = random.Random(0x8740)
    for width, fraction in ((32, 23), (64, 52)):
        infinity = (1 << (width - 1)) - (1 << fraction)
        quiet = 1 << (fraction - 1)
        magnitudes = [0, 1, 2, 3, (1 << fraction) - 1, 1 << fraction, (1 << fraction) + 1, infinity - 1,
                      infinity, infinity + 1, infinity + (quiet >> 1), infinity + quiet, infinity + quiet + 0x55,
                      (1 << (width - 1)) - 1]
        for sign in (0, 1 << (width - 1)):
            for magnitude in magnitudes:
                yield width, sign | magnitude, 0
        for _ in range(512):
            yield width, generator.getrandbits(width), 0
    for value in (1.0, -42.0, 0.1, 1e-4, 1e-5, 1e19, 1e20, 1e30, 1.0 + 2**-20, 1.0 + 3 * 2**-20):
        yield 64, struct.unpack("<Q", struct.pack("<d", value))[0], 0
    integer = 1 << 63
    for sign in (0, 0x8000):
        for low in (0, 1, 1 << 60, integer - 1):
            yield 80, low, sign
        for exponent in (1, 0x3ffe, 0x3fff, 0x4002, 0x7ffe):
            for low in (integer, integer + 1, 2 * integer - 1):
                yield 80, low, sign | exponent
        for payload in (0, 1, 1 << 61, 1 << 62, integer - 1):
            yield 80, integer | payload, sign | 0x7fff
    for _ in range(128):
        yield 80, integer | generator.getrandbits(63), 0x3fff + generator.randrange(-1024, 1024)


def control(args, work, label, providers):
    exe = work / label
    command = [str(args.host_cxx), "-std=c++23", "-O0", "-fno-strict-aliasing", "-I" + str(SRC),
               str(FIXTURE / (label + ".cpp")), *(str(SRC / (name + ".cpp")) for name in providers), "-o", str(exe)]
    subprocess.run(command, cwd=work, timeout=180, check=True)
    runner = [str(args.host_runner.resolve(strict=True))] if args.host_runner else []
    result = subprocess.run([*runner, exe], cwd=work, timeout=120, capture_output=True)
    (work / (label + ".json")).write_text(json.dumps({"compile": command, "run": [*runner, str(exe)],
                                                       "rc": result.returncode}, indent=2) + "\n")
    require(result.returncode == 42 and not result.stderr and not result.stdout, f"host {label}: {result}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--readonly-runner", type=Path)
    parser.add_argument("--host-cxx", default="c++", help="Linux x86-64 maintenance compiler with x87 long double")
    parser.add_argument("--host-runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner)
    hosted = check.work / "hosted"
    hosted.mkdir()
    records = list(cases())
    data = b"".join(struct.pack("<QQQ", *row) for row in records)
    for folder in (hosted, check.work):
        (folder / "cases.bin").write_bytes(data)
    control(args, hosted, "numbers", ("lowir/literals",))
    control(args, hosted, "main", PROVIDERS)
    objects = []
    for provider in PROVIDERS:
        required = [check.decimal_header(), SRC / "lowir/native_float_text.h"] if provider == "lowir/literals" else []
        symbols = WRITER_SYMBOLS if provider == "lowir/text_writer" else []
        obj = check.compile_source(SRC / (provider + ".cpp"), required=required, symbols=symbols)
        objects.append(obj)
    imports = {line.split()[-1] for line in subprocess.check_output(["nm", "-u", objects[0]], text=True).splitlines()}
    require({"strtold", "strtod", "strtof"} <= imports and "snprintf" not in imports, "unexpected literal providers")
    numbers = check.compile_source(FIXTURE / "numbers.cpp", required=[check.decimal_header()])
    check.link_and_run("numbers", [numbers, objects[0]])
    rows = (check.work / "numbers.txt").read_bytes().splitlines()
    expected = (hosted / "numbers.txt").read_bytes().splitlines()
    require(len(rows) == len(expected) == len(records), "incomplete numeric corpus")
    for sample, result, reference in zip(records, rows, expected):
        require(result == reference, f"{sample}: {result!r} != {reference!r}")
    require({b"=-0.0|-0", b"=nanf(0x55)|nanf", b"=-snanL(0x1)|-snanL", b"=0x1p-149f|0x1p-149f",
             b"=0x0.0000000000001p-1022|0x0.0000000000001p-1022"} <= set(rows), "missing special spellings")
    writer = check.compile_source(FIXTURE / "main.cpp")
    check.link_and_run("writer", [writer, *objects])
    report = {"literalCases": len(rows), "readonly": bool(args.readonly_runner)}
    for path in ("ordered.ir", "streamed.ir", "canonical.ir", "reordered.ir", "numbers.txt"):
        actual = (check.work / path).read_bytes()
        require(actual == (hosted / path).read_bytes(), f"hosted bytes differ for {path}")
        report[path] = {"bytes": len(actual), "sha256": hashlib.sha256(actual).hexdigest()}
    require(report["canonical.ir"] == report["reordered.ir"] != report["ordered.ir"] == report["streamed.ir"]
            and report["ordered.ir"]["bytes"] > 2 << 20, "order or spill failure")
    if args.readonly_runner:
        blocked = NativeCheck(args.compiler, check.work / "blocked", args.readonly_runner)
        blocked.run("blocked-writer", [check.work / "writer.app", "--blocked-spill"], expected=42)
        for name in ("failed.ir", "retry.ir"):
            require(not (blocked.work / name).read_bytes(), f"unexpected partial output for {name}")
    (check.work / "comparison.json").write_text(json.dumps(report, indent=2) + "\n")
    print(f"Native LowIR writer and {len(rows)} hosted x87 literal comparisons PASS")


if __name__ == "__main__":
    main()
