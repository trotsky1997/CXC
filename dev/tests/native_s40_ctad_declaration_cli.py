#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check incomplete primary templates, later definitions and the selected nine-part tuple key."""
import argparse
from pathlib import Path

from native_s40_check import NativeCheck, ROOT, require


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--installed", action="store_true")
    parser.add_argument("--cx-root", type=Path, help="Also compile the original CX PDB symbol lookup implementation")
    args = parser.parse_args()
    implementation = ROOT / "sdk/runtime/include/cx/native_tuple.hpp"
    headers = None if args.installed else {"cx/native_tuple.hpp": implementation}
    check = NativeCheck(args.compiler, args.directory, args.runner, headers, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    common = check.sysroot / "usr/lib/cxc/freestanding-headers/include"
    owner = (common if args.installed else check.headers) / "cx/native_tuple.hpp"
    require(owner.read_bytes() == implementation.read_bytes(), "SDK tuple mismatch")
    required = [common / "tuple", owner]
    fixtures = ROOT / "dev/tests/fixtures"
    cases = fixtures / "native_s40_ctad_declaration"
    for name in ("declared", "late", "nine"):
        obj = check.compile_source(cases / f"{name}.cpp", required=required if name == "nine" else ())
        check.link_and_run(name, [obj])
    check.reject_semantic(cases / "incomplete.cpp", "class template argument deduction has no unique viable candidate")
    check.reject_semantic(fixtures / "native_selected_tuple/too_many.cpp", "static assertion failed", location=owner)
    if args.cx_root:
        src = args.cx_root.resolve(strict=True) / "src"
        headers = [src / f"cxdbg_{name}.hpp" for name in
                   ("pdb_symbol_lookup", "pdb_msf", "pdb_dbi", "pdb_type_records", "pdb_public_symbols",
                    "pe_debug", "pe_section_address")]
        check.compile_source(src / "cxdbg_pdb_symbol_lookup.cpp", required=required, external_inputs=headers)


if __name__ == "__main__":
    main()
