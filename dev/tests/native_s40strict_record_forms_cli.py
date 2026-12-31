#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Verify the complete declaration-only two-field record, including its actual guide."""

from pathlib import Path

from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40_strict_reference_cast_cli import REFUSED
from native_s40_strict_template_record_cli import SELECTED

MAIN = "\nint main(){return 42;}\n"
CORE = "#include <cx/utility_core.hpp>\n"


def mutations():
    yield "tag-collision", "pair_detail::mapped_args_t,", "pair_detail::default_mapped_t,"
    yield "different-tag", "struct mapped_args_t {};", "struct mapped_args_t {int member;};"
    yield "named-tag", "pair_detail::default_mapped_t,", "pair_detail::default_mapped_t x,"
    yield "tag-implicit", "explicit pair(pair_detail::default", "pair(pair_detail::default"
    yield "tag-guard", "First,A) && __is_constructible(Second)", "First,First) && __is_constructible(Second)"
    default = "\n        :first(cx::rt::forward<A>(a)),second()"
    yield "tag-temporary", "First,A&&))" + default, "Second,A&&))" + default
    yield "pack-count", "sizeof...(Args)>1", "sizeof...(Args)>0"
    yield "pack-type", "Second,Args&&...", "First,Args&&..."
    pack = "\n        :first(cx::rt::forward<A>(a)),second(cx::rt::forward<Args>"
    yield "pack-temporary", "First,A&&))" + pack, "Second,A&&))" + pack
    yield "pack-arguments", "forward<Args>(args)...", "forward<Args>(a)..."
    yield "pack-shadow", "Args&&... args)", "Args&&... args, int excess=0)"
    yield "explicit-conversion", "__is_convertible(const A&,First)", "__is_convertible(const A&,Second)"
    yield "signed-conversion", "!__is_convertible(B&&,Second)", "__is_convertible(B&&,Second)"
    yield "copy-predicate", "is_same<A,First>::value || !is_same<B,Second>", "is_same<A,First>::value || !is_same<A,Second>"
    yield "reference-guard", "!is_reference<First>::value && !is_reference<Second>", "!is_reference<First>::value && !is_reference<First>"
    yield "wrong-ctor", "__is_constructible(Second,const B&)", "__is_constructible(First,const B&)"
    yield "argument-order", "pair(const pair<A,B>& source)", "pair(const pair<B,A>& source)"
    yield "copy-first", "first(source.first)", "first(source.second)"
    yield "move-first", "forward<A>(source.first)", "forward<B>(source.first)"
    yield "move-swap", "forward<B>(source.second)", "forward<B>(source.first)"
    yield "move-side-effect", "forward<B>(source.second)) {}", "forward<B>(source.second)) {return;}"
    yield "ordering-guard", "remove_cvref_t<First>", "remove_cvref_t<Second>"
    yield "ordering-transform", "remove_cvref_t<Second>", "remove_cv_t<Second>"
    yield "unordered-branch", "first != other.first", "first == other.first"
    yield "unordered-fallback", "second <= other.second", "second < other.second"
    yield "reverse-lt", "return other < *this", "return other <= *this"
    yield "reverse-le", "return other <= *this", "return other < *this"
    yield "fallback", "!(other.second < second)", "!(second < other.second)"
    yield "wrong-guide", "pair(A,B)->pair<A,B>", "pair(A,B)->pair<B,A>"
    yield "guide-by-ref", "pair(A,B)->pair<A,B>", "pair(A&,B)->pair<A,B>"
    yield "explicit-guide", "pair(A,B)->pair<A,B>", "explicit pair(A,B)->pair<A,B>"
    yield "extra-guide", "pair(A,B)->pair<A,B>;", "pair(A,B)->pair<A,B>; template<class T> pair(T)->pair<T,T>;"


def check_inert(check, name, source, machine, required=()):
    obj, summary, _ = check.compile_source(name, source, required=required)
    elf = Elf(obj.read_bytes())
    require(all(summary[k] == 1 for k in ("functions", "sourceFunctionsChecked", "runtimeFunctionChecks",
                                           "machineFunctions", "abiFunctions"))
            and all(summary[k] == 0 for k in ("templateInstanceChecks", "templateCallChecks", "referenceBindings",
                                               "runtimeCallChecks", "constantValueChecks"))
            and [s["symbol"] for s in elf.syms if s["symbol"]] == ["main"]
            and exact_body(machine, elf.function("main", 1)), name)
    check.link_and_run(name, obj)


def run(check, public=False):
    header = check.headers / "cx/utility_core.hpp"
    baseline, _, _ = check.compile_source("control", MAIN)
    machine = Elf(baseline.read_bytes()).function("main", 1)
    check_inert(check, "utility-core", CORE + MAIN, machine, [header])
    # The public facade additionally imports limits, type_traits and
    # numerous algorithms. Demand positive closure only when requested.
    if public:
        if check.sysroot is None:
            check.base += ["-ffreestanding", "-I", ROOT / "sdk/native-minimal/freestanding-headers/include"]
        from native_s40strict_dispatch_tag_cli import check_tagged
        check_tagged(check, "utility", "#include <utility>" + MAIN, "_ZSt8in_place", machine, [header])

    content = header.read_text().replace("#pragma once", "")
    renamed = content.replace("pair", "Duo").replace("First", "Left").replace("Second", "Right")
    check_inert(check, "renamed", renamed + MAIN, machine)
    for label, old, new in mutations():
        require(old in content, label)
        source = content.replace(old, new) + MAIN
        _, _, rows = check.compile_source(label, source, REFUSED)
        mark = "template<class A,class B> " if "guide" in label else "struct pair {"
        line = next(i for i, row in enumerate(source.splitlines(), 1) if mark in row)
        require(any(row["line"] == line and row["message"] == REFUSED for row in rows), label)

    uses = {
        "same-guide-key": "template<class T,class U> int marker(cx::rt::pair<T,U>*);",
        "same-guide-key-again": "template<class T,class U> int marker(cx::rt::pair<T,U>*,cx::rt::pair<T,U>*);",
        "other-key": "template<class T,class U> int marker(cx::rt::pair<U,T>*);",
        "unevaluated": "int marker(decltype(sizeof(cx::rt::pair<int,int>)));",
        "address": "int marker(decltype(&cx::rt::pair<int,int>::first));",
        "runtime": "int call(){cx::rt::pair<int,int> a(1,2),b{};return a>=b;}",
        "tag-demand": "int call(){cx::rt::pair<int,int> a(cx::rt::pair_detail::default_mapped_t{},2);return a.first;}",
        "converting": "int call(){cx::rt::pair<int,int> a{};cx::rt::pair<long,long> b(a);return b.first;}",
    }
    for label, declaration in uses.items():
        _, _, rows = check.compile_source(label, CORE + declaration + MAIN, SELECTED)
        require(any(Path(r["file"]).resolve() == header and r["message"] == SELECTED for r in rows), label)
    check.compile_source("deduced", CORE + "int call(){cx::rt::pair a(1,2);return a.first;}" + MAIN, REFUSED)
    check.compile_source("instantiated", CORE + "template struct cx::rt::pair<int,int>;" + MAIN,
                         "explicit instantiation of a declaration-only class template")
    prior = check.work / "prior.cpp"
    prior.write_text("int prior(){return 0;}\n")
    check.compile_source("grouped", CORE + MAIN, REFUSED, prior)
    print("Strict record forms and guide checked with", len(list(mutations())) + len(uses) + 3, "refusals")


def main():
    parser = StrictCheck.parser(__doc__)
    parser.add_argument("--public", action="store_true", help="Additionally require the complete public <utility>")
    args = parser.parse_args()
    run(StrictCheck(__doc__, args), args.public)


if __name__ == "__main__":
    main()
