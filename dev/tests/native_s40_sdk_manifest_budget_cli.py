#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise the full selected runtime's compact SDK manifest and size gate."""
import argparse
import json
from pathlib import Path
import shutil
import tempfile

from native_s40_check import NativeCheck, require


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner)
    # Every mutation, including padding with permitted JSON whitespace,
    # targets an ordinary isolated copy with the real SDK driver.
    with tempfile.TemporaryDirectory(dir=check.work) as temporary:
        root = Path(temporary) / "sdk"
        shutil.copytree(check.compiler.parent.parent, root)
        meta = root / "share/cxc/sdk.json"
        original = meta.read_bytes()
        limit = 32 * 1024
        require(24 * 1024 < len(original) <= limit, "expected the full S40 installed SDK manifest")
        command = [root / "bin/cxc", "sdk", "inspect", "--root", root, "--target", "linux-x64",
                   "--component", "freestanding-runtime", "--json"]

        def inspect(name, data, refusal=None):
            meta.write_bytes(data)
            result = check.run(name, command, expected=2 if refusal else 0)
            if refusal:
                require(not result.stdout and refusal in result.stderr, f"{name}: {result.stderr!r}")
            else:
                report = json.loads(result.stdout)
                require(report["accepted"] and report["driverIdentity"] == "same-file" and
                        report["work"]["manifestBytes"] == len(data) and not result.stderr, name)

        inspect("original", original)
        inspect("at-limit", original.ljust(limit))
        inspect("over-limit", original.ljust(limit + 1), b"manifest exceeds its bounded size")
        inspect("truncated", original.rstrip()[:-1].ljust(limit), b"not a valid minimal JSON object")
        duplicate = original.replace(b'"schema"', b'"schema":"cxc.sdk.v1","sch\\u0065ma"', 1)
        inspect("duplicate", duplicate.ljust(limit), b"duplicate native SDK manifest field: schema")
        inspect("trailing", (original + b"{}").ljust(limit), b"manifest contains trailing content")
        inspect("recovered", original)
    print(f"Selected SDK compact manifest {len(original)} bytes and {limit}-byte gate PASS")


if __name__ == "__main__":
    main()
