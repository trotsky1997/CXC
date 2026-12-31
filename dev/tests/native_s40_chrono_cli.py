#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check selected arithmetic durations, type constraints and actual Linux clock samples."""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import time

from native_s40_check import NativeCheck, ROOT, require

FIXTURE = ROOT / "dev/tests/fixtures/native_chrono"


def clocks():
    return time.monotonic_ns(), time.time_ns()


def check_sample(work, before):
    after = clocks()
    values = struct.unpack("<qq", (work / "clock.samples").read_bytes())
    require(all(a <= v <= b for a, v, b in zip(before, values, after)),
            f"clock sample outside Linux observation window: {before}, {values}, {after}")
    return {"before": before, "sample": values, "after": after}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--host-cxx", default="c++")
    parser.add_argument("--host-runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    required = []
    for profile, names in (("headers", ["ratio", "cx/ratio.hpp"]),
                           ("platform", ["chrono", "cx/native_chrono.hpp", "cx/native_platform_linux.hpp",
                                         "cx/calendar_civil.hpp"])):
        for name in names:
            component = "freestanding-" + profile
            installed = check.sysroot / "usr/lib/cxc" / component / "include" / name
            source = ROOT / "sdk" / ("runtime/include" if name.startswith("cx/") else
                                     "native-minimal/" + component + "/include") / name
            require(installed.read_bytes() == source.read_bytes(), f"stale {name}")
            required.append(installed)
    obj = check.compile_source(FIXTURE / "main.cpp", required=required)
    host = check.work / "hosted"
    host.mkdir()
    control = host / "control"
    subprocess.run([args.host_cxx, "-std=c++23", FIXTURE / "main.cpp", "-o", control],
                   cwd=host, timeout=90, check=True)
    runner = [args.host_runner.resolve(strict=True)] if args.host_runner else []
    before = clocks()
    result = subprocess.run([*runner, control], cwd=host, capture_output=True, timeout=30)
    require(result.returncode == 42 and not result.stderr and not result.stdout, f"host control failed: {result}")
    observations = {"host": check_sample(host, before)}
    before = clocks()
    check.link_and_run("chrono", [obj])
    observations["native"] = check_sample(check.work, before)
    date = check.compile_source(FIXTURE / "date.cpp", required=required)
    check.link_and_run("date", [date])
    civil = host / "date"
    subprocess.run([args.host_cxx, "-std=c++23", FIXTURE / "date.cpp", "-o", civil],
                   cwd=host, timeout=90, check=True)
    result = subprocess.run([*runner, civil], cwd=host, capture_output=True, timeout=30)
    require(result.returncode == 42 and not result.stderr and not result.stdout, f"date control failed: {result}")
    observations["gregorianDays"] = 146097
    (check.work / "clocks.json").write_text(json.dumps(observations, indent=2) + "\n")
    for label, reason in (("lossy", "invalid implicit conversion"), ("mixed", "invalid operands"),
                          ("zero_period", "static assertion failed"), ("zero_denominator", "static assertion failed")):
        source = FIXTURE / (label + ".cpp")
        product = check.work / (label + ".o")
        diag = check.work / (label + ".diagnostics.json")
        check.run(label, [*check.base, f"--diagnostic-facts={diag}", "-c", source, "-o", product], expected=1)
        report = json.loads(diag.read_text())
        require(report["complete"] and not report["accepted"] and not product.exists() and
                any(row["stage"] == "semantic" and reason in row["message"] for row in report["diagnostics"]),
                f"wrong refusal for {label}")
        refused = subprocess.run([args.host_cxx, "-std=c++23", "-fsyntax-only", source], cwd=host,
                                 capture_output=True, timeout=45)
        require(refused.returncode != 0, f"host accepted {label}")
    print("20001 signed duration conversions, 146097 Gregorian dates, two clocks and four refusals passed")


if __name__ == "__main__":
    main()
