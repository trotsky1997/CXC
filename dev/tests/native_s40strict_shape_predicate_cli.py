#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise dependent builtin predicates without authorizing concrete calls or storage."""

import argparse
import hashlib
import json
from pathlib import Path

from native_s40_check import ROOT, NativeCheck, require


PROBES = """#include <cx/type_traits_core.hpp>
namespace model {
using cx::rt::bool_constant;
template<class Subject> struct matches : bool_constant<__is_integral(Subject)> {};
template<class U> struct regular : bool_constant<__is_trivial(U)> {};
template<class T> struct aggregate : bool_constant<__is_aggregate(T)> {};
template<class T> struct simple_end : bool_constant<__is_trivially_destructible(T)> {};
template<class T> struct safe_end : bool_constant<__is_nothrow_destructible(T)> {};
template<class V> inline constexpr bool clean=simple_end<V>::value;
template<class A,class B> struct assign : bool_constant<__is_assignable(A,B)> {};
template<class A,class B> struct promote : bool_constant<__is_convertible(A,B)> {};
template<class Base,class Child> struct derives : bool_constant<__is_base_of(Base,Child)> {};
template<class R,class... Args> struct make : bool_constant<__is_constructible(R,Args...)> {};
template<class T,class... Us> struct safe : bool_constant<__is_nothrow_constructible(T,Us...)> {};
template<class T> struct movable : bool_constant<__is_nothrow_constructible(T,__add_rvalue_reference(T))> {};
template<class T> struct inplace : bool_constant<__is_nothrow_assignable(__add_lvalue_reference(T),__add_rvalue_reference(T))> {};
template<class X> struct copy : make<X,__add_lvalue_reference(const X)> {};
template<class Y> struct transfer : make<Y,__add_rvalue_reference(Y)> {};
template<class Z> struct empty : make<Z> {};
template<class V> struct move_assign : assign<__add_lvalue_reference(V),__add_rvalue_reference(V)> {};
template<class W> struct copy_assign : assign<__add_lvalue_reference(W),__add_lvalue_reference(const W)> {};
template<class U> inline constexpr bool accepts=matches<U>::value;
template<class T,class V> inline constexpr bool allowed=promote<T,V>::value;
template<class U,class... P> inline constexpr bool build=make<U,P...>::value;
template<class V> inline constexpr bool duplicate=copy<V>::value;
}
"""
MAIN = "int main(){return 42;}\n"
PUBLIC = """#include <type_traits>
static_assert(std::is_integral_v<int>);
static_assert(!std::is_integral_v<float>);
static_assert(std::is_constructible_v<int,int>);
static_assert(std::is_move_constructible_v<int>);
static_assert(std::is_convertible_v<int,short>);
int main(){return 42;}
"""


def refusals():
    for label, old, new in (
        ("fixed-argument", "__is_integral(Subject)", "__is_integral(int)"),
        ("reference", "__is_integral(Subject)", "__is_integral(Subject&)"),
        ("wrong-position", "__is_assignable(A,B)", "__is_assignable(B,A)"),
        ("ignored-second", "__is_assignable(A,B)", "__is_assignable(A,A)"),
        ("storage", "__is_integral(Subject)> {};", "__is_integral(Subject)> { int data; };"),
        ("wrong-base-access", "matches : bool_constant", "matches : private bool_constant"),
        ("unused-pack", "__is_constructible(R,Args...)", "__is_constructible(R)"),
        ("wrong-pack", "__is_constructible(R,Args...)", "__is_constructible(R,R,Args...)"),
        ("delegated-constant", "make<Z>", "make<int>"),
        ("delegated-reference", "make<Y,__add_rvalue_reference(Y)>", "make<Y,__add_rvalue_reference(int)>"),
        ("nonconst-source", "make<X,__add_lvalue_reference(const X)>", "make<X,__add_lvalue_reference(X)>"),
        ("wrong-forward", "promote<T,V>::value", "promote<V,T>::value"),
        ("dropped-pack", "make<U,P...>::value", "make<U>::value"),
        ("inverted", "accepts=matches<U>", "accepts=!matches<U>"),
        ("mutable-forward", "inline constexpr bool accepts", "inline bool accepts"),
        ("unproved-layout", "__is_trivial(U)", "__is_trivial(U&)"),
    ):
        require(PROBES.count(old) == 1, label)
        yield label, PROBES.replace(old, new) + MAIN
    yield "instantiate", PROBES + "template struct model::matches<int>;\n" + MAIN
    yield "read-value", PROBES + "int main(){return model::accepts<int>?42:0;}\n"
    yield "address", PROBES + "int main(){const bool* p=&model::accepts<int>;return *p?42:0;}\n"
    yield "concrete-alias", PROBES + "using Inst=model::matches<int>;\n" + MAIN


def strict(check, name, text, reject=False):
    source = check.work / (name + ".cpp")
    source.write_text(text)
    if reject:
        check.compile_source(source, name + "-ordinary", course_object=True)
    obj = source.with_suffix(".obj")
    proof = source.with_suffix(".safety.jsonl")
    dep = source.with_suffix(".deps.json")
    check.run(name, [*check.base, "--strict", f"--safety-report={proof}", f"--dependency-facts={dep}",
                     "-c", source, "-o", obj], expected=int(reject))
    rows = [json.loads(line) for line in proof.read_text().splitlines()]
    summary, = (row for row in rows if row["kind"] == "summary")
    if reject:
        reasons = [r["message"] for r in rows if r.get("code") == "CXN0001" and r.get("unsupported")]
        require(not obj.exists() and not summary["accepted"] and reasons, (name, rows))
        if name in {"instantiate", "read-value", "address", "concrete-alias"}:
            require(any("predicate" in text for text in reasons), (name, reasons))
        return
    require(summary["accepted"] and summary["objectBytes"] == obj.stat().st_size and
            all(summary["validated" + phase] for phase in ("LowIR", "ABI", "Machine", "Object")), summary)
    require(all(summary[key] == 1 for key in ("sourceFunctionsChecked", "functions", "machineFunctions",
            "abiFunctions", "trivialCopyPatternChecks")) and summary["lookupIdentityChecks"] >= 22 and
            not summary["trivialCopyConcreteChecks"] and not summary["trivialCopyForwardValueChecks"], summary)
    facts = json.loads(dep.read_text())
    require(facts["accepted"] and facts["complete"] and facts["safety"] == "strict" and
            facts["source"] == str(source) and facts["object"] == str(obj), facts)
    for header in ("type_traits_core.hpp", "value_identity_patterns.hpp", "trivial_copy_patterns.hpp"):
        item, = (row for row in facts["inputs"] if Path(row["path"]).name == header)
        path = Path(item["path"]).resolve(strict=True)
        original = ROOT / "sdk/runtime/include/cx" / header
        require(path.is_relative_to(check.sysroot) and
                hashlib.sha256(path.read_bytes()).hexdigest() == item["sha256"] ==
                hashlib.sha256(original.read_bytes()).hexdigest(), item)
    check.link_and_run(name, [obj])


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--cxc", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    strict(check, "shape", PROBES + MAIN)
    sample = check.work / "public.cpp"
    sample.write_text(PUBLIC)
    public = check.compile_source(sample, course_object=True)
    check.link_and_run("public-ordinary", [public])
    for name, text in refusals():
        strict(check, name, text, True)
    print("Dependent type predicate declarations and ordinary controls PASS")


if __name__ == "__main__":
    main()
