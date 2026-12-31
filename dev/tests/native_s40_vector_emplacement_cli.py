#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise selected vector construction, aliasing, rollback and storage release."""
import argparse
import json
from pathlib import Path

from native_s40_check import NativeCheck, ROOT, require

FIXTURE = ROOT / "dev/tests/fixtures/native_vector_emplacement"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--source-vector", action="store_true")
    args = parser.parse_args()
    headers = {"cx/native_vector.hpp": ROOT / "sdk/runtime/include/cx/native_vector.hpp"} if args.source_vector else {}
    check = NativeCheck(args.compiler, args.directory, args.runner, headers=headers)
    vector = check.order_header("cx/native_vector.hpp")
    obj = check.compile_source(FIXTURE / "main.cpp", required=[vector])
    check.link_and_run("vector", [obj])
    rejected = check.work / "reject.o"
    facts = check.work / "reject.diag.json"
    check.run("reject", [*check.base, f"--diagnostic-facts={facts}", "-c", FIXTURE / "reject.cpp", "-o", rejected],
              expected=1)
    diag = json.loads(facts.read_text())
    require(not rejected.exists() and not diag["accepted"] and diag["complete"] and diag["diagnosticCount"] == 1
            and "deleted" in diag["diagnostics"][0]["message"], "expected deleted constructor refusal")
    print("Native vector growth, aliasing, exception rollback, shrink and deleted constructor refusal PASS")


if __name__ == "__main__":
    main()
