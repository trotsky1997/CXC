#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Compare installed Native float and double spellings with the Linux standard library."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

from native_s40_check import NativeCheck, ROOT, require

SOURCE = ROOT / "dev/tests/fixtures/native_string_floating/corpus.cpp"
UNSUPPORTED = ROOT / "dev/tests/fixtures/native_string_integer/unsupported.cpp"


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler", required=True, type=Path)
    p.add_argument("--directory", required=True, type=Path)
    p.add_argument("--runner", type=Path)
    p.add_argument("--host-cxx", default="g++")
    p.add_argument("--host-runner", type=Path)
    a = p.parse_args()
    work = a.directory.resolve()
    work.mkdir(parents=True, exist_ok=False)
    report = {}
    for edition in (23, 26, 29):
        check = NativeCheck(a.compiler, work / str(edition), a.runner, edition=edition)
        control = check.work / "control"
        flags = ["-DCX_COMPARE_SHORTEST"] if edition >= 26 else []
        subprocess.run([a.host_cxx, "-std=c++23", "-O2", *flags, SOURCE, "-o", control], check=True)
        prefix = [a.host_runner.resolve(strict=True)] if a.host_runner else []
        sample = subprocess.run([*prefix, control], capture_output=True, timeout=60)
        require(sample.returncode == 42 and sample.stdout.count(b"\n") == 11298, "incomplete control")
        report[edition] = {"records": 11298, "bytes": len(sample.stdout),
                           "sha256": hashlib.sha256(sample.stdout).hexdigest()}
        for order in (0, 1, 2):
            label = f"order{order}"
            obj = check.compile_source(SOURCE, label, flags=[f"-DFIRST={order}"],
                                       required=[check.decimal_header(), check.decimal_header("decimal_representation.hpp")])
            deps = json.loads((check.work / (label + ".deps.json")).read_text())
            names = {Path(row["path"]).name for row in deps["inputs"]}
            require(({"charconv", "decimal.hpp"} <= names if order else
                     not names.intersection({"charconv", "decimal.hpp", "system_error"})),
                    f"unexpected charconv dependency for order {order}")
            check.link_and_run(label, [obj], stdout=sample.stdout)
        check.reject_semantic(UNSUPPORTED, "ambiguous call to overloaded function")
    (work / "comparison.json").write_text(json.dumps(report, indent=2) + "\n")


if __name__ == "__main__":
    main()
