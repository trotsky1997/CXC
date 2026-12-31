#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise algorithms, byte classification, search and typed pointer order on actual Native front-end sources."""
import argparse
import json
from pathlib import Path

from native_s40_check import ROOT, NativeCheck, require

BASE = ROOT / "sdk/native-minimal"
PUBLIC = BASE / "freestanding-headers/include"
RUNTIME = ROOT / "sdk/runtime/include/cx"
HEADERS = {"algorithm": PUBLIC / "algorithm", "cx/algorithm_primitives.hpp": RUNTIME / "algorithm_primitives.hpp",
           "cx/native_functional.hpp": RUNTIME / "native_functional.hpp", "cctype": PUBLIC / "cctype",
           "cstring": BASE / "include/cstring", "utility": PUBLIC / "utility",
           "iterator": PUBLIC / "iterator", "cx/native_vector.hpp": RUNTIME / "native_vector.hpp",
           "cx/utility_core.hpp": RUNTIME / "utility_core.hpp",
           "cx/inline_object_slot.hpp": RUNTIME / "inline_object_slot.hpp",
           "cx/copyable_enum_callback.hpp": RUNTIME / "copyable_enum_callback.hpp"}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--installed", action="store_true", help="Require the SDK's installed headers only")
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, None if args.installed else HEADERS, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    tests = ROOT / "dev/tests/fixtures"
    cases = tests / "native_s40_frontend_primitives"
    paths = {}
    for name, source in HEADERS.items():
        if args.installed:
            component = ("functional" if name in ("cx/native_functional.hpp", "cx/inline_object_slot.hpp",
                                                  "cx/copyable_enum_callback.hpp") else "headers")
            if name == "cx/native_vector.hpp":
                component = "vector"
            root = check.sysroot / "usr/lib/cxc" / ("freestanding-" + component) / "include"
            paths[name] = (check.sysroot / "usr/include" if name == "cstring" else root) / name
            require(paths[name].read_bytes() == source.read_bytes(), f"installed header mismatch {name}")
        else:
            paths[name] = check.headers / name
    alg = (paths["algorithm"], paths["cx/algorithm_primitives.hpp"])
    order = (paths["cx/native_functional.hpp"],)
    utility = (paths["utility"], paths["cx/utility_core.hpp"])
    callback = (*order, paths["cx/copyable_enum_callback.hpp"], paths["cx/inline_object_slot.hpp"])
    for name, required in (("characters", (paths["cstring"], paths["cctype"])), ("pointers", order),
                           ("algorithm", alg), ("ranges", alg), ("range_algorithms", alg),
                           ("conversion", utility), ("callback", callback),
                           ("move_range", (*utility, paths["iterator"], paths["cx/native_vector.hpp"]))):
        obj = check.compile_source(cases / (name + ".cpp"), required=required)
        check.link_and_run(name, [obj])
    for source, message in (
            (cases / "sort_const.cpp", "no viable function for the call"),
            (cases / "pointer_range.cpp", "no viable function for the call"),
            (cases / "read_dangling.cpp", "indirection requires a pointer to an object or function type"),
            (cases / "function_pointer.cpp", "static assertion failed"),
            (tests / "native_selected_functional/unsupported_pointer_order.cpp", "static assertion failed"),
            (cases / "invalid_reference.cpp", "no viable function for the call"),
            (cases / "throwing_swap.cpp", "no viable function for the call"),
            (cases / "invalid_callback.cpp", "no viable function for the call")):
        diag = check.work / (source.stem + ".diag.json")
        obj = check.work / (source.stem + ".o")
        check.run(source.stem, [*check.base, f"--diagnostic-facts={diag}", "-c", source, "-o", obj], expected=1)
        report = json.loads(diag.read_text())
        require(not obj.exists() and not report["accepted"] and report["complete"] and report["source"] == str(source)
                and report["diagnostics"][0]["stage"] == "semantic"
                and report["diagnostics"][0]["message"] == message, source)
    for path, required in (
        ("syntax/parser_names", (paths["cctype"],)),
        ("syntax/parser_specifiers", (paths["cstring"],)),
        ("syntax/module_declaration_origins", order), ("syntax/module_export_constraint", order),
        ("sema/analyzer_exceptions", order),
        ("sema/analyzer_bodies", alg), ("sema/constant_array_storage", alg),
        ("sema/c_designated_initialization", alg), ("sema/class_deduction", alg),
        ("sema/analyzer_exception_sets", alg), ("sema/analyzer_member_pointers", utility),
        ("sema/analyzer_conversions", utility), ("syntax/ast_clone", utility),
        ("sema/comparison_operators", (*alg, *utility)), ("sema/editor_entities", callback),
        ("sema/editor_inlay_facts", callback), ("sema/editor_facts_dump", callback),
        ("sema/editor_type_spelling", utility),
    ):
        check.compile_source(ROOT / "dev/src" / (path + ".cpp"), required=required)


if __name__ == "__main__":
    main()
