#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Compare selected Linux weak canonicalization with a hosted C++23 control."""
import argparse
import json
from pathlib import Path
import subprocess

from native_s40_check import NativeCheck, ROOT, require

FIXTURE = ROOT / "dev/tests/fixtures/native_weakly_canonical/main.cpp"
HEADERS = {"cx/" + name: ROOT / "sdk/runtime/include/cx" / name
           for name in ("native_filesystem.hpp", "native_filesystem_path.hpp", "filesystem_path_native.hpp",
                        "filesystem_directory.hpp", "filesystem_recursive_directory.hpp", "filesystem_remove_tree.hpp",
                        "filesystem_links.hpp", "filesystem_copy_tree.hpp")}
HEADERS["filesystem"] = ROOT / "sdk/native-minimal/freestanding-fs-paths/include/filesystem"


def cases(root):
    # Spellings include trailing separators. path::operator== alone could
    # hide changes to the byte representation used by manifest keys.
    directory = str(root)
    tree = directory + "/tree"
    return [
        ("", "", 0), (".", directory, 0), ("..", str(root.parent), 0), ("///", "/", 0),
        ("tree", tree, 0), ("tree/.", tree, 0), ("tree///", tree, 0),
        ("missing", "missing", 0), ("missing/file", "missing/file", 0),
        ("missing/file/", "missing/file/", 0), ("missing//./file", "missing/file", 0),
        ("missing/../link", "link", 0), ("missing/..", ".", 0), ("missing/../..", "..", 0),
        ("./missing", directory + "/missing", 0), ("tree/missing", tree + "/missing", 0),
        ("tree//missing/", tree + "/missing/", 0), ("tree/missing/..", tree + "/", 0),
        ("tree/missing/../file", tree + "/file", 0), ("tree/file", tree + "/file", 0),
        ("tree/file/", tree + "/file/", 0), ("tree/file/sub", tree + "/file/sub", 0),
        ("link", tree + "/sub", 0), ("link/../missing", tree + "/missing", 0),
        ("link//new/./", tree + "/sub/new/", 0), ("link/new/..", tree + "/sub/", 0),
        ("tree/escape/future", directory + "/outside/future", 0),
        (tree + "/escape/future", directory + "/outside/future", 0),
        # Absolute include probes resolve only the existing prefix. If a
        # lexical '..' exposes a link in the missing suffix, do not follow it.
        (tree + "/missing/cache/out.o", tree + "/missing/cache/out.o", 0),
        (tree + "/sub/missing//a/./b.hpp", tree + "/sub/missing/a/b.hpp", 0),
        (tree + "/missing/cache/../../escape", tree + "/escape", 0),
        (tree + "/escape/missing/cache/file", directory + "/outside/missing/cache/file", 0),
        (directory + "/link/missing/../../target.h", tree + "/target.h", 0),
        (tree + "/dangling/missing/cache/file", tree + "/dangling/missing/cache/file", 0),
        ("dangling/file", "dangling/file", 0), ("./dangling/file", directory + "/dangling/file", 0),
        ("tree/dangling", tree + "/dangling", 0),
        ("loop", "", 40), ("loop/next", "", 40), ("tree/loop/missing", "", 40),
        ("q" * 256, "", 36), ("denied/file", "", 13), ("denied/absent/child", "", 13),
    ]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path, help="Unprivileged Linux runner without DAC override")
    parser.add_argument("--host-cxx", default="c++")
    parser.add_argument("--host-runner", type=Path)
    parser.add_argument("--source-headers", action="store_true")
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, HEADERS if args.source_headers else {})
    root = check.work
    include = (check.headers if args.source_headers else
               check.sysroot / "usr/lib/cxc/freestanding-fs-paths/include")
    for name, original in HEADERS.items():
        require((include / name).read_bytes() == original.read_bytes(), f"stale {name}")
    obj = check.compile_source(FIXTURE, required=[include / name for name in HEADERS])
    control = root / "reference"
    command = [args.host_cxx, "-std=c++23", "-O0", str(FIXTURE), "-o", str(control)]
    subprocess.run(command, cwd=root, check=True, timeout=90)
    runner = [str(args.host_runner.resolve(strict=True))] if args.host_runner else []
    tree = root / "tree"
    (tree / "sub").mkdir(parents=True)
    (tree / "file").touch()
    (root / "outside").mkdir()
    (root / "link").symlink_to("tree/sub")
    (tree / "escape").symlink_to("../outside")
    (root / "dangling").symlink_to("absent")
    (tree / "dangling").symlink_to("absent")
    (root / "loop").symlink_to("loop")
    (tree / "loop").symlink_to("../loop")
    denied = root / "denied"
    denied.mkdir()
    (denied / "file").touch()
    rows = cases(root)
    argv = [str(value) for row in rows for value in row]
    (root / "cases.json").write_text(json.dumps(rows, indent=2) + "\n")
    denied.chmod(0)
    try:
        q = subprocess.run([*runner, control, *argv], cwd=root, capture_output=True, timeout=60)
        require(q.returncode == 42 and not q.stdout and not q.stderr,
                f"host case {q.returncode - 50} failed (run without DAC override): {q.stderr!r}")
        check.link_and_run("weakly-canonical", [obj], args=argv)
    finally:
        denied.chmod(0o700)
    report = {"cases": len(rows), "sourceHeaders": args.source_headers, "reference": command,
              "referenceReturn": q.returncode, "nativeEmbeddedNulRefused": True}
    (check.work / "comparison.json").write_text(json.dumps(report, indent=2) + "\n")
    print(f"Native weakly_canonical matches {len(rows)} Linux cases and rejects embedded NUL")


if __name__ == "__main__":
    main()
