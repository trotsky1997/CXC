#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise the actual module-program reader, physical file identities and FIFO graph order."""
import argparse
import os
from pathlib import Path

from native_s40_check import NativeCheck, ROOT, require


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base.extend(["-nostdinc", "-nostdinc++"])
    src = ROOT / "dev/src"
    bmi = check.compile_source(src / "driver/native_module_bmi.cpp")
    main = check.compile_source(ROOT / "dev/tests/fixtures/native_module_manifest/main.cpp",
                                required=[src / "driver/native_strict_module_program.h",
                                          src / "support/path_identity.h", src / "support/file_bytes.h"])
    base = check.work / "inputs"
    base.mkdir()
    manifest = base / "group.tsv"
    outputs = [base / x for x in ("out.o", "safety", "facts")]
    for name in ("main.cpp", "support.cpp", "a.cppm", "b.cppm", "c.cppm", "d.cppm", "e.cppm"):
        (base / name).write_text("// fixture\n")
    os.link(base / "a.cppm", base / "hard.cppm")
    (base / "sym.cppm").symlink_to("a.cppm")
    (base / "dir").symlink_to(".", target_is_directory=True)

    head = "cxc-native-strict-module-program/1\n"
    provider = f"provider\ta\t{base}/a.cppm\n"
    consumer = f"importer\t{base}/main.cpp\ta\n"
    valid = head + provider + consumer
    group = (f"cxc-native-strict-module-program/2\nsupport\tpkg\t{base}/support.cpp\n"
             f"provider\tpkg\ta\t{base}/a.cppm\t-\nimporter\tapp\t{base}/main.cpp\ta\n")
    source_error = "Strict module program sources must be distinct regular absolute C++ files"
    header_error = "invalid Strict module program header or unit budget (2-32)"
    import_error = "invalid or duplicate Strict module program import"
    cases = 0

    def run(name, data, *, order="", error="", paths=outputs):
        nonlocal cases
        require(bool(order) != bool(error), "each case needs a single expected outcome")
        raw = data.encode()
        manifest.write_bytes(raw)
        argv = [manifest, *paths, error, str(len(raw)), order]
        if cases == 0:
            check.link_and_run("manifest", [bmi, main], args=argv)
        else:
            check.run("case-" + name, [check.work / "manifest.app", *argv], expected=42)
        require(manifest.read_bytes() == raw and not any(p.exists() for p in outputs), "unexpected file mutation")
        cases += 1

    run("basic", valid, order="a,importer")
    run("last-line", valid.rstrip("\n"), order="a,importer")
    run("groups", group, order="support,a,importer")
    run("package", group.replace("importer\tapp", "importer\tpkg"),
        error="Strict module source group importer and provider package identities overlap")
    run("orphan", group.replace("support\tpkg", "support\tother"),
        error="Strict module support has no selected provider package other")
    run("support", group.replace(f"support\tpkg\t{base}/support.cpp\n", ""),
        error="Strict module source groups require actual support sources")
    graph = (head + f"provider\tc\t{base}/c.cppm\ta\nprovider\td\t{base}/d.cppm\ta\n"
             + provider + f"provider\tb\t{base}/b.cppm\nprovider\te\t{base}/e.cppm\tb,c,d\n"
             + consumer[:-2] + "e\n")
    run("fifo", graph, order="a,b,c,d,e,importer")
    run("cycle", graph.replace(provider, provider[:-1] + "\tc\n"), error="cycle in selected Strict module provider graph")
    run("missing-import", valid[:-2] + "unknown\n", error="unknown Strict module program provider unknown")
    run("unused", head + f"provider\tb\t{base}/b.cppm\n" + provider + consumer,
        error="unused Strict module program provider b")
    for name, suffix in (("duplicate", "a,a"), ("nul", "a\0b"), ("empty", "a,"), ("reserved", "std.foo")):
        run(name, valid[:-2] + suffix + "\n", error=import_error)
    for name in ("sym.cppm", "dir/a.cppm", "absent.cppm", "sub/../a.cppm", "hard.cppm"):
        if name == "hard.cppm":
            data = head + provider + f"provider\tb\t{base}/hard.cppm\n" + consumer
        else:
            data = valid.replace("/a.cppm", "/" + name)
        run(name.replace("/", "-"), data, error=source_error)
    run("hard-output", valid, paths=[base / "hard.cppm", *outputs[1:]], error=source_error)
    run("duplicate-output", valid, paths=[outputs[0], outputs[0], outputs[2]],
        error="Strict module program outputs must be distinct regular absolute files")
    run("boundary", "x" * (256 * 1024), error=header_error)
    run("excess", "x" * (256 * 1024 + 1), error="Strict module program manifest byte budget exceeded or unreadable")
    lines = [head]
    for i in range(31):
        path = base / f"item{i}.cppm"
        path.touch()
        lines.append(f"provider\titem{i}\t{path}" + (f"\titem{i-1}" if i else "") + "\n")
    chain = "".join(lines) + consumer[:-2] + "item30\n"
    run("limit", chain, order=",".join([*(f"item{i}" for i in range(31)), "importer"]))
    run("excess-units", chain + consumer, error=header_error)
    print(cases, "module manifest cases passed")


if __name__ == "__main__":
    main()
