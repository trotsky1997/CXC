#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Fetch verified build tools without installing a cross compiler globally."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile

MANIFEST = Path(__file__).with_name("windows-sources.json")


def sha(p):
    h = hashlib.sha256()
    with p.open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def fetch(dest, pkg):
    p = dest / pkg["name"]
    if p.is_file():
        if sha(p) != pkg["sha256"]:
            raise ValueError(f"incorrect SHA-256 for {p}")
        return p
    for url in pkg["urls"]:
        with tempfile.TemporaryDirectory(dir=dest) as td:
            tmp = Path(td) / p.name
            print(f"fetching {p.name}", flush=True)
            curl = ["curl", "--proto", "=https", "-fSsL", "--retry", "3", "-o", tmp, url]
            if subprocess.run(curl).returncode == 0 and sha(tmp) == pkg["sha256"]:
                tmp.replace(p)
                return p
    raise ValueError(f"no matching source for {p}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("work", type=Path)
    args = parser.parse_args()
    work = args.work.resolve()
    packages = json.loads(MANIFEST.read_text(encoding="utf-8"))
    downloads = work / "distfiles"
    output = work / "windows/tools"
    downloads.mkdir(parents=True, exist_ok=True)
    marker = output / "inputs.sha256"
    if marker.exists() and marker.read_text() == sha(MANIFEST):
        return
    if output.exists():
        raise ValueError("unexpected tools directory. Choose a new work directory")
    output.parent.mkdir(parents=True, exist_ok=True)
    with ThreadPoolExecutor(max_workers=4) as pool:
        parts = list(pool.map(lambda pkg: fetch(downloads, pkg), packages))
    with tempfile.TemporaryDirectory(dir=output.parent, prefix="extract-") as td:
        expand = Path(td) / "extract"
        for pkg, p in zip(packages, parts):
            dest = expand / pkg["tree"]
            dest.mkdir(parents=True, exist_ok=True)
            subdir = "usr/" if pkg["tree"] == "cross" else "ucrt64/"
            subprocess.run(["tar", "--zstd", "-xf", p, "--no-same-owner", "-C", dest, subdir],
                           check=True)
        (expand / marker.name).write_text(sha(MANIFEST))
        expand.rename(output)


if __name__ == "__main__":
    main()
