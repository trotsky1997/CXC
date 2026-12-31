#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Test selected Linux file mutations and traversal as the unprivileged owner of a fresh tree."""
import argparse
import json
import os
from pathlib import Path
import stat
import subprocess

from native_s40_check import NativeCheck, ROOT, require
from native_s40_weakly_canonical_cli import HEADERS


SOURCE = ROOT / "dev/tests/fixtures/native_fs_mutation/main.cpp"
CONTENT = bytes(range(256)) * 64 + b"\xff\x00tail"
MARKER = b"untouched"


def seed(root):
    root.mkdir()
    for path in ("dir/sub", "tree/deep/deeper", "tree/prune", "single/inner", "empty", "outside", "denied"):
        (root / path).mkdir(parents=True)
    for path in ("tree/deep/deeper/data", "tree/item", "tree/prune/hidden", "single/inner/data",
                 "outside/guard", "existing", "skip", "older", "newer"):
        (root / path).write_bytes(MARKER)
    (root / "file").write_bytes(CONTENT)
    (root / "file").chmod(0o700)
    os.link(root / "file", root / "hard")
    for name, target in (("ref", "file"), ("loop", "loop"), ("dangle", "missing"), ("dir-link", "outside"),
                         ("tree/alias", "../outside"), ("tree/broken", "../missing")):
        (root / name).symlink_to(target)
    # Distinguish update_existing by one nanosecond on each side of the input.
    for offset, name in enumerate(("older", "file", "newer")):
        ns = 1700000000000000000 + offset
        os.utime(root / name, ns=(ns, ns))
        require((root / name).stat().st_mtime_ns == ns, "test requires nanosecond mtimes")
    os.mkfifo(root / "fifo")
    (root / "denied").chmod(0)


def exercise(check, label, run):
    root = check.work / label
    seed(root)
    try:
        result = subprocess.run([*run, root], cwd=check.work, capture_output=True, timeout=45)
    finally:
        (root / "denied").chmod(0o700)
    (check.work / (label + ".stdout")).write_bytes(result.stdout)
    (check.work / (label + ".stderr")).write_bytes(result.stderr)
    require(result.returncode == 42 and not result.stderr, f"{label} exit {result.returncode}: {result.stderr!r}")
    require(len(result.stdout.splitlines()) == 84, "missing path comparisons")
    for name in ("file", "ref", "hard", "renamed", "existing", "older"):
        p = root / name
        require(p.read_bytes() == CONTENT and stat.S_IMODE(p.stat().st_mode) == 0o700, f"copy mismatch: {p}")
    for name in ("skip", "newer", "outside/guard"):
        require((root / name).read_bytes() == MARKER, f"unexpected mutation of {name}")
    for name in ("output", "new", "tree", "new-dir", "dangle", "dir-link", "untouched"):
        require(not os.path.lexists(root / name), f"unexpected artifact {name}")
    return result.stdout


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--host-cxx", default="g++")
    parser.add_argument("--host-runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    include = check.sysroot / "usr/lib/cxc/freestanding-fs-paths/include"
    for name, source in HEADERS.items():
        require(source.read_bytes() == (include / name).read_bytes(), f"stale installed {name}")
    obj = check.compile_source(SOURCE, required=[include / name for name in HEADERS])
    image = check.work / "fs.app"
    facts = check.work / "fs.proof.json"
    check.run("fs-link", [*check.base, "--linker=cxclinker", "--link-facts", facts, obj, "-o", image])
    proof = json.loads(facts.read_text())["proof"]
    require(proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and
            proof["target"] == "linux-x86_64" and proof["linker"] == "cxclinker" and
            proof["sdkSysroot"] == str(check.sysroot) and proof["executableBytes"] == image.stat().st_size and
            proof["sdkFsPathsMembersDecoded"] == 4 and proof["sdkFsPathsMembersSelected"] == 3,
            "expected the selected path, canonical and directory providers")
    host = check.work / "control"
    command = [args.host_cxx, "-std=c++23", "-O0", str(SOURCE), "-o", str(host)]
    subprocess.run(command, check=True, timeout=150)
    host_prefix = [args.host_runner.resolve(strict=True)] if args.host_runner else []
    reference = exercise(check, "reference", [*host_prefix, host])
    actual = exercise(check, "selected", [*check.runner, image])
    require(actual == reference, "path differential mismatch")
    receipt = {"reference": command, "exitCode": 42, "pathCases": 84, "copyBytes": len(CONTENT),
               "targetBytes": image.stat().st_size, "sourceHeaders": False, "separateTrees": True}
    (check.work / "comparison.json").write_text(json.dumps(receipt, indent=2) + "\n")
    print(json.dumps(receipt))


if __name__ == "__main__":
    main()
