#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Runner-compatible selected archive diagnostics. Separate strace tests own syscall observations."""
import argparse
import json
from pathlib import Path
import shutil
import tempfile

from native_s40_check import NativeCheck, require
from native_s40_cp30_archive_controls_cli import path_changes
from native_s40_worker_archive_cli import changes as worker_changes


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner)
    observed = {}
    with tempfile.TemporaryDirectory(dir=check.work) as temporary:
        sdk = Path(temporary) / "relocated"
        shutil.copytree(check.compiler.parent.parent, sdk)
        command = [sdk / "bin/cxc", "sdk", "inspect", "--root", sdk, "--target", "linux-x64", "--json"]
        full = [*command, "--component", "freestanding-runtime"]
        good = json.loads(check.run("baseline", full).stdout)
        require(good["accepted"], "the private installation must be accepted")
        for name, key, headers, members, scope, mutations in (
                ("worker", "worker", 17, 4, "native-joinable-worker-v4", worker_changes),
                ("fs-paths", "fsPaths", 12, 4, "native-counted-fs-paths-v4", path_changes)):
            component = "freestanding-" + name
            archive = sdk / "sysroot/usr/lib/cxc" / component / ("libcxrt-" + name + ".a")
            original = archive.read_bytes()
            entry = good["components"][component]
            require(entry["scope"] == scope and entry["headerFiles"] == headers and
                    entry["archiveMembers"] == members and entry["archiveBytes"] == len(original),
                    f"wrong component inventory: {name}")
            failures = []
            for label, changed, reason in mutations(original):
                archive.write_bytes(changed)
                if not failures:
                    default = json.loads(check.run(name + "-unselected", command).stdout)
                    require(default["accepted"] and default["selectedComponents"] == ["core"] and
                            component not in default["components"] and
                            all(default["work"][key + suffix] == 0 for suffix in
                                ("HeaderFiles", "HeaderBytes", "ArchiveBytes", "ArchiveMembers")),
                            f"invalid default component selection: {name}")
                refused = check.run(name + "-" + label, full, expected=2)
                require(not refused.stdout.strip() and reason.encode() in refused.stderr,
                        f"wrong diagnostic for {label}: {refused.stderr}")
                failures.append(label)
            archive.write_bytes(original)
            restored = json.loads(check.run(name + "-restored", full).stdout)
            require(restored["accepted"] and restored["components"][component] == entry,
                    f"restoration failed: {name}")
            require((check.compiler.parent.parent / archive.relative_to(sdk)).read_bytes() == original,
                    f"original archive changed: {name}")
            observed[component] = {"headers": headers, "members": members, "bytes": len(original),
                                   "rejected": failures, "restored": True, "default": ["core"]}
    (check.work / "comparison.json").write_text(json.dumps(observed, indent=2) + "\n")
    print(json.dumps(observed))


if __name__ == "__main__":
    main()
