#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Selected Native owning expected. Exercise cross-TU return, transfer, exceptions and the original profile."""
import argparse
import hashlib
import json
from pathlib import Path

from native_s40_check import NativeCheck, ROOT, require

HEADERS = {"expected": ROOT / "sdk/native-minimal/freestanding-headers/include/expected",
           **{f"cx/{name}.hpp": ROOT / "sdk/runtime/include/cx" / f"{name}.hpp" for name in
              ("native_expected_owner", "native_expected", "native_expected_primary")}}


def tensor_target(check, cx, cases, required):
    support = cx.resolve(strict=True) / "support"
    header = support / "cx/tensor/layout.hpp"
    objects = []
    for source in (header.with_suffix(".cpp"), cases / "tensor.cpp"):
        name = source.stem
        obj = check.work / f"{name}.o"
        deps = check.work / f"{name}.deps.json"
        diag = check.work / f"{name}.diag.json"
        check.run(name, [*check.base, "-I", support, f"--dependency-facts={deps}", f"--diagnostic-facts={diag}",
                         "-c", source, "-o", obj])
        d, g = json.loads(deps.read_text()), json.loads(diag.read_text())
        require(d["accepted"] and d["complete"] and d["safety"] == "ordinary-native" and
                d["target"] == "linux-x64" and d["cxxEdition"] == 29 and d["source"] == str(source) and
                d["objectBytes"] == obj.stat().st_size and d["object"] == str(obj) and g["accepted"] and
                g["complete"] and not g["diagnosticCount"], name)
        paths = set()
        for row in d["inputs"]:
            path = Path(row["path"]).resolve(strict=True)
            require(path in (source, header) or path.is_relative_to(check.sysroot) or
                    path.is_relative_to(check.headers), path)
            require(hashlib.sha256(path.read_bytes()).hexdigest() == row["sha256"], path)
            paths.add(path)
        require({source, header, *required} <= paths, name)
        objects.append(obj)
    check.link_and_run("tensor", objects)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler", required=True, type=Path)
    p.add_argument("--directory", required=True, type=Path)
    p.add_argument("--runner", type=Path)
    p.add_argument("--cx-root", type=Path, help="Also compile and run the real CX tensor layout provider")
    p.add_argument("--installed", action="store_true")
    args = p.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, None if args.installed else HEADERS, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    sdk = check.sysroot / "usr/lib/cxc"
    common = sdk / "freestanding-headers/include"
    memory = sdk / "freestanding-memory/include"
    public = (common if args.installed else check.headers) / "expected"
    owner = (memory if args.installed else check.headers) / "cx/native_expected_owner.hpp"
    existing = common if args.installed else check.headers
    primary = existing / "cx/native_expected_primary.hpp"
    full = existing / "cx/native_expected.hpp"
    for file, path in zip((public, owner, full, primary), HEADERS.values(), strict=True):
        require(file.read_bytes() == path.read_bytes(), f"SDK header mismatch {file.name}")
    required = [public, owner, full, primary, memory / "cx/native_placement_new.hpp"]
    fixtures = ROOT / "dev/tests/fixtures"
    cases = fixtures / "native_s40_expected_owner"
    objects = [check.compile_source(cases / f"{name}.cpp", required=required) for name in ("provider", "consumer")]
    check.link_and_run("owner", objects)
    checked = [check.compile_source(cases / f"{name}.cpp", required=required) for name in ("checked", "access")]
    check.link_and_run("access", [objects[0], *checked])
    trivial = check.compile_source(cases / "trivial.cpp", required=required)
    check.link_and_run("trivial", [trivial])
    conversion = check.compile_source(cases / "conversion.cpp", required=required)
    check.link_and_run("conversion", [conversion])
    rollback = check.compile_source(cases / "rollback.cpp", required=required)
    check.link_and_run("rollback", [rollback])
    check.reject_semantic(cases / "explicit_error.cpp", "invalid implicit conversion")
    check.reject_semantic(cases / "move_only_error.cpp", "no viable function for the call")
    if args.cx_root:
        tensor_target(check, args.cx_root, cases, required)
    for name in ("unsupported_move", "unsupported_destruction", "unsupported_alignment",
                 "unsupported_reference", "unsupported_access", "expected-nontrivial"):
        diag = check.work / f"{name}.diag.json"
        obj = check.work / f"{name}.o"
        source = cases / f"{name}.cpp"
        flags = []
        if name in ("expected-nontrivial", "unsupported_access"):
            flags.append("-fno-exceptions")
        if name == "expected-nontrivial":
            source = fixtures / "native_declval_boundary/expected-nontrivial.cpp"
        check.run(name, [*check.base, *flags, f"--diagnostic-facts={diag}", "-c", source, "-o", obj], expected=1)
        g = json.loads(diag.read_text())
        require(g["complete"] and not g["accepted"] and not obj.exists() and g["source"] == str(source), name)
        first = g["diagnostics"][0]
        expected = "no member of that name" if name == "unsupported_access" else "static assertion failed"
        require(first["stage"] == "semantic" and first["message"] == expected, first)


if __name__ == "__main__":
    main()
