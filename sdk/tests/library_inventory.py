#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check installed patched <ranges> evidence in a private SDK subset."""
import argparse
import hashlib
import json
from pathlib import Path
import runpy
import shutil
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def digest(file):
    return hashlib.sha256(file.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", type=Path, required=True)
    parser.add_argument("--json", type=Path)
    args = parser.parse_args()
    sdk = args.sdk.resolve(strict=True)
    marker = sdk / "share/cxc/library.json"
    source = json.loads(marker.read_bytes())
    header = "include/c++/17.0.0/ranges"
    if source.get("schema") != "cxc.library.v1" or header not in source["files"]:
        raise ValueError("patched <ranges> is missing from the library inventory")
    verify = runpy.run_path(str(ROOT / "install_support.py"))["verify_installed"]
    checks = []
    with tempfile.TemporaryDirectory(prefix="CXC library inventory ") as directory:
        private = Path(directory)
        # Copy only explicitly inventoried outputs, never mutate the supplied
        # SDK or shared tools while other compiler tests may be running.
        for name, expected in source["files"].items():
            relative = Path(name)
            file = sdk / relative
            if (relative.is_absolute() or ".." in relative.parts or file.is_symlink()
                    or not file.resolve(strict=True).is_relative_to(sdk)
                    or digest(file) != expected):
                raise ValueError("invalid library inventory entry: " + name)
            target = private / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(file, target)
        target_marker = private / marker.relative_to(sdk)
        target_marker.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(marker, target_marker)
        verify(private)
        checks.append("pristine inventoried library verifies")
        target = private / header
        before = target.read_bytes()
        target.write_bytes(before + b"\n// CXC patched-header mutation fixture\n")
        try:
            verify(private)
        except ValueError:
            checks.append("modified patched ranges header is rejected")
        else:
            raise AssertionError("modified patched ranges header verified")
        target.write_bytes(before)
        verify(private)
        checks.append("restored ranges header verifies")
        broken = dict(source)
        broken["files"] = dict(source["files"])
        del broken["files"][header]
        target_marker.write_text(json.dumps(broken))
        try:
            verify(private)
        except ValueError:
            checks.append("omitted patched ranges inventory entry is rejected")
        else:
            raise AssertionError("incomplete patched-header inventory verified")
    assert digest(sdk / header) == source["files"][header]
    assert json.loads(marker.read_bytes()) == source
    report = {"schema": "cxc.library-inventory-test.v1", "passed": True,
              "sdk": str(sdk), "librarySha256": digest(marker),
              "rangesSha256": source["files"][header], "checks": checks}
    if args.json:
        args.json.write_text(json.dumps(report, indent=2) + "\n", encoding="utf8")
    print(json.dumps(report))


if __name__ == "__main__":
    main()
