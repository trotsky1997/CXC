#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Reconcile direct call and lvalue wrapper declarations, without executing either."""
import argparse
import json
from pathlib import Path
import re

from native_s40_check import NativeCheck, ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf
from native_s40strict_algorithm_access_cli import pair
from native_s40strict_extent_record_cli import MAIN, header_identity
from native_s40strict_span_inputs_cli import verify

HEADER = ROOT / "sdk/runtime/include/cx/functional_core.hpp"
CORE = "#include <cx/functional_core.hpp>\n"
UTILITY = "#include <utility>\n"
ALGORITHM = "#include <algorithm>\n"


def declarations():
    text = HEADER.read_text()
    require(text.count("#pragma once") == 1, HEADER)
    return text.replace("#pragma once", "")


def positives():
    yield "direct", CORE
    yield "twice", CORE + CORE
    yield "forward", UTILITY + CORE
    yield "redeclare", CORE + UTILITY
    yield "both", ALGORITHM + CORE
    yield "reverse", CORE + ALGORITHM
    names = {"less": "Ascending", "equal_to": "Same", "Left": "First", "Right": "Second",
             "is_transparent": "policy", "left": "a", "right": "b", "invoke": "call",
             "target": "action", "reference_wrapper": "Lvalue", "object_": "address_",
             "object": "source", "get": "value", "ref": "borrow", "cref": "read_only"}
    yield "renamed", re.sub(r"\b\w+\b", lambda m: names.get(m[0], m[0]), declarations())


def negatives():
    text = declarations()
    for name, old, new in (
        ("primary-default", "class T = void", "class T = int"),
        ("primary-result", "constexpr bool operator()", "constexpr int operator()"),
        ("primary-parameter", "const T& left", "T& left"),
        ("primary-ref", "const T& right", "const T right"),
        ("primary-cv", "right) const {", "right) {"),
        ("primary-swap", "return left < right;", "return right < left;"),
        ("primary-operator", "return left == right;", "return left != right;"),
        ("transparent-argument", "struct less<void>", "struct less<int>"),
        ("transparent-alias", "is_transparent = void", "is_transparent = int"),
        ("transparent-return", "forward<Left>(left) < cx::rt::forward<Right>(right);",
         "forward<Right>(right) < cx::rt::forward<Left>(left);"),
        ("transparent-decltype", "forward<Left>(left) == cx", "forward<Right>(left) == cx"),
        ("transparent-operator", "forward<Left>(left) < cx", "forward<Left>(left) > cx"),
        ("transparent-reference", "Left&& left", "Left& left"),
        ("transparent-forward", "forward<Right>(right)", "move(right)"),
        ("invoke-target", "return cx::rt::forward<F>(target)", "return target"),
        ("invoke-pack", "forward<Args>(args)...);", "forward<F>(args)...);"),
        ("invoke-operand", "forward<Args>(args)...))", "move(args)...))"),
        ("invoke-signature", "invoke(F&& target", "invoke(F& target"),
        ("invoke-pack-type", "Args&&... args", "Args&... args"),
        ("invoke-result", "-> decltype(cx::rt::forward<F>(target)", "-> decltype(target"),
        ("field-access", "class reference_wrapper {", "struct reference_wrapper {"),
        ("field-extra", "T* object_;", "T* object_; int extra;"),
        ("field-mutable", "T* object_;", "mutable T* object_;"),
        ("alias-pointee", "using type = T;", "using type = T*;"),
        ("borrow-address", "__builtin_addressof(object)", "&object"),
        ("borrow-null", "__builtin_addressof(object)", "nullptr"),
        ("borrow-rvalue", "reference_wrapper(T& object)", "reference_wrapper(const T& object)"),
        ("borrow-rebind", "addressof(object)) {}", "addressof(object)) {object_=nullptr;}"),
        ("borrow-temporary", "reference_wrapper(T&&) = delete;", "reference_wrapper(T&&) noexcept {}"),
        ("borrow-no-delete", "reference_wrapper(T&&) = delete;", ""),
        ("borrow-referent", "return *object_;", "return object_[1];"),
        ("borrow-projection", "return get();", "return *object_;"),
        ("borrow-explicit", "operator T&()", "explicit operator T&()"),
        ("borrow-unsafe", "declval<T&>()", "declval<T&&>()"),
        ("borrow-target", "invoke(get(),", "invoke(*object_,"),
        ("borrow-call", "invoke(get(), cx::rt::forward<Args>(args)...)", "invoke(get(), args...)"),
        ("borrow-pack", "operator()(Args&&...", "operator()(Args&..."),
        ("factory-address", "reference_wrapper<T>(value)", "reference_wrapper<T>(*(&value))"),
        ("factory-type", "reference_wrapper<T>(value)", "reference_wrapper<const T>(value)"),
        ("factory-default", "ref(T& value)", "ref(T& value=T{})"),
        ("factory-missing", "template<class T> void ref(const T&&) = delete;", ""),
        ("factory-guard", "void cref(const T&&)", "void cref(T&&)"),
        ("factory-value", "cref(const T& value)", "cref(T value)"),
    ):
        require(old in text, name)
        yield name, text.replace(old, new, 1) + MAIN
    for name, body in (
        ("transparent-key", "using Extra = cx::rt::less<void>;"),
        ("transparent-default", "using Extra = cx::rt::equal_to<>;"),
        ("other-class-key", "using Extra = cx::rt::less<int>;"),
        ("other-forward", "namespace cx::rt {template<class T> class reference_wrapper;}"),
        ("repeat-key", "template<class T>using Extra = cx::rt::reference_wrapper<T>;"),
        ("repeat-const-key", "template<class T>using Extra = cx::rt::reference_wrapper<const T>;"),
        ("object-type", "using Extra = cx::rt::reference_wrapper<int>;"),
        ("compare-demand", "bool check(int n){return cx::rt::less<void>{}(n,n);}"),
        ("invoke-demand", "int apply(int n){return n;} int f(){return cx::rt::invoke(apply,42);}"),
        ("invoke-extra", "namespace cx::rt { int invoke(int); }"),
        ("take-address", "cx::rt::reference_wrapper<int> (*address)(int&) noexcept=&cx::rt::ref<int>;"),
        ("take-caddress", "cx::rt::reference_wrapper<const int> (*address)(const int&) noexcept=&cx::rt::cref<int>;"),
        ("getter-use", "int f(int n){return cx::rt::ref(n).get();}"),
        ("projection-use", "int f(int n){return cx::rt::cref(n);}"),
        ("conversion-use", "int f(int n){int& r=cx::rt::ref(n);return r;}"),
        ("other", "void unsafe(){throw 7;}"),
    ):
        yield name, CORE + body + "\n" + MAIN
    yield "unproved-completion", UTILITY + "namespace cx::rt {template<class T> class reference_wrapper{ T* p; };}\n" + MAIN
    for label, prefix in (("early", UTILITY + CORE), ("late", CORE + UTILITY)):
        yield label + "-reuse", prefix + "template<class T>using Extra=cx::rt::reference_wrapper<T>;\n" + MAIN
        yield label + "-extra", prefix + "namespace cx::rt { template<class T> class reference_wrapper; }\n" + MAIN


def run(check):
    for name, prefix in positives():
        if ALGORITHM in prefix:
            pair(check, name, prefix + MAIN, 0)
        else:
            verify(check, name, prefix + MAIN, [])
        for suffix in ("-ordinary", ""):
            base = check.work / (name + suffix)
            facts = base.with_suffix(".deps.json")
            header_identity(check, facts, "utility_core.hpp")
            if CORE in prefix:
                header_identity(check, facts, HEADER.name)
            if ALGORITHM not in prefix:
                obj = Elf(base.with_suffix(".obj").read_bytes())
                names = ["main", "_ZSt8in_place"] if UTILITY in prefix else ["main"]
                require(sorted(s["symbol"] for s in obj.syms if s["symbol"]) == sorted(names), name)
        proof = json.loads((check.work / (name + ".safety.jsonl")).read_text().splitlines()[-1])
        require(not proof["templateCallChecks"] and not proof["runtimeCallChecks"] and
                not proof["templateInstanceChecks"] and not proof["objectCallChecks"], name)
    for name, source in negatives():
        verify(check, name, source, None)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxc", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    run(check)
    print(f"Strict direct call declarations, {len(list(positives()))} pairs and {len(list(negatives()))} refusals")


if __name__ == "__main__":
    main()
