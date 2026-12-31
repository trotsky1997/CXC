#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Verify the uninstantiated two-field record and its constructor boundaries."""
from pathlib import Path

from native_s40_check import require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40_strict_default_probe_cli import BOTH
from native_s40_strict_reference_cast_cli import GUARDED, REFUSED, RELAY, unit, utility_header


PRELUDE = f"{RELAY}\n{GUARDED}\nnamespace property {{\n{BOTH}\n}}\n"
RECORD = """template<class L, class R> struct Values {
    using Left = L;
    using Right = R;
    L left;
    R right;
    constexpr explicit(!property::observed<L> || !property::observed<R>) Values()
        requires (__is_constructible(L) && __is_constructible(R))
        :left(), right() {}
    template<class A=L, class B=R>
    constexpr explicit(!__is_convertible(A,L) || !__is_convertible(B,R))
    Values(A&& a, B&& b)
        requires (__is_constructible(L,A) && __is_constructible(R,B) &&
                  !__reference_constructs_from_temporary(L,A&&) &&
                  !__reference_constructs_from_temporary(R,B&&))
        :left(cx::rt::relay<A>(a)), right(cx::rt::relay<B>(b)) {}
};"""
COMPARISONS = """
    constexpr bool operator==(const Values& rhs) const {
        if (left == rhs.left) return static_cast<bool>(right == rhs.right);
        return false;
    }
    constexpr bool operator<(const Values& rhs) const {
        if (left < rhs.left) return true;
        if (rhs.left < left) return false;
        return static_cast<bool>(right < rhs.right);
    }
"""
COMPARED = RECORD[:-2] + COMPARISONS + "};"
SELECTED = "specialization of a declaration-only class template"


def main():
    check = StrictCheck(__doc__)
    obj, summary = utility_header(check)
    required = (check.headers / "cx/type_traits_core.hpp",)
    control, before, _ = check.compile_source("control", unit(PRELUDE), required=required)
    machine = Elf(control.read_bytes()).function("main", 1)

    def inspect(name, path, report, lookups):
        actual = Elf(path.read_bytes())
        require(report["lookupIdentityChecks"] == lookups
                and all(report[k] == 1 for k in ("functions", "sourceFunctionsChecked", "runtimeFunctionChecks",
                                                "machineFunctions", "abiFunctions"))
                and all(report[k] == 0 for k in ("templateInstanceChecks", "templateCallChecks",
                                                "referenceBindings", "runtimeCallChecks", "constantValueChecks"))
                and [s["symbol"] for s in actual.syms if s["symbol"]] == ["main"]
                and exact_body(machine, actual.function("main", 1)), name)

    inspect("sdk", obj, summary, 13)
    check.link_and_run("sdk", obj)
    for name, body, count in (
            ("renamed", RECORD, 1), ("with-comparisons", COMPARED, 1),
            ("multiple", RECORD + COMPARED.replace("Values", "Other"), 2)):
        obj, summary, _ = check.compile_source(name, unit(PRELUDE + body), required=required)
        inspect(name, obj, summary, before["lookupIdentityChecks"] + count)
    _, stats, _ = check.compile_source("unrelated", unit(PRELUDE + RECORD + """
template<class T> T echo(T x){return x;}
int caller(){return echo(42);}"""), required=required)
    require(stats["templateInstanceChecks"] == stats["templateCallChecks"] == 1, "other primary")

    changes = {
        "class-key": ("struct Values", "class Values"),
        "final": ("struct Values", "struct Values final"),
        "class-align": ("struct Values", "struct alignas(16) Values"),
        "alias": ("using Left = L", "using Left = R"),
        "alias-ref": ("using Right = R", "using Right = R&"),
        "alias-part": ("using Right = R;", "using Right = R; using Third = L;"),
        "wrong-field": ("R right", "L right"),
        "ref-field": ("L left", "L& left"),
        "mutable-field": ("L left", "mutable L left"),
        "static-field": ("R right", "static R right"),
        "initialized": ("L left;", "L left{};"),
        "field-attribute": ("R right", "alignas(16) R right"),
        "field-extra": ("R right;", "R right; int extra;"),
        "const-default": ("class A=L", "class A=const L"),
        "wrong-default": ("class A=L", "class A=R"),
        "no-default": ("class A=L", "class A"),
        "ctor-parameter": ("A&& a", "A& a"),
        "ctor-extra": ("B&& b)", "B&& b, int extra=42)"),
        "ctor-default": ("B&& b)", "B&& b=B{})"),
        "ctor-noexcept": ("Values()", "Values() noexcept"),
        "ctor-constraint": ("template<class A=L, class B=R>", "template<class A=L, class B=R> requires true"),
        "ctor-attribute": ("Values()", "Values() __attribute__((used))"),
        "ctor-body": ("right() {}", "right() {return;}"),
        "ctor-statement": ("(b)) {}", "(b)) {a=b;}"),
        "no-explicit": ("explicit(!property::observed<L> || !property::observed<R>) ", ""),
        "probe-id": ("property::observed<L>", "property::observed<R>"),
        "probe-cv": ("property::observed<R>", "property::observed<const R>"),
        "probe-or": ("|| !property", "&& !property"),
        "probe-sign": ("!property::observed<L>", "property::observed<L>"),
        "default-trait": ("__is_constructible(R)", "__is_constructible(L)"),
        "default-or": ("&& __is_constructible(R)", "|| __is_constructible(R)"),
        "default-init": ("left(), right()", "left(), right(0)"),
        "default-reverse": ("left(), right()", "right(), left()"),
        "default-braces": ("left(), right()", "left{}, right{}"),
        "conversion": ("__is_convertible(A,L)", "__is_convertible(L,A)"),
        "conversion-sign": ("!__is_convertible(B,R)", "__is_convertible(B,R)"),
        "conversion-or": ("|| !__is_convertible", "&& !__is_convertible"),
        "construction": ("__is_constructible(R,B)", "__is_constructible(L,B)"),
        "temporary": ("R,B&&", "R,B&"),
        "temporary-sign": ("!__reference_constructs", "__reference_constructs"),
        "temporary-target": ("L,A&&", "R,A&&"),
        "no-lifetime": (" &&\n                  !__reference_constructs_from_temporary(R,B&&)", ""),
        "wrong-helper-type": ("relay<A>(a)", "relay<B>(a)"),
        "wrong-helper-arg": ("relay<A>(a)", "relay<A>(b)"),
        "unqualified": ("cx::rt::relay", "relay"),
        "global": ("cx::rt::relay", "::cx::rt::relay"),
        "extra-expression": ("relay<A>(a)", "relay<A>(a+a)"),
        "no-forward": ("cx::rt::relay<A>(a)", "a"),
        "extra-member": ("R right;", "R right; ~Values() {}"),
    }
    for name, (old, new) in changes.items():
        require(old in RECORD, name)
        _, _, rows = check.compile_source(name, unit(PRELUDE + RECORD.replace(old, new)), REFUSED)
        require(any(r["line"] == PRELUDE.count("\n") + 3 and r["message"] == REFUSED for r in rows), name)

    comparisons = {
        "comparison-arg": ("const Values& rhs", "Values& rhs"),
        "comparison-result": ("bool operator<", "int operator<"),
        "comparison-qualifier": ("rhs) const", "rhs)"),
        "comparison-shadow": ("rhs", "left"),
        "comparison-noexcept": ("rhs) const", "rhs) const noexcept"),
        "comparison-overload": ("operator<", "operator>"),
        "comparison-constant": ("left == rhs.left", "true"),
        "comparison-identity": ("left == rhs.left", "left == left"),
        "comparison-side": ("right == rhs.right", "right == rhs.left"),
        "comparison-equal": ("right == rhs.right", "right != rhs.right"),
        "comparison-else": ("return false;", "return true;"),
        "comparison-reversed": ("rhs.left < left", "left < rhs.left"),
        "comparison-less": ("left < rhs.left", "left <= rhs.left"),
        "comparison-final": ("right < rhs.right", "rhs.right < right"),
        "comparison-extra": ("return true;", "return true; return false;"),
        "comparison-missing": ("if (rhs.left < left) return false;", ""),
        "comparison-result-cast": ("static_cast<bool>", "static_cast<int>"),
    }
    for name, (old, new) in comparisons.items():
        require(old in COMPARISONS, name)
        _, _, rows = check.compile_source(name, unit(PRELUDE + COMPARED.replace(old, new)), REFUSED)
        require(len(rows) == 1 and rows[0]["line"] == PRELUDE.count("\n") + 3, name)

    lookup = {
        "missing-overload": PRELUDE.replace(GUARDED, "") + RECORD,
        "extra-overload": PRELUDE + "template<class T> T relay(T*);\n" + RECORD,
        "sibling": PRELUDE + "namespace other {\n" + BOTH + "\n}\n"
                   + RECORD.replace("property::observed<R>", "other::observed<R>"),
        "different-forward": PRELUDE + (RELAY + GUARDED).replace("relay", "pass")
                             + RECORD.replace("relay<B>", "pass<B>"),
    }
    for name, body in lookup.items():
        _, _, rows = check.compile_source(name, unit(body), REFUSED)
        require(len(rows) == 1 and rows[0]["message"] == REFUSED, name)

    uses = {
        "pointer": "int marker(cx::rt::pair<int,int>*);",
        "reference": "int marker(const cx::rt::pair<int,int>&);",
        "size": "int marker(decltype(sizeof(cx::rt::pair<int,int>)));",
        "type": "int marker(decltype(cx::rt::pair<int,int>::first));",
        "address": "int marker(decltype(&cx::rt::pair<int,int>::first));",
        "dependent": "template<class T> int marker(cx::rt::pair<T,T>*);",
        "alias-use": "using P=cx::rt::pair<int,int>;",
        "default-use": "int call(){cx::rt::pair<int,int> p={};return p.first;}",
        "converting-use": "int call(){cx::rt::pair<int,int> p(2,4);return p.first;}",
        "compare-use": "int call(){cx::rt::pair<int,int> a{},b{};return a<b;}",
        "extern": "extern template struct cx::rt::pair<int,int>;",
        "full": "template<> struct cx::rt::pair<int,int>{};",
        "explicit": "template struct cx::rt::pair<int,int>;",
        "partial": "template<class T> struct cx::rt::pair<int,T>{};",
    }
    header = "#include <cx/utility_core.hpp>\n"
    for name, body in uses.items():
        message = {"explicit": "explicit instantiation of a declaration-only class template",
                   "partial": REFUSED}.get(name, SELECTED)
        _, _, rows = check.compile_source(name, header + body + "\nint main(){return 42;}", message)
        if name in ("pointer", "reference", "size", "type", "address", "dependent"):
            require(len(rows) == 1 and rows[0]["line"] == 73, f"{name} unrelated refusal")
    prior = check.work / "prior.cpp"
    prior.write_text("int prior(){return 42;}\n")
    _, _, rows = check.compile_source("grouped", unit(PRELUDE + RECORD), REFUSED, prior)
    require(any(Path(r["file"]).resolve() == check.work / "grouped.cpp"
                and r["line"] == PRELUDE.count("\n") + 3 and r["message"] == REFUSED for r in rows),
            "grouped record admitted")
    print(f"Strict utility header returned 42, {len(changes)+len(comparisons)+len(lookup)+len(uses)+1} targeted refusals")


if __name__ == "__main__":
    main()
