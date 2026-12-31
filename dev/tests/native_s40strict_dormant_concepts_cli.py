#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check unselected dependent construction, derivation and callable concepts."""

from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import check_tagged
from native_s40strict_record_forms_cli import MAIN, check_inert

PRELUDE = """#include <type_traits>
namespace std {
template<class A,class B>
concept same = cx::rt::is_same<A,B>::value && cx::rt::is_same<B,A>::value;
template<class X,class Y>
concept inherits = is_base_of<Y,X>::value &&
    is_convertible<const volatile X*,const volatile Y*>::value;
template<class S,class T>
concept converts = __is_convertible(S,T) &&
    ((same<cx::rt::remove_cv_t<S>,void> && same<cx::rt::remove_cv_t<T>,void>) ||
     requires { static_cast<T>(cx::rt::declval<S>()); });
"""
BUILD = """template<class U> concept ends = __is_nothrow_destructible(U);
template<class U,class... I> concept built = ends<U> && __is_constructible(U,I...);
"""
CALL = """template<class G,class... P> concept accepts = is_invocable_v<G,P...>;
template<class G,class... P> concept repeatable = accepts<G,P...>;
"""
PREDICATE = """template<class H,class... B>
concept check = repeatable<H,B...> && converts<invoke_result_t<H,B...>,bool>
    && requires { { !cx::rt::declval<invoke_result_t<H,B...>>() } -> converts<bool>; };
"""
SOURCE = PRELUDE + BUILD + CALL + PREDICATE + "}\n"


def mutations():
    yield "derived-reversed", "is_base_of<Y,X>", "is_base_of<X,Y>"
    yield "derived-same", "is_base_of<Y,X>", "is_base_of<Y,Y>"
    yield "derived-pointer", "volatile X*", "volatile X&"
    yield "derived-missing-cv", "const volatile Y*", "const Y*"
    yield "derived-operator", "X>::value &&", "X>::value ||"
    yield "destructor", "nothrow_destructible", "trivially_destructible"
    yield "constructor", "__is_constructible", "__is_nothrow_constructible"
    yield "constructor-guard", "ends<U>", "ends<int>"
    yield "pack-extra", "U,I...", "U,U,I..."
    yield "pack-missing", "U,I...", "U"
    yield "pack-reference", "U,I...", "U,I&..."
    yield "variable", "is_invocable_v", "is_constructible_v"
    yield "variable-swapped", "is_invocable_v<G,P...>", "is_invocable_v<G,G,P...>"
    yield "variable-pack", "is_invocable_v<G,P...>", "is_invocable_v<G>"
    yield "regular-extra", "accepts<G,P...>", "accepts<G,G,P...>"
    yield "regular-ref", "accepts<G,P...>", "accepts<G&,P...>"
    yield "negated", "!cx::rt::declval", "cx::rt::declval"
    yield "wrong-return", "converts<bool>", "converts<int>"
    yield "wrong-body", "converts<invoke_result_t<H,B...>,bool>", "converts<invoke_result_t<H,B...>,int>"
    yield "wrong-return-trait", "converts<bool>", "same<bool>"
    yield "wrong-return-result", "declval<invoke_result_t<H,B...>>", "declval<invoke_result_t<H>>"
    yield "wrong-result", "converts<invoke_result_t<H,B...>", "converts<invoke_result_t<H>"
    yield "compound-noexcept", " } -> converts", " } noexcept -> converts"
    yield "wrong-same", "is_same<B,A>", "is_same<A,B>"
    yield "wrong-implicit", "__is_convertible(S,T)", "__is_convertible(T,S)"
    yield "wrong-cast", "static_cast<T>", "static_cast<S>"
    yield "wrong-type", "remove_cv_t<T>", "remove_reference_t<T>"
    yield "no-predicate", PREDICATE, ""


def demands():
    yield "callable-zero", "static_assert(!std::accepts<int>);"
    yield "destructible", "static_assert(std::ends<int>);"
    yield "constructible", "static_assert(std::built<int,int>);"
    yield "constructible-false", "static_assert(!std::built<int,int,int>);"
    yield "predicate", "static_assert(!std::check<int>);"
    yield "dependent-duplicate", "template<class T,class... P> concept More=std::is_invocable_v<T,P...>;"
    yield "alias-hit", "template<class F,class... A> int probe(std::invoke_result_t<F,A...>*);"
    yield "base-hit", "template<class X,class Y> int probe(std::is_base_of<Y,X>*);"
    yield "convert-hit", "template<class X,class Y> int probe(std::is_convertible<const volatile X*,const volatile Y*>*);"
    yield "address", "int demand(decltype(&std::is_invocable_v<int>));"
    yield "failed-evaluation", """template<class T> requires std::built<T,T,T>
int select(T t){return t;}
template<class T> int select(T){return 0;}
int pick(){return select(42);}
"""
    yield "selected", """template<class T> requires std::built<T,T>
int select(T t){return t;} int pick(){return select(42);}
"""
    yield "runtime", "bool use(){return std::built<int>;}"


def main():
    check = StrictCheck(__doc__)
    headers = check.headers
    if check.sysroot is None:
        headers = ROOT / "sdk/native-minimal/freestanding-headers/include"
        check.base += ["-ffreestanding", "-I", headers]
    control, _, _ = check.compile_source("control", MAIN)
    machine = Elf(control.read_bytes()).function("main", 1)
    required = [headers / "concepts", headers / "type_traits", check.headers / "cx/native_concepts.hpp"]
    check_inert(check, "concepts", "#include <concepts>" + MAIN, machine, required)
    check_inert(check, "renamed", SOURCE + MAIN, machine)
    check_tagged(check, "both", "#include <concepts>\n#include <utility>" + MAIN, "_ZSt8in_place", machine,
                 [*required, headers / "utility"])
    seen = 0
    for label, old, new in mutations():
        require(SOURCE.count(old) == 1 and old != new, label)
        source = check.work / f"{label}.cpp"
        source.write_text(SOURCE.replace(old, new) + MAIN)
        check.run(label + "-ordinary", [*check.base, "-c", source, "-o", check.work / f"{label}.ordinary.o"], 0)
        expected = ("specialization outside dependent type" if label.startswith("derived-") else
                    "incomplete or evaluated declaration-only concept" if label == "no-predicate" else
                    "template parameter outside")
        check.compile_source(label, source, expected)
        seen += 1
    for label, use in demands():
        source = check.work / f"{label}.cpp"
        source.write_text(SOURCE + use + MAIN)
        check.run(label + "-ordinary", [*check.base, "-c", source, "-o", check.work / f"{label}.ordinary.o"], 0)
        expected = ("specialization outside dependent type" if label in
                    ("base-hit", "convert-hit", "address", "dependent-duplicate") else
                    "incomplete or evaluated declaration-only concept")
        check.compile_source(label, source, expected)
        seen += 1
    print("Strict dormant typed concepts checked with", seen, "refusals")


if __name__ == "__main__":
    main()
