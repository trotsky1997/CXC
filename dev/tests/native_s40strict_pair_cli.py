#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Lower the actual pair fixtures and six unmodified binary128 definitions.

Pass the hosted cppgm tool and linked native_s40strict_pair_lowir_unit.
Optionally pass native_s40strict_pair_unit for the physical backend control.
This is staged testing of existing production passes, not source admission.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument("--cppgm", type=Path, required=True)
    args.add_argument("--headers", type=Path, required=True)
    args.add_argument("--lowir-unit", type=Path, required=True)
    args.add_argument("--backend-unit", type=Path)
    args.add_argument("--directory", type=Path, required=True)
    options = args.parse_args()
    dev = Path(__file__).resolve().parents[1]
    out = options.directory.resolve()
    out.mkdir(parents=True)
    compiler = options.cppgm.resolve(strict=True)
    inputs = [compiler, options.lowir_unit.resolve(strict=True)]
    if options.backend_unit:
        inputs.append(options.backend_unit.resolve(strict=True))
    runs = []

    def run(name, command):
        argv = [str(item) for item in command]
        result = subprocess.run(argv, cwd=dev, capture_output=True, timeout=120)
        (out / (name + ".stdout")).write_bytes(result.stdout)
        (out / (name + ".stderr")).write_bytes(result.stderr)
        runs.append(dict(argv=argv, rc=result.returncode))
        result.check_returncode()
        return result.stdout

    def lower(name, source):
        path = out / (name + ".lowir")
        run(name, [compiler, "-S", "-emit-lowir", "--target=linux", "-std=c++29",
                   "-nostdinc", "-nostdinc++", "-ffreestanding", "-O0", "-fno-strict-aliasing",
                   "-Isrc", "-I" + str(options.headers.resolve(strict=True)), source, "-o", path])
        inputs.extend((dev / source, path))
        return path

    values = lower("pair", "tests/fixtures/native_s40strict/pair.cpp")
    fields = lower("fields", "tests/fixtures/native_s40strict/pair_fields.cpp")
    production = lower("binary128", "src/sema/floating/binary128.cpp")
    # Select source examples in the test only. No signature, instruction,
    # branch successor, binding or indirect dependency is edited.
    definitions = re.findall(
        rb"^function @sema__binary128__(zero|finite|nan|normal|negative|negate)\(",
        production.read_bytes(), re.M)
    if definitions != [b"zero", b"finite", b"nan", b"normal", b"negative", b"negate"]:
        raise ValueError("production definition inventory or order changed")
    bodies = re.findall(
        rb"^function @sema__binary128__(?:zero|finite|nan|normal|negative|negate)\(.*?^\}\n",
        production.read_bytes(), re.M | re.S)
    if len(bodies) != 6:
        raise ValueError("incomplete production definitions")
    subset = out / "subset.lowir"
    subset.write_bytes(b"".join(bodies))
    inputs.extend((subset, dev / "src/preprocess/expr/pp_arithmetic.h", dev / "src/sema/floating/binary128.h"))
    report = run("lowir", [inputs[1], values, fields, subset])
    if b"S40STRICT_PAIR_LOWIR" not in report or b"binary128-definitions" not in report:
        raise ValueError("missing aggregate CFG results")
    if options.backend_unit:
        physical = run("backend", [inputs[2], values])
        if b"S40STRICT_PAIR_COURSE" not in physical or b"S40STRICT_PAIR_HOST" not in physical:
            raise ValueError("missing backend results")
    result = dict(schema="cxc.s40strict-pair-stages.v1", sourceAdmission=False, completeGeneration=False,
                  productionDefinitions=[name.decode("ascii") for name in definitions],
                  cwd=str(dev), runs=runs, sha256={str(path): digest(path) for path in inputs})
    (out / "observation.json").write_text(json.dumps(result, indent=2) + "\n")
    print(report.decode().strip())


if __name__ == "__main__":
    main()
