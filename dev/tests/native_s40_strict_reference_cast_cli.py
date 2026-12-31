#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check uninstantiated reference casts and refusals with the actual C++29 Native compiler."""
from pathlib import Path

from native_s40_check import require
from native_s40_strict_check import StrictCheck
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body


DETACH = """template<class U> constexpr remove_reference_t<U>&& detach(U&& x) noexcept {
    return static_cast<remove_reference_t<U>&&>(x);
}"""
RELAY = """template<class U> constexpr U&& relay(remove_reference_t<U>& x) noexcept {
    return static_cast<U&&>(x);
}"""
GUARDED = """template<class U> constexpr U&& relay(remove_reference_t<U>&& x) noexcept {
    static_assert(!is_lvalue_reference<U>::value);
    return static_cast<U&&>(x);
}"""
NEIGHBOR = """namespace nested {
template<class X> struct strip { using type = X; };
template<class X> struct strip<X&> { using type = X; };
template<class X> struct strip<X&&> { using type = X; };
template<class X> using remove_reference_t = typename strip<X>::type;
}
"""
REFUSED = "template declaration outside native basic concrete function proof"


def unit(body, header="type_traits_core"):
    return (f"#include <cx/{header}.hpp>\nnamespace cx::rt {{\n" + body +
            "\n}\nint main(){return 42;}\n")


def utility_header(check, remaining=()):
    # Verify one exact stage of the complete header, never a range of outcomes.
    header = check.headers / "cx/utility_core.hpp"
    obj, summary, rows = check.compile_source("sdk", "#include <cx/utility_core.hpp>\nint main(){return 42;}",
                                              REFUSED if remaining else None, required=(header,))
    require(all(Path(r["file"]).resolve() == header and r["message"] == REFUSED for r in rows)
            and [r["line"] for r in rows] == list(remaining), rows)
    if check.sysroot:
        require(summary["sdkHeaderInputs"] == 13, "incomplete installed header observation")
    return obj, summary


def main():
    parser = StrictCheck.parser(__doc__)
    stage = parser.add_mutually_exclusive_group()
    stage.add_argument("--before-swap", action="store_true", help="Verify the older SDK2 four-refusal gate")
    stage.add_argument("--before-default", action="store_true", help="Verify the older SDK3 two-refusal gate")
    stage.add_argument("--before-pair", action="store_true", help="Verify the SDK4/5 one-refusal gate")
    args = parser.parse_args()
    check = StrictCheck(__doc__, args)
    directory = check.work
    required = (check.headers / "cx/type_identity_patterns.hpp", check.headers / "cx/unary_type_predicates.hpp")

    def compile_source(name, text, refusal=None, prior=None):
        obj, summary, diagnostics = check.compile_source(name, text, refusal, prior, required=required)
        if refusal is not None:
            return diagnostics
        return obj, summary, Elf(obj.read_bytes())

    remaining = [68] if args.before_pair else []
    if args.before_swap or args.before_default:
        remaining = [29, 41, 61, 68] if args.before_swap else [61, 68]
    utility_header(check, remaining)

    _, control, before = compile_source("control", unit(""))
    obj, summary, after = compile_source("renamed", unit("\n".join((DETACH, RELAY, GUARDED))))
    require(summary["lookupIdentityChecks"] == control["lookupIdentityChecks"] + 3, "missing lookups")
    require(all(summary[k] == 1 for k in ("functions", "sourceFunctionsChecked", "runtimeFunctionChecks",
                                          "machineFunctions", "abiFunctions"))
            and all(summary[k] == 0 for k in ("templateInstanceChecks", "templateCallChecks",
                                              "referenceBindings")), "unexpected runtime admission")
    require([s["symbol"] for s in after.syms if s["symbol"]] == ["main"]
            and exact_body(before.function("main", 1), after.function("main", 1)), "extra emission")
    check.link_and_run("renamed", obj)

    # A different primary may still be instantiated by the original scalar proof.
    _, mixed, _ = compile_source("unrelated", unit(DETACH + """
template<class T> T other(T y){return y;}
int call(){return other(1);}"""))
    require(mixed["templateInstanceChecks"] == mixed["templateCallChecks"] == 1, "other primary")
    # The sibling transform is itself valid. Only the qualifier changes in the negative.
    compile_source("alias-control", unit(NEIGHBOR + DETACH))
    bad_patterns = {
        "declaration": DETACH.partition("{")[0] + ";",
        "extra": DETACH.replace("return ", "x=x; return "),
        "target": DETACH.replace("cast<remove_reference_t<U>", "cast<U"),
        "qualified-alias": NEIGHBOR + DETACH.replace("cast<remove_reference_t", "cast<nested::remove_reference_t"),
        "qualified-self": DETACH.replace("cast<remove_reference_t", "cast<::cx::rt::remove_reference_t"),
        "wrong-alias-argument": DETACH.replace("cast<remove_reference_t<U>", "cast<remove_reference_t<U&&>"),
        "operand": DETACH.replace("(x);", "(x+x);"),
        "identity": DETACH.replace("remove_reference_t", "type_identity_t"),
        "pointer": DETACH.replace("U&& x", "U* x"),
        "default": DETACH.replace("x) noexcept", "x = U{}) noexcept"),
        "requires": DETACH.replace("noexcept {", "noexcept requires (sizeof(U)==4) {"),
        "used": DETACH.replace("constexpr", "__attribute__((used)) constexpr"),
        "throwing": DETACH.replace("noexcept ", ""),
        "conditional": DETACH.replace("noexcept ", "noexcept(true) "),
        "immediate": DETACH.replace("constexpr", "consteval"),
        "missing-guard": GUARDED.replace("static_assert(!is_lvalue_reference<U>::value);", ""),
        "wrong-guard": GUARDED.replace("!is_lvalue_reference", "!is_rvalue_reference"),
        "other-guard": GUARDED.replace("!is_lvalue_reference<U>::value", "sizeof(U)>1"),
    }
    for name, body in bad_patterns.items():
        diagnostics = compile_source(name, unit(body), REFUSED)
        if name == "qualified-alias":
            require(len(diagnostics) == 1 and diagnostics[0]["line"] == 3 + NEIGHBOR.count("\n"),
                    "qualified alias control declaration failed")
    compile_source("default-type", unit(DETACH.replace("class U", "class U=int")),
                   "template parameter outside native basic type substitution")
    compile_source("late-partial", unit(DETACH + "\ntemplate<class U> struct remove_reference<U*> "
                   "{ using type = U; };", "type_identity_patterns"), "invalid declaration-only reference cast")
    uses = {
        "runtime": "int use(){return detach(42);}",
        "address": "int use(){auto fn=&detach<int>; return fn(42);}",
        "unevaluated": "int use(decltype(detach(42)));",
        "unevaluated-address": "int use(decltype(&detach<int>));",
        "default-use": "int use(int val=detach(42));",
        "enum-use": "enum Action : int { ok = 1 }; int use(decltype(detach(ok)));",
        "extern": "extern template int&& detach<int>(int&&) noexcept;",
        "specialization": "template<> constexpr int&& detach<int>(int&& x) noexcept "
                          "{return static_cast<int&&>(x);}",
        "specialized-declaration": "template<> constexpr int&& detach<int>(int&& x) noexcept;",
    }
    for name, use in uses.items():
        diagnostics = compile_source(name, unit(DETACH + "\n" + use),
                                     "specialization of a declaration-only reference cast")
        if name.startswith("unevaluated") or name in ("default-use", "enum-use"):
            require(len(diagnostics) == 1, f"{name} also rejected by an unrelated rule")
    for name, call in (("lvalue", "relay<int>(*static_cast<int*>(nullptr))"), ("rvalue", "relay<int>(42)")):
        diagnostics = compile_source(name, unit(RELAY + "\n" + GUARDED + f"\nint use(decltype({call}));"),
                                     "specialization of a declaration-only reference cast")
        require(len(diagnostics) == 1, f"{name} overload rejected by an unrelated rule")
    compile_source("explicit", unit(DETACH + "\ntemplate int&& detach<int>(int&&) noexcept;"),
                   "explicit instantiation of a declaration-only reference cast")
    prior = directory / "prior.cpp"
    prior.write_text("int prior(){return 42;}\n")
    diagnostics = compile_source("grouped", unit(DETACH, "type_identity_patterns"), REFUSED, prior)
    require(any(Path(r["file"]).resolve() == directory / "grouped.cpp" and r["line"] == 3
                and r["message"] == REFUSED for r in diagnostics), "grouped template was admitted")
    print("Native reference cast declarations passed, main only, exit 42, "
          f"{len(bad_patterns)+len(uses)+6} targeted refusals, remaining utility_core.hpp lines {remaining}")


if __name__ == "__main__":
    main()
