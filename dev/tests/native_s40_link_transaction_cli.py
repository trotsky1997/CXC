#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Validate ordinary Native link-output backup, rollback and commit in an isolated directory."""
import argparse
import json
import os
from pathlib import Path
import shutil

from native_s40_check import NativeCheck, ROOT, require
from native_s40_output_transaction_archive_cli import wrong_export


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base.extend(["-nostdinc", "-nostdinc++"])
    base = check.work
    (base / "pair").mkdir()
    for name, data in (("image", b"old"), ("facts", b"old-facts"), ("replaced", b"old"),
                       ("pair/image", b"sibling"), ("pair/first", b"previous")):
        (base / name).write_bytes(data)
    os.link(base / "image", base / "alias")
    (base / "link").symlink_to("image")
    (base / "dangling").symlink_to("missing")
    os.mkfifo(base / "fifo")
    facts = (base / "facts").stat()
    inputs = [ROOT / f"dev/src/driver/native_{kind}_transaction.h" for kind in ("output", "link")]
    inputs.append(check.sysroot / "usr/lib/cxc/freestanding-platform/include/cx/native_platform_linux.hpp")
    fixture = ROOT / "dev/tests/fixtures/native_link_transaction"
    check.link_and_run("publish", [check.compile_source(fixture / "main.cpp", required=inputs)])
    require((base / "image").samefile(base / "alias") and (base / "image").stat().st_nlink == 2
            and (base / "image").read_bytes() == b"old" and not (base / "absent").exists()
            and (base / "facts").stat().st_ino == facts.st_ino and (base / "facts").read_bytes() == b"old-facts"
            and (base / "pair/first").read_bytes() == b"new\0bytes" and (base / "pair/second").read_bytes() == b"final"
            and not list(base.rglob(".cxc-output-*")), "rollback, commit or cleanup failure")
    stage = base / ".cxc-output-123456"
    stage.mkdir()
    recovery = base / "recover"
    recovery.write_bytes(b"keep me")
    identity = recovery.stat()
    check.link_and_run("backup", [check.compile_source(fixture / "backup.cpp", required=inputs)])
    kept = [d for d in base.rglob(".cxc-output-*") if d != stage]
    require(len(kept) == 1 and not recovery.exists(), "missing recovery stage")
    saved = kept[0] / "payload"
    require(saved.stat().st_ino == identity.st_ino and saved.read_bytes() == b"keep me",
            "lost original inode after failed restoration")
    saved.rename(recovery)
    kept[0].rmdir()
    require((stage / "payload").samefile(base / "image") and (base / "image").stat().st_nlink == 3
            and (base / "replaced").read_bytes() == b"other" and list(base.rglob(".cxc-output-*")) == [stage],
            "invalid backup identity or leaked stage")
    sdk = check.compiler.parent.parent
    argv = ["sdk", "inspect", "--root", sdk, "--target", "linux-x64", "--json", "--component", "freestanding-runtime"]
    report = json.loads(check.run("inspect", [check.compiler, *argv]).stdout)
    component = report["components"]["freestanding-platform"]
    require(report["accepted"] and component["scope"] == "native-linux-platform-paths-v13" and
            component["headerFiles"] == 49 and component["archiveMembers"] == 4, "incorrect selected platform")
    copy = base / "invalid-sdk"
    shutil.copytree(sdk, copy)
    archive = copy / Path(component["archive"]).relative_to(sdk)
    archive.write_bytes(wrong_export(archive.read_bytes(), b"_ZN2cx6native20retain_output_backupEPKcmS2_m"))
    argv[3] = copy
    refused = check.run("wrong-backup-export", [copy / "bin/cxc", *argv], expected=2)
    require(not refused.stdout.strip() and b"unexpected or non-callable export" in refused.stderr,
            "modified backup export was accepted or misdiagnosed")
    print("installed platform v13 and modified-export rejection passed")


if __name__ == "__main__":
    main()
