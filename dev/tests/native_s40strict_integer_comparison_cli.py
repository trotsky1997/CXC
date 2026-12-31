#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Verify the public utility header and dormant constrained integer comparisons."""

from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import MAIN, check_tagged, physical_elf

SOURCE = """#include <limits>
#include <type_traits>
namespace std {
namespace domain {
template<class T> concept number=is_integral_v<T> &&
    !is_same_v<remove_cv_t<T>,bool> && !is_same_v<remove_cv_t<T>,char> &&
    !is_same_v<remove_cv_t<T>,wchar_t> && !is_same_v<remove_cv_t<T>,char8_t> &&
    !is_same_v<remove_cv_t<T>,char16_t> && !is_same_v<remove_cv_t<T>,char32_t>;
}
template<domain::number T,domain::number U>
constexpr bool order_less(T a,U b) noexcept {
    if constexpr(is_signed_v<T> == is_signed_v<U>) return a<b;
    else if constexpr(is_signed_v<T>) return a<0 || static_cast<make_unsigned_t<T>>(a)<b;
    else return b>=0 && a<static_cast<make_unsigned_t<U>>(b);
}
template<domain::number T,domain::number U>
constexpr bool order_greater(T a,U b) noexcept { return std::order_less(b,a); }
template<domain::number T,domain::number U>
constexpr bool order_less_equal(T a,U b) noexcept { return !std::order_less(b,a); }
template<domain::number T,domain::number U>
constexpr bool order_greater_equal(T a,U b) noexcept { return !std::order_less(a,b); }
template<domain::number T,domain::number U>
constexpr bool order_equal(T a,U b) noexcept { return !std::order_less(a,b) && !std::order_less(b,a); }
template<domain::number T,domain::number U>
constexpr bool order_not_equal(T a,U b) noexcept { return !std::order_equal(a,b); }
template<domain::number R,domain::number T>
constexpr bool fits(T value) noexcept {
    using limits=numeric_limits<remove_cv_t<R>>;
    return !std::order_less(value,limits::min()) && !std::order_greater(value,limits::max());
}
}
"""


def mutations():
    yield "different-domain", "number=is_integral_v", "number=is_signed_v"
    yield "signed-char", "<T>,char>", "<T>,signed char>"
    yield "omitted-exclusion", "<T>,bool>", "<T>,char>"
    yield "cv-erasure", "<T>,char16_t>", "<T>,char16_t const>"
    yield "alternative-transform", "remove_cv_t<T>,char32_t", "remove_reference_t<T>,char32_t"
    yield "unconstrained", "domain::number T,domain::number U>\nconstexpr bool order_less(", "class T,class U>\nconstexpr bool order_less("
    yield "default", "domain::number R,", "domain::number R=int,"
    yield "throws", "order_less(T a,U b) noexcept", "order_less(T a,U b)"
    yield "reversed", "return a<b;", "return b<a;"
    yield "dynamic", "if constexpr(is_signed_v<T> ==", "if(is_signed_v<T> =="
    yield "sign-comparison", "== is_signed_v<U>", "!= is_signed_v<U>"
    yield "wrong-guard", "is_signed_v<T>) return", "is_signed_v<U>) return"
    yield "wrong-bound", "a<0", "a<=0"
    yield "skip-sign", "b>=0 &&", "b>=0 ||"
    yield "convert-wrong", "make_unsigned_t<U>", "make_unsigned_t<T>"
    yield "convert-operand", ">>(a)<b", ">>(b)<b"
    yield "effect", "return a<b;", "return ++a<b;"
    yield "order", "return std::order_less(b,a);", "return std::order_less(a,b);"
    yield "wrong-predicate", "return !std::order_equal", "return !std::order_greater"
    yield "unqualified", "return !std::order_less(b,a);", "return !order_less(b,a);"
    yield "second-operand", "&& !std::order_less(b,a);", "&& !std::order_less(a,b);"
    yield "limit-type", "remove_cv_t<R>", "remove_cv_t<T>"
    yield "negation", "&& !std::order_greater(value", "&& std::order_greater(value"
    yield "limit-reversal", "limits::min()", "limits::max()"
    yield "limit-identity", "limits::max()", "limits::lowest()"
    yield "missing", SOURCE[SOURCE.index("template<domain::number R"):-2], ""


def demands():
    yield "signed-hit", "template<class X> concept Seen=std::is_signed_v<X>;"
    yield "saturated", "".join(f"template<class X> concept Seen{i}=std::is_signed_v<X>;\n" for i in range(8))
    yield "second-hit", "template<class X,class Y> concept Seen=std::is_signed_v<Y>;"
    yield "integral-hit", "template<class X> concept Seen=std::is_integral_v<X>;"
    yield "equal-hit", "template<class X> concept Seen=std::is_same_v<std::remove_cv_t<X>,bool>;"
    yield "concrete", "static_assert(std::is_signed_v<int>);"
    yield "evaluate", "static_assert(std::domain::number<int>);"
    yield "unevaluated", "int test(decltype(std::order_less(1,2u)));"
    yield "explicit", "template bool std::order_less<int,unsigned>(int,unsigned) noexcept;"
    yield "address", "int test(decltype(&std::order_less<int,unsigned>));"
    yield "range", "bool test(){return std::fits<int>(1u);}"
    yield "runtime", "bool test(){return std::order_greater(2u,-1);}"
    yield "limit-hit", "template<class X> int test(std::numeric_limits<std::remove_cv_t<X>>*);"
    yield "alias-hit", "template<class X> int test(std::make_unsigned_t<X>*);"
    yield "second-form", "template<class X,class Y> int test(std::make_unsigned<Y>*);"


def main():
    check = StrictCheck(__doc__)
    headers = check.headers
    if check.sysroot is None:
        headers = ROOT / "sdk/native-minimal/freestanding-headers/include"
        check.base += ["-ffreestanding", "-I", headers]
    control, _, _ = check.compile_source("control", MAIN)
    machine = Elf(control.read_bytes()).function("main", 1)
    proof = [headers / name for name in ("utility", "limits", "type_traits")]
    proof.extend(check.headers / "cx" / name for name in ("utility_core.hpp", "native_numeric_limits.hpp"))
    check_tagged(check, "utility", "#include <utility>" + MAIN, "_ZSt8in_place", machine, proof)
    obj, summary, _ = check.compile_source("renamed", SOURCE + MAIN, required=proof[1:3])
    elf = Elf(obj.read_bytes())
    require(physical_elf(obj, summary) and summary["numericTraitClasses"] == 15
            and summary["functions"] == summary["machineFunctions"] == 1
            and summary["templateInstanceChecks"] == summary["templateCallChecks"] == 0
            and [s["symbol"] for s in elf.syms if s["symbol"]] == ["main"]
            and exact_body(machine, elf.function("main", 1)), "renamed declaration-only comparison")
    check.link_and_run("renamed", obj)
    seen = 0
    for label, old, new in mutations():
        require(SOURCE.count(old) == 1 and old != new, label)
        source = check.work / f"{label}.cpp"
        source.write_text(SOURCE.replace(old, new) + MAIN)
        check.run(label + "-ordinary", [*check.base, "-c", source, "-o", check.work / f"{label}.ordinary.o"], 0)
        expected = ("template parameter" if label == "default" else
                    "incomplete declaration-only integer comparison" if label == "missing" else
                    "template declaration outside")
        check.compile_source(label, source, expected)
        seen += 1
    for label, use in demands():
        expected = ("template declaration outside" if label in ("limit-hit", "alias-hit", "second-form")
                    else "specialization")
        check.compile_source(label, SOURCE + use + MAIN, expected)
        seen += 1
    print("Strict public utility and integer comparisons checked with", seen, "refusals")


if __name__ == "__main__":
    main()
