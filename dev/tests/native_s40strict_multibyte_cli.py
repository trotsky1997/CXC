#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Reconcile a fixed conversion state with the narrow policy in either include order."""
import re

from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf
from native_s40_strict_check import StrictCheck
from native_s40strict_decimal_rounding_cli import reject
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf


def main():
    check = StrictCheck(__doc__)
    if not check.sysroot:
        check.base += ["-ffreestanding", "-I", ROOT / "sdk/native-minimal/freestanding-headers/include"]
    mb = "#include <cx/mbstate.hpp>\n"
    policy = "#include <cx/native_char_traits.hpp>\n"
    headers = check.sysroot / "usr/lib/cxc/freestanding-stdio/include" if check.sysroot else check.headers
    raw = (headers / "cx/mbstate.hpp").read_text().replace("#pragma once", "")
    renamed = re.sub(r"\b(cx_mbstate|pending|count|expected|surrogate|mbstate_t)\b", r"other_\1", raw)
    cases = (("record", mb), ("tag-first", policy + mb), ("definition-first", mb + policy),
             ("renamed", renamed), ("prior", "struct other_cx_mbstate;\n" + renamed))
    for name, text in cases:
        obj, proof, _ = check.compile_source(name, text + MAIN)
        require(proof["functions"] == proof["machineFunctions"] == 1 and proof["runtimeCallChecks"] == 0
                and [x["symbol"] for x in Elf(obj.read_bytes()).syms if x["symbol"]] == ["main"]
                and physical_elf(obj, proof), name)
        check.link_and_run(name, obj)
    changed = (
        ("pending[4]", "pending[3]"), ("pending[4]", "pending[5]"), ("pending[4]", "pending[2][2]"),
        ("unsigned char pending", "signed char pending"), ("unsigned char count", "short count"),
        ("unsigned char count", "volatile unsigned char count"), ("expected;", "expected = 0;"),
        ("unsigned char expected", "mutable unsigned char expected"),
        ("unsigned short surrogate", "short surrogate"), ("surrogate;", "surrogate:15;"),
        ("surrogate;", "surrogate; int extra;"), ("surrogate;", "surrogate; void f();"),
        ("struct cx_mbstate", "struct alignas(16) cx_mbstate"),
        ("struct cx_mbstate", "struct cx_mbstate final"), ("} mbstate_t", "} *mbstate_t"),
    )
    for i, (before, after) in enumerate(changed):
        require(before in raw, before)
        reject(check, f"change-{i}", raw.replace(before, after) + MAIN)
    extras = ("mbstate_t obj{};", "mbstate_t* pointer;", "inline int get(mbstate_t v){return v.count;}",
              "int size(){return sizeof(mbstate_t);}", "auto field=&cx_mbstate::surrogate;",
              "inline void other(){mbstate_t state{};state.count=1;}", "struct cx_mbstate;")
    for i, extra in enumerate(extras):
        reject(check, f"extra-{i}", mb + policy + extra + MAIN)
    print(len(cases), "conversion states,", len(changed) + len(extras), "ordinary-compiled refusals")


if __name__ == "__main__":
    main()
