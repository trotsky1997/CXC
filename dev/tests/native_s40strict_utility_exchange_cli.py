#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Verify the checked declaration-only const-view, replacement and swap forms."""
from native_s40_check import require
from native_s40_current_posttoken_weak_exact_roles import Elf
from native_s40_strict_check import StrictCheck
from native_s40strict_record_forms_cli import CORE, MAIN, check_inert

VIEW = """template<class X> constexpr const X& inspect(X& value) noexcept {return value;}
template<class X> void inspect(const X&&)=delete;
"""
CHANGE = """template<class T,class U=T>
constexpr T change(T& now,U&& next)
    noexcept(__is_nothrow_constructible(T,T&&) && __is_nothrow_assignable(T&,U&&)) {
    T was=app::move(now);
    now=app::forward<U>(next);
    return was;
}
"""
POINTER = """template<class T>
constexpr void pointers(T*& a,T*& b) noexcept {
    T* save=a;
    a=b;
    b=save;
}
"""
MOVING = """template<class T>
constexpr void transfer(T& l,T& r) noexcept
    requires ((__is_integral(T)||__is_class(T)) && cx::rt::is_same<T,cx::rt::remove_cv_t<T>>::value &&
              __is_nothrow_constructible(T,T&&) && __is_nothrow_assignable(T&,T&&) &&
              __is_nothrow_destructible(T)) {
    T saved(app::move(l));
    l=app::move(r);
    r=app::move(saved);
}
"""
SOURCE = CORE + "namespace app {using cx::rt::move;using cx::rt::forward;\n" + VIEW + CHANGE + POINTER + MOVING + "}\n"


def mutations():
    yield "mutable", "constexpr const X&", "constexpr X&"
    yield "by-value", "inspect(X& value)", "inspect(X value)"
    yield "rvalue", "inspect(X& value)", "inspect(X&& value)"
    yield "view-side-effect", "return value;", "++value;return value;"
    yield "delete-lvalue", "inspect(const X&&)", "inspect(const X&)"
    yield "wrong-deleted-name", "void inspect", "void other"
    yield "no-deletion", VIEW.splitlines()[1], ""
    yield "declare", "=delete;", ";"
    yield "default", "class U=T", "class U=int"
    yield "missing-default", "class U=T", "class U"
    yield "assignment-guard", "assignable(T&,U&&)", "assignable(T&,T&&)"
    yield "construction-guard", "constructible(T,T&&) && __is_nothrow_assignable(T&,U", "constructible(T,U&&) && __is_nothrow_assignable(T&,U"
    yield "no-qualification", "app::move(now)", "move(now)"
    yield "return-input", "return was;", "return now;"
    yield "move-replacement", "app::forward<U>(next)", "app::move(next)"
    yield "write-wrong-target", "now=app::", "was=app::"
    yield "read-wrong-value", "app::move(now)", "app::move(next)"
    yield "non-temporary", "T was=", "T& was="
    yield "pointer-value", "T*& b", "T* b"
    yield "pointer-cv", "T* save", "const T* save"
    yield "pointer-duplicate", "a=b;", "a=a;"
    yield "pointer-write", "b=save;", "a=save;"
    yield "guard", "__is_integral(T)||", "__is_enum(T)||"
    yield "cv-transform", "remove_cv_t", "remove_reference_t"
    yield "destructor", "__is_nothrow_destructible(T)", "__is_trivially_destructible(T)"
    yield "move-argument", "move(saved)", "move(r)"
    yield "copy", "app::move(l)", "l"
    yield "move-local", "T saved(", "T saved = ("


def demands():
    yield "view-demand", "int read(){int v=42;return app::inspect(v);}"
    yield "view-unevaluated", "int take(decltype(app::inspect(*static_cast<int*>(nullptr))));"
    yield "view-address", "using F=const int& (*)(int&) noexcept; F use(){return &app::inspect<int>;}"
    yield "pointer-demand", "void invoke(int*& x,int*& y){app::pointers(x,y);}"
    yield "pointer-explicit", "template void app::pointers<int>(int*&,int*&) noexcept;"
    yield "move-demand", "void invoke(int& x,int& y){app::transfer(x,y);}"
    yield "default-use", "int use(){int x=1;return app::change(x,2);}"


def main():
    check = StrictCheck(__doc__)
    control, _, _ = check.compile_source("control", MAIN)
    machine = Elf(control.read_bytes()).function("main", 1)
    check_inert(check, "forms", SOURCE + MAIN, machine, [check.headers / "cx/utility_core.hpp"])
    seen = 0
    for label, old, new in mutations():
        require(SOURCE.count(old) == 1, label)
        source = check.work / f"{label}.cpp"
        source.write_text(SOURCE.replace(old, new) + MAIN)
        check.run(label + "-ordinary", [*check.base, "-c", source, "-o", check.work / f"{label}.ordinary.o"], 0)
        expected = ("missing matching deleted rvalue" if label in ("no-deletion", "declare")
                    else "template parameter" if old in CHANGE and label != "missing-default"
                    else "template declaration")
        check.compile_source(label, source, expected)
        seen += 1
    for label, use in demands():
        check.compile_source(label, SOURCE + use + MAIN, "declaration-only")
        seen += 1
    print("Strict reference view and exchange templates checked with", seen, "refusals")


if __name__ == "__main__":
    main()
