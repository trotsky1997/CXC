#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise selected Native variant owners, visitors and span borrows, optionally with original CX code."""
import argparse
from pathlib import Path

from native_s40_check import NativeCheck, ROOT, require

HEADERS = {
    "utility": ROOT / "sdk/native-minimal/freestanding-headers/include/utility",
    "variant": ROOT / "sdk/native-minimal/freestanding-memory/include/variant",
    "cx/native_variant.hpp": ROOT / "sdk/runtime/include/cx/native_variant.hpp",
    "cx/native_span.hpp": ROOT / "sdk/runtime/include/cx/native_span.hpp",
}


def project_target(check, cx, cases, required):
    src = cx.resolve(strict=True) / "src"
    msf = src / "cxdbg_pdb_msf.hpp"
    rules = src / "cxlint_typed_rules.hpp"
    lint = src / "cxlint.hpp"
    objects = [check.compile_source(source, flags=("-I", src), required=required, external_inputs=headers)
               for source, headers in ((msf.with_suffix(".cpp"), (msf,)),
                                       (rules.with_suffix(".cpp"), (rules, lint)),
                                       (cases / "project.cpp", (msf, rules, lint)))]
    check.link_and_run("project", objects)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--installed", action="store_true")
    parser.add_argument("--cx-root", type=Path, help="Also build and run CX MSF extraction and typed lint rules")
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, None if args.installed else HEADERS, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    sdk = check.sysroot / "usr/lib/cxc"
    memory = sdk / "freestanding-memory/include"
    common = sdk / "freestanding-headers/include"
    public = (memory if args.installed else check.headers) / "variant"
    owner = (memory if args.installed else check.headers) / "cx/native_variant.hpp"
    view = (common if args.installed else check.headers) / "cx/native_span.hpp"
    utility = (common if args.installed else check.headers) / "utility"
    for file, source in zip((utility, public, owner, view), HEADERS.values()):
        require(file.read_bytes() == source.read_bytes(), f"SDK header mismatch {file.name}")
    required = (utility, public, owner, common / "span", view, memory / "cx/native_placement_new.hpp")
    cases = ROOT / "dev/tests/fixtures/native_s40_variant"
    obj = check.compile_source(cases / "dispatch.cpp", required=required)
    check.link_and_run("dispatch", [obj])
    for name in ("duplicate", "throwing_move", "mixed_results"):
        check.reject_semantic(cases / (name + ".cpp"), "static assertion failed", location=owner)
    for name in ("absent_tag", "wrong_arguments"):
        check.reject_semantic(cases / (name + ".cpp"), "no viable function for the call")
    check.reject_semantic(cases / "temporary.cpp", "use of a deleted function")
    for name in ("const_drop", "bool_vector"):
        check.reject_semantic(cases / (name + ".cpp"), "no viable function for the call")
    check.reject_semantic(cases / "mutable_owner.cpp", "static assertion failed", location=view)
    if args.cx_root:
        project_target(check, args.cx_root, cases, required)


if __name__ == "__main__":
    main()
