#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check the Strict iterator tag chain, associated types and specialization boundary."""
from pathlib import Path

from native_s40_check import require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40_strict_reference_cast_cli import REFUSED, unit


TAGS = """struct Write {};
struct Read {};
struct Multi : public Read {};
struct Both : Multi {};
struct Direct : Both {};"""
PRIMARY = """
template<class Source> struct Properties {
    using Offset = typename Source::Offset;
    using Value = typename Source::Value;
    using Address = typename Source::Address;
    using Access = typename Source::Access;
    using Group = typename Source::Group;
};"""
POINTER = """
template<class U> struct Properties<U*> {
    using Offset = decltype(static_cast<const char*>(nullptr) - static_cast<const char*>(nullptr));
    using Value = remove_cv_t<U>;
    using Address = U*;
    using Access = U&;
    using Group = Direct;
};"""
FAMILY = TAGS + PRIMARY + POINTER
CLASS = "class declaration outside checked fixed scalar-field object scope"
SPECIALIZATION = "specialization outside type-only iterator traits"


def main():
    parser = StrictCheck.parser(__doc__)
    parser.add_argument("--before-algorithms", action="store_true",
                        help="Require precisely the four older algorithm refusals in the complete header")
    args = parser.parse_args()
    check = StrictCheck(__doc__, args)
    required = (check.headers / "cx/type_traits_core.hpp",)
    control, baseline, _ = check.compile_source("control", unit(""), required=required)
    machine = Elf(control.read_bytes()).function("main", 1)

    def inspect(name, path, report, tags, records):
        actual = Elf(path.read_bytes())
        require(report["lookupIdentityChecks"] == baseline["lookupIdentityChecks"] + tags
                and report["typeOnlyTemplateChecks"] == baseline["typeOnlyTemplateChecks"] + 2 * records
                and report["typeOnlyTemplateAliasChecks"] == baseline["typeOnlyTemplateAliasChecks"] + 2 * records
                and report["typeOnlyTemplatePartialChecks"] == baseline["typeOnlyTemplatePartialChecks"] + records
                and all(report[k] == 1 for k in ("functions", "sourceFunctionsChecked", "runtimeFunctionChecks",
                                                "machineFunctions", "abiFunctions"))
                and all(report[k] == 0 for k in ("templateInstanceChecks", "templateCallChecks",
                                                "runtimeCallChecks", "constantValueChecks"))
                and [s["symbol"] for s in actual.syms if s["symbol"]] == ["main"]
                and exact_body(machine, actual.function("main", 1)), name)

    sdk = check.headers / "cx/iterator_core.hpp"
    obj, report, rows = check.compile_source("sdk", "#include <cx/iterator_core.hpp>\nint main(){return 42;}",
                                            REFUSED if args.before_algorithms else None, required=(*required, sdk))
    if args.before_algorithms:
        require(all(Path(r["file"]).resolve() == sdk and r["message"] == REFUSED for r in rows)
                and [r["line"] for r in rows] == [38, 78, 89, 115], rows)
    else:
        inspect("sdk", obj, report, 9, 1)
        check.link_and_run("sdk", obj)

    for name, body, lookups, records in (
            ("roots", TAGS, 5, 0), ("renamed", FAMILY, 5, 1),
            ("multiple", FAMILY + (PRIMARY + POINTER).replace("Properties", "Second"), 5, 2),
            ("difference", FAMILY + "\nusing Distance = typename Properties<char*>::Offset;", 6, 1)):
        obj, report, _ = check.compile_source(name, unit(body), required=required)
        inspect(name, obj, report, lookups, records)
        if name == "difference":
            check.link_and_run(name, obj)

    tags = {
        "class-key": "class Tag {};",
        "align": "struct alignas(8) Tag {};",
        "final": "struct Tag final {};",
        "member": "struct Tag {using X=int;};",
        "constructor": "struct Tag {Tag(){}};",
        "destructor": "struct Tag {~Tag(){}};",
        "virtual": "struct Tag : virtual Read {};",
        "private": "struct Tag : private Read {};",
        "protected": "struct Tag : protected Read {};",
        "multiple-bases": "struct Tag : Read, Write {};",
        "tag-layout": "int marker(decltype(sizeof(Direct)));",
        "tag-instance": "int live(){Direct d{}; return 42;}",
    }
    for name, body in tags.items():
        msg = "object lifetime outside checked fixed scalar-field scope" if name == "tag-instance" else CLASS
        check.compile_source(name, unit(TAGS + "\n" + body), msg)
    mutations = {
        "different-nested": ("Source::Access", "Source::Offset"),
        "different-alias": ("Address = U*", "Another = U*"),
        "nested-ref": ("Source::Group", "Source::Group&"),
        "missing": ("using Group = Direct;", ""),
        "extra": ("using Access = U&;", "using Access = U&; using Other=U;"),
        "primary-final": ("struct Properties {", "struct Properties final {"),
        "primary-base": ("struct Properties {", "struct Properties : Write {"),
        "primary-field": ("struct Properties {", "struct Properties { int field;"),
        "partial-final": ("Properties<U*> {", "Properties<U*> final {"),
        "partial-base": ("Properties<U*> {", "Properties<U*> : Read {"),
        "partial-qualified": ("Properties<U*>", "Properties<const U*>"),
        "partial-ref": ("Properties<U*>", "Properties<U&>"),
        "partial-field": ("Properties<U*> {", "Properties<U*> { U field;"),
        "partial-predicate": ("template<class U>", "template<class U> requires true"),
        "offset-operator": (" - static_cast", " == static_cast"),
        "offset-argument": ("nullptr", "0"),
        "offset-target": ("const char*", "char*"),
        "offset-replaced": ("decltype(static_cast<const char*>(nullptr) - static_cast<const char*>(nullptr))", "long"),
        "value-transform": ("remove_cv_t", "remove_cvref_t"),
        "value-unstripped": ("remove_cv_t<U>", "U"),
        "wrong-pointer": ("Address = U*", "Address = const U*"),
        "wrong-reference": ("Access = U&", "Access = U&&"),
        "group-depth": ("Group = Direct", "Group = Both"),
        "alias-order": ("using Address = U*;\n    using Access = U&;", "using Access = U&; using Address = U*;"),
    }
    for name, (old, new) in mutations.items():
        require(FAMILY.count(old) > 0, name)
        check.compile_source(name, unit(FAMILY.replace(old, new)), REFUSED)
    uses = {
        "integer": "using D=typename Properties<int*>::Offset;",
        "const-char": "using D=typename Properties<const char*>::Offset;",
        "address": "int marker(Properties<char*>*);",
        "sizeof": "int marker(decltype(sizeof(Properties<char*>)));",
        "dependent-pointer": "template<class T> int marker(Properties<T*>*);",
        "dependent-cv": "template<class T> int marker(Properties<const T>*);",
        "tag-param": "int extra(Direct* x){return 42;}",
        "traits-param": "using D=typename Properties<char*>::Offset; int extra(Properties<char*>* x){return 42;}",
        "live": "int use(){ Properties<char*> p{}; return 42; }",
        "full": "template<> struct Properties<int> {};",
        "extern": "extern template struct Properties<char*>;",
        "explicit": "template struct Properties<char*>;",
    }
    for name, body in uses.items():
        msg = {"explicit": "explicit instantiation of type-only iterator traits",
               "live": "object lifetime outside checked fixed scalar-field scope",
               "tag-param": "runtime function demand involving a declaration-only iterator type",
               "traits-param": "runtime function demand involving a declaration-only iterator type"}.get(name, SPECIALIZATION)
        _, _, rows = check.compile_source(name, unit(FAMILY + "\n" + body), msg)
        if name in ("integer", "const-char", "address", "sizeof", "dependent-pointer", "dependent-cv"):
            require(len(rows) == 1, name)
    prior = check.work / "prior.cpp"
    prior.write_text("int prior(){return 42;}\n")
    _, _, rows = check.compile_source("grouped", unit(FAMILY), REFUSED, prior)
    require(any(r["message"] == CLASS for r in rows), "grouped tags admitted")
    print(f"Strict iterator trait aliases returned 42, {len(tags)+len(mutations)+len(uses)+1} targeted refusals")


if __name__ == "__main__":
    main()
