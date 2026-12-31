#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Selected Linux directory iteration over real names, links, errors and multiple kernel buffers."""
import argparse
import json
import os
from pathlib import Path
import shutil
import tempfile

from native_s40_check import NativeCheck, ROOT, require

FIXTURE = ROOT / "dev/tests/fixtures/native_directory_iterator/main.cpp"
COMPONENT = Path("usr/lib/cxc/freestanding-fs-paths")


def populate(root):
    tree = root / "tree"
    tree.mkdir()
    (root / "empty").mkdir()
    (tree / "sub").mkdir()
    (tree / "file").write_bytes(b"data")
    os.link(tree / "file", tree / "hard")
    (tree / "link").symlink_to("file")
    (tree / "dangling").symlink_to("absent")
    (tree / ("q" * 255)).touch()
    (tree / os.fsdecode(b"raw-\xff")).touch()
    (root / "alias").symlink_to("tree", target_is_directory=True)
    many = root / "many"
    many.mkdir()
    for value in range(65536):
        (many / f"{value:05}").touch()


def inspect_archive(check):
    # A private second installation image must be accepted before any
    # negative control. Never write to the selected installation.
    with tempfile.TemporaryDirectory(dir=check.work) as temp:
        copy = Path(temp) / "sdk"
        shutil.copytree(check.compiler.parent.parent, copy)
        archive = copy / "sysroot" / COMPONENT / "libcxrt-fs-paths.a"
        original = archive.read_bytes()
        command = [copy / "bin/cxc", "sdk", "inspect", "--root", copy, "--target", "linux-x64",
                   "--component", "freestanding-runtime", "--json"]
        good = json.loads(check.run("inspect-good", command).stdout)
        require(good["accepted"] and good["work"]["fsPathsArchiveMembers"] == 4, "unexpected installation")
        for label, name, reason in (("member", b"directory.obj/", b"wrong member identity/extent"),
                                    ("export", b"cx_fs_directory_next\0", b"wrong observed symbol identity/extent")):
            index = original.rfind(name)
            require(index >= 0, f"absent {label}")
            changed = bytearray(original)
            changed[index] ^= 1
            archive.write_bytes(changed)
            refused = check.run("inspect-bad-" + label, command, expected=2)
            require(not refused.stdout and b"native freestanding fs-paths archive: " + reason in refused.stderr,
                    f"unexpected failure for wrong {label}: {refused.stderr}")
        archive.write_bytes(original)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner)
    required = []
    for name in ("filesystem_directory.hpp", "filesystem_path_native.hpp", "native_filesystem.hpp"):
        installed = check.sysroot / COMPONENT / "include/cx" / name
        require(installed.read_bytes() == (ROOT / "sdk/runtime/include/cx" / name).read_bytes(), f"stale {name}")
        required.append(installed)
    obj = check.compile_source(FIXTURE, required=required)
    populate(check.work)
    try:
        check.link_and_run("directory", [obj])
    finally:
        shutil.rmtree(check.work / "many")
    proof = json.loads((check.work / "directory.proof.json").read_text())["proof"]
    require(proof["sdkFsPathsMembersDecoded"] == 4 and proof["sdkFsPathsMembersSelected"] == 2,
            "expected paths and directory providers only")
    inspect_archive(check)
    print("Selected Native directory stream, 65536 entries, ownership, errors and archive controls PASS")


if __name__ == "__main__":
    main()
