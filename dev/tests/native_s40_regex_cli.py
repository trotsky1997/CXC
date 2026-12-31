#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check narrow Native regex and real CX diagnostic extraction and export-name validation."""
import argparse
from pathlib import Path

from native_s40_check import NativeCheck, ROOT, require

HEADERS = {
    "regex": ROOT / "sdk/native-minimal/freestanding-stdexcept/include/regex",
    "type_traits": ROOT / "sdk/native-minimal/freestanding-headers/include/type_traits",
    **{f"cx/native_regex/{name}.hpp": ROOT / f"sdk/runtime/include/cx/{name}.hpp" for name in
       ("regex", "regex_constants", "regex_compile", "regex_execute", "regex_iteration", "regex_token")},
}


def project_target(check, root, cases, required):
    root = root.resolve(strict=True)
    src = root / "src"
    support = root / "support"
    vendor = root / "third_party/include"
    flags = ("-I", src, "-I", support, "-I", vendor)
    common = [src / "cx.hpp", src / "filesystem.hpp", src / "machine.hpp", vendor / "nlohmann/json.hpp"]
    common += [support / f"cx/json_{name}.hpp" for name in ("profile", "linux_path", "hex", "decimal", "ascii")]
    backend = src / "msvc_backend.hpp"
    objects = [check.compile_source(src / "path_conversion.cpp", flags=flags, external_inputs=common),
               check.compile_source(src / "msvc_diagnostics.cpp", required=required, flags=flags,
                                    external_inputs=[*common, backend]),
               check.compile_source(cases / "project.cpp", required=required, flags=flags,
                                    external_inputs=[*common, backend, src / "wasm_export_names.hpp"])]
    check.link_and_run("project", objects)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--installed", action="store_true")
    parser.add_argument("--cx-root", type=Path, help="Also build and run the original CX production sources")
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, None if args.installed else HEADERS, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    sdk = check.sysroot / "usr/lib/cxc"
    selected = {}
    for name, file in HEADERS.items():
        component = "freestanding-headers" if name == "type_traits" else "freestanding-stdexcept"
        header = (sdk / component / "include" if args.installed else check.headers) / name
        require(header.read_bytes() == file.read_bytes(), f"SDK header mismatch {name}")
        selected[name] = header
    required = [*selected.values(), sdk / "freestanding-stdexcept/include/stdexcept",
                sdk / "freestanding-vector/include/vector", sdk / "freestanding-memory/include/memory"]
    cases = ROOT / "dev/tests/fixtures/native_s40_regex"
    for name in ("behavior", "budget"):
        obj = check.compile_source(cases / (name + ".cpp"), required=required)
        check.link_and_run(name, [obj])
    for name in ("rvalue", "iterator_temporary"):
        check.reject_semantic(cases / (name + ".cpp"), "use of a deleted function")
    check.reject_semantic(cases / "grammar.cpp", "static assertion failed", location=selected["cx/native_regex/regex.hpp"])
    if args.cx_root:
        project_target(check, args.cx_root, cases, required)


if __name__ == "__main__":
    main()
