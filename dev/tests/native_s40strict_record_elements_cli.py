#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check dependent element projections and their uninstantiated record factory."""

from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf
from native_s40_strict_check import StrictCheck
from native_s40_strict_reference_cast_cli import REFUSED
from native_s40strict_record_forms_cli import CORE, MAIN, check_inert

# Use a different namespace and names from the SDK facade. The actual
# imported record, cv/ref transforms and helper overloads are required.
ELEMENTS = CORE + """#include <cstddef>
namespace cx::rt {
template<class E> class Borrow;
namespace projection {
template<class X> struct source { using item=X; };
template<class X> struct source<Borrow<X>> { using item=X&; };
template<class X> struct select : source<remove_cv_t<X>> {};
template<class X,std::size_t I> struct select<X[I]> { using item=X*; };
template<class X> struct select<X[]> { using item=X*; };
template<class F,class... A> struct select<F(A...)> { using item=F(*)(A...); };
template<class F,class... A> struct select<F(A...) noexcept> { using item=F(*)(A...) noexcept; };
template<class X> using result=typename select<remove_reference_t<X>>::item;
}
}
"""
FACTORY = ELEMENTS + """namespace app {
using cx::rt::forward;
using cx::rt::pair;
template<class L,class R>
constexpr auto create(L&& left,R&& right) {
    return pair<cx::rt::projection::result<L>,cx::rt::projection::result<R>>(
        app::forward<L>(left),app::forward<R>(right));
}
}
"""
INCOMPLETE = "incomplete declaration-only element transformation"
SPECIALIZED = "specialization outside declaration-only element transformation"
PARAMETER = "template parameter outside native basic type substitution"


def mutations():
    yield "borrow-value", "item=X&;", "item=X;", REFUSED
    yield "borrow-const", "item=X&;", "item=const X&;", REFUSED
    yield "cv-change", "source<remove_cv_t", "source<remove_reference_t", REFUSED
    yield "ref-change", "select<remove_reference_t", "select<remove_cv_t", REFUSED
    yield "private-base", " : source", " : private source", REFUSED
    yield "integer-extent", "std::size_t I", "unsigned I", PARAMETER
    yield "sized-ref", "select<X[I]> { using item=X*", "select<X[I]> { using item=X&", PARAMETER
    yield "unsized-const", "select<X[]> { using item=X*", "select<X[]> { using item=const X*", REFUSED
    yield "added-parameter", "item=F(*)(A...);", "item=F(*)(int,A...);", PARAMETER
    yield "named-pack", "item=F(*)(A...);", "item=F(*)(A... a);", PARAMETER
    yield "drop-noexcept", "item=F(*)(A...) noexcept", "item=F(*)(A...)", PARAMETER
    yield "add-noexcept", "item=F(*)(A...);", "item=F(*)(A...) noexcept;", PARAMETER
    yield "omission", "template<class X> struct select<X[]> { using item=X*; };", "", INCOMPLETE
    yield "result-type", "result<R>>", "result<L>>", REFUSED
    yield "raw-type", "cx::rt::projection::result<L>", "L", REFUSED
    yield "swapped-values", "forward<L>(left)", "forward<L>(right)", REFUSED
    yield "swapped-types", "forward<R>(right)", "forward<L>(right)", REFUSED
    yield "unqualified", "app::forward<R>", "forward<R>", REFUSED
    yield "rvalue", "R&& right", "R& right", REFUSED
    yield "value", "L&& left", "L left", REFUSED
    yield "not-constant", "constexpr auto", "auto", INCOMPLETE
    yield "defaults", "class R>", "class R=int>", PARAMETER
    yield "body", "return pair<", "int state=0; return pair<", REFUSED
    yield "braces", ">(\n        app", ">{\n        app", REFUSED


def demands():
    yield "wrapper-use", "int take(cx::rt::Borrow<int>*);", SPECIALIZED
    yield "source-use", "int take(cx::rt::projection::source<int>*);", SPECIALIZED
    yield "sized-use", "int take(cx::rt::projection::select<int[3]>*);", SPECIALIZED
    yield "alias-use", "using X=cx::rt::projection::result<int>;", INCOMPLETE
    yield "canonical-wrapper", "template<class X> int take(cx::rt::Borrow<X>*);", SPECIALIZED
    yield "canonical-result", "template<class X> int take(cx::rt::projection::result<X>*);", INCOMPLETE
    yield "factory-deduced", "int run(){return app::create(20,22).first;}", INCOMPLETE


def reject(check, name, source, reason):
    # Distinguish the declaration-only refusal from invalid C++ input.
    path = check.work / f"{name}.cpp"
    path.write_text(source + MAIN + "\n")
    obj = check.work / f"{name}.ordinary.o"
    check.run(f"{name}-ordinary", [*check.base, "-c", path, "-o", obj], 0)
    require(obj.stat().st_size > 0, name)
    check.compile_source(name, path, reason)


def main():
    check = StrictCheck(__doc__)
    if check.sysroot is None:
        check.base += ["-I", ROOT / "sdk/native-minimal/freestanding-headers/include"]
    header = check.headers / "cx/utility_core.hpp"
    control, _, _ = check.compile_source("control", MAIN)
    machine = Elf(control.read_bytes()).function("main", 1)
    check_inert(check, "elements", ELEMENTS + MAIN, machine, [header])
    check_inert(check, "factory", FACTORY + MAIN, machine, [header])
    for name, old, new, reason in mutations():
        require(FACTORY.count(old) == 1, name)
        edited = FACTORY.replace(old, new)
        if name == "braces":
            edited = edited.replace("right));", "right)};")
        reject(check, name, edited, reason)
    for name, use, reason in demands():
        reject(check, name, FACTORY + use, reason)
    print("Strict record elements and factory checked with", len(list(mutations())) + len(list(demands())), "refusals")


if __name__ == "__main__":
    main()
