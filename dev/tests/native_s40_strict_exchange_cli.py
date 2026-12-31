#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Native C++29 exchange declarations, exact refusal boundaries and ordinary SDK behavior."""
import json
from pathlib import Path

from native_s40_check import require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40_strict_reference_cast_cli import DETACH, REFUSED, unit


ENUM = """template<class U> constexpr void exchange(U& x,U& y) noexcept
    requires (__is_enum(U) && is_same<U,remove_cv_t<U>>::value) {
    U old=x;
    x=y;
    y=old;
}"""
TERMS = (
    "__is_union(U)", "is_same<U,remove_cv_t<U>>::value", "sizeof(U)==8", "alignof(U)==8",
    "__is_trivially_copyable(U)", "__is_trivially_constructible(U,U&&)",
    "__is_trivially_assignable(U&,U&&)", "__is_trivially_destructible(U)",
    "__is_nothrow_constructible(U,U&&)", "__is_nothrow_assignable(U&,U&&)",
)


def moving(terms=TERMS):
    return """template<class U> constexpr void exchange(U& x,U& y) noexcept
    requires (""" + " && ".join(terms) + """) {
    U old=cx::rt::detach(x);
    x=cx::rt::detach(y);
    y=cx::rt::detach(old);
}"""


def ordinary(check):
    src = check.work / "ordinary.cpp"
    src.write_text("""#include <cx/utility_core.hpp>
enum Mode : int { A=2, B=4 };
union Word { unsigned long long value; };
int main() {
    Mode a=A,b=B;
    cx::rt::swap(a,b);
    if(a!=B||b!=A)return 1;
    Word c{8},d{16};
    cx::rt::swap(c,d);
    if(c.value!=16||d.value!=8)return 2;
    return 42;
}
""")
    obj = check.work / "ordinary.o"
    facts = check.work / "ordinary.deps.json"
    check.run("ordinary", [*check.base, f"--dependency-facts={facts}", "-c", src, "-o", obj], 0)
    deps = json.loads(facts.read_text())
    paths = {Path(i["path"]).resolve() for i in deps["inputs"]}
    require(deps["accepted"] and deps["complete"] and deps["safety"] == "ordinary-native"
            and deps["objectBytes"] == obj.stat().st_size and deps["source"] == str(src)
            and check.headers / "cx/utility_core.hpp" in paths, "ordinary SDK exchange")
    if check.sysroot:
        require(all(p == src or p.is_relative_to(check.sysroot) for p in paths), "SDK header override")
    check.link_and_run("ordinary", obj)


def main():
    parser = StrictCheck.parser(__doc__)
    parser.add_argument("--before-default", action="store_true", help="Verify the older SDK3 two-refusal gate")
    args = parser.parse_args()
    check = StrictCheck(__doc__, args)
    ordinary(check)
    _, summary, rows = check.compile_source("sdk", "#include <cx/utility_core.hpp>\nint main(){return 42;}", REFUSED)
    remaining = [61, 68] if args.before_default else [68]
    require(all(Path(r["file"]).resolve() == check.headers / "cx/utility_core.hpp" and r["message"] == REFUSED
                for r in rows) and [r["line"] for r in rows] == remaining, rows)
    if check.sysroot:
        require(summary["sdkHeaderInputs"] == 13, "installed utility header inputs")

    required = (check.headers / "cx/same_type_patterns.hpp", check.headers / "cx/cv_composition_patterns.hpp")
    baseline, control, _ = check.compile_source("control", unit(""), required=required)
    machine = Elf(baseline.read_bytes()).function("main", 1)
    union = DETACH + "\n" + moving()
    for name, body, lookups in (("enum", ENUM, 1), ("union", union, 2), ("overloads", union + "\n" + ENUM, 3)):
        obj, summary, _ = check.compile_source(name, unit(body), required=required)
        actual = Elf(obj.read_bytes())
        require(summary["lookupIdentityChecks"] == control["lookupIdentityChecks"] + lookups
                and all(summary[k] == 1 for k in ("functions", "sourceFunctionsChecked", "runtimeFunctionChecks",
                                                  "machineFunctions", "abiFunctions"))
                and all(summary[k] == 0 for k in ("templateInstanceChecks", "templateCallChecks", "referenceBindings"))
                and [s["symbol"] for s in actual.syms if s["symbol"]] == ["main"]
                and exact_body(machine, actual.function("main", 1)), name)
        if name == "overloads":
            check.link_and_run(name, obj)

    bad = {
        "extra": ENUM.replace("x=y;", "x=y; x=old;"),
        "write": ENUM.replace("x=y;", "x=y++;"),
        "wrong-local": ENUM.replace("old=x", "old=y"),
        "local-ref": ENUM.replace("U old", "U& old"),
        "local-attribute": ENUM.replace("old=x", "old __attribute__((aligned(16)))=x"),
        "wrong-destination": ENUM.replace("y=old", "x=old"),
        "default": ENUM.replace("U& y", "U& y=U{}"),
        "default-type": ENUM.replace("class U", "class U=int"),
        "const": ENUM.replace("U& x", "const U& x"),
        "by-value": ENUM.replace("U& y", "U y"),
        "attribute": ENUM.replace("constexpr", "__attribute__((used)) constexpr"),
        "exception": ENUM.replace("noexcept", "noexcept(true)"),
        "head": ENUM.replace("constexpr", "requires (__is_enum(U)) constexpr"),
        "overbroad": ENUM.replace(" && ", " || "),
        "predicate": ENUM.replace("__is_enum", "__is_class"),
        "partial": ENUM.replace("remove_cv_t", "remove_cvref_t"),
        "identity": ENUM.replace("remove_cv_t<U>", "U"),
        "wrong-arg": ENUM.replace("remove_cv_t<U>", "remove_cv_t<int>"),
        "wrong-size": union.replace("sizeof(U)==8", "sizeof(U)==4"),
        "wrong-alignment": union.replace("alignof(U)==8", "alignof(U)==4"),
        "copy-only": union.replace("constructible(U,U&&)", "constructible(U,U&)"),
        "wrong-assignment": union.replace("assignable(U&,U&&)", "assignable(U,U&&)"),
        "wrong-order": DETACH + "\n" + moving(TERMS[:2] + (TERMS[3], TERMS[2]) + TERMS[4:]),
        "duplicate": DETACH + "\n" + moving(TERMS[:-1] + (TERMS[-2],)),
        "not-qualified": union.replace("cx::rt::detach(", "detach("),
        "helper-overload": "template<class U> U&& detach(U*);\n" + union,
        "wrong-move": union.replace("detach(old)", "detach(x)"),
        "no-move": union.replace("cx::rt::detach(y)", "y"),
    }
    for i in range(len(TERMS)):
        bad[f"omit-{i}"] = DETACH + "\n" + moving(TERMS[:i] + TERMS[i+1:])
    for name, body in bad.items():
        message = "template parameter outside" if name == "default-type" else REFUSED
        check.compile_source(name, unit(body), message)

    uses = {
        "explicit": "template void exchange<State>(State&,State&) noexcept;",
        "extern": "extern template void exchange<State>(State&,State&) noexcept;",
        "specialization": "template<> constexpr void exchange<State>(State& x,State& y) noexcept {x=y;}",
        "address": "int use(decltype(&exchange<State>));",
        "call": "int use(State& x,State& y){exchange(x,y);return 42;}",
        "unevaluated": "int use(decltype(exchange(*static_cast<State*>(nullptr),*static_cast<State*>(nullptr)))*);",
    }
    for kind, text in (("enum", ENUM + "\nenum State:int { A=1 };"),
                       ("union", union + "\nunion State { unsigned long long n; };")):
        for name, use in uses.items():
            # Instantiating the union body also selects its earlier move helper.
            selected = "reference cast" if kind == "union" and name == "call" else "exchange"
            prefix = "explicit instantiation" if name == "explicit" else "specialization"
            msg = f"{prefix} of a declaration-only {selected} template"
            _, _, rows = check.compile_source(f"{kind}-{name}", unit(text + "\n" + use), msg)
            if kind == "enum" and name in ("unevaluated", "address"):
                require(len(rows) == 1, f"{kind}-{name} rejected by an unrelated rule")

    prior = check.work / "prior.cpp"
    prior.write_text("int prior(){return 42;}\n")
    _, _, rows = check.compile_source("grouped", unit(ENUM), REFUSED, prior)
    require(any(Path(r["file"]).resolve() == check.work / "grouped.cpp" and r["line"] == 3
                and r["message"] == REFUSED for r in rows), "grouped exchange admitted")
    print(f"Native exchange checks passed, {len(bad)+2*len(uses)+1} targeted refusals, "
          f"ordinary and Strict targets returned 42, remaining utility_core.hpp lines {remaining}")


if __name__ == "__main__":
    main()
