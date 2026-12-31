#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check a declaration-only, dependent empty-list requirement and its observer."""
import json
from pathlib import Path

from native_s40_check import require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40_strict_reference_cast_cli import REFUSED, unit


OBSERVER = "template<class U> void receive(const U&);"
VARIABLE = "template<class V> inline constexpr bool observed = requires { receive<V>({}); };"
BOTH = OBSERVER + "\n" + VARIABLE
SELECTED = "specialization of a declaration-only default probe or observer"


def ordinary(check):
    source = check.work / "ordinary.cpp"
    source.write_text("""#include <cx/utility_core.hpp>
struct Direct { explicit Direct() {} };
static_assert(cx::rt::pair_detail::implicit_default<int>);
static_assert(!cx::rt::pair_detail::implicit_default<Direct>);
int main() {
    cx::rt::pair<int,int> p = {};
    return !p.first && !p.second ? 42 : 1;
}
""")
    obj = check.work / "ordinary.o"
    facts = check.work / "ordinary.deps.json"
    check.run("ordinary", [*check.base, f"--dependency-facts={facts}", "-c", source, "-o", obj], 0)
    deps = json.loads(facts.read_text())
    inputs = {Path(i["path"]).resolve() for i in deps["inputs"]}
    require(deps["accepted"] and deps["complete"] and deps["safety"] == "ordinary-native"
            and deps["objectBytes"] == obj.stat().st_size and deps["source"] == str(source)
            and {source, check.headers / "cx/utility_core.hpp"} <= inputs, "ordinary default initialization")
    if check.sysroot:
        require(all(p == source or p.is_relative_to(check.sysroot) for p in inputs), "SDK header override")
    check.link_and_run("ordinary", obj)


def main():
    check = StrictCheck(__doc__)
    ordinary(check)
    _, summary, rows = check.compile_source("sdk", "#include <cx/utility_core.hpp>\nint main(){return 42;}", REFUSED)
    require(len(rows) == 1 and Path(rows[0]["file"]).resolve() == check.headers / "cx/utility_core.hpp"
            and rows[0]["line"] == 68 and rows[0]["message"] == REFUSED, rows)
    if check.sysroot:
        require(summary["sdkHeaderInputs"] == 13, "installed utility header inputs")

    required = (check.headers / "cx/type_traits_core.hpp",)
    baseline, control, _ = check.compile_source("control", unit(""), required=required)
    machine = Elf(baseline.read_bytes()).function("main", 1)
    other = BOTH.replace("receive", "sink").replace("observed", "result")
    for name, body, lookups in (("renamed", BOTH, 2), ("multiple", BOTH + "\n" + other, 4)):
        obj, summary, _ = check.compile_source(name, unit(body), required=required)
        actual = Elf(obj.read_bytes())
        require(summary["lookupIdentityChecks"] == control["lookupIdentityChecks"] + lookups
                and all(summary[k] == 1 for k in ("functions", "sourceFunctionsChecked", "runtimeFunctionChecks",
                                                  "machineFunctions", "abiFunctions"))
                and all(summary[k] == 0 for k in ("templateInstanceChecks", "templateCallChecks", "referenceBindings",
                                                  "constantValueChecks", "runtimeCallChecks"))
                and [s["symbol"] for s in actual.syms if s["symbol"]] == ["main"]
                and exact_body(machine, actual.function("main", 1)), name)
        if name == "multiple":
            check.link_and_run(name, obj)

    mixed = BOTH + "\ntemplate<class T> T other(T x){return x;}\nint call(){return other(42);}"
    _, summary, _ = check.compile_source("unrelated", unit(mixed), required=required)
    require(summary["templateInstanceChecks"] == summary["templateCallChecks"] == 1, "other primary")

    bad = {
        "no-inline": BOTH.replace("inline ", ""),
        "non-constexpr": BOTH.replace("constexpr", "const"),
        "static": BOTH.replace("inline ", "static inline "),
        "thread": BOTH.replace("inline ", "inline thread_local "),
        "var-attr": BOTH.replace("observed =", "observed __attribute__((used)) ="),
        "observer-attr": BOTH.replace("void", "__attribute__((used)) void"),
        "integer": BOTH.replace("bool", "int"),
        "two-parameters": BOTH.replace("class V", "class V, class W"),
        "constrained": BOTH.replace("inline", "requires true inline"),
        "observer-constraint": BOTH.replace("void", "requires true void"),
        "observer-type-default": BOTH.replace("class U", "class U=int"),
        "observer-default": BOTH.replace("const U&", "const U& = U{}"),
        "observer-result": BOTH.replace("void", "int"),
        "observer-extra": BOTH.replace("const U&", "const U&, int = 0"),
        "noexcept": BOTH.replace("U&);", "U&) noexcept;"),
        "by-value": BOTH.replace("const U&", "U"),
        "mutable": BOTH.replace("const U&", "U&"),
        "different": OBSERVER.replace("receive", "different") + "\n" + BOTH.replace("receive<V>", "different<V>"),
        "gap": OBSERVER + "\nint gap();\n" + VARIABLE,
        "duplicate": OBSERVER + "\n" + BOTH,
        "later": BOTH + "\n" + OBSERVER,
        "overload-after": BOTH + "\ntemplate<class U> void receive(U*);",
        "overload-before": "template<class U> void receive(U*);\n" + BOTH,
        "definition": BOTH + "\n" + OBSERVER[:-1] + " {}",
        "using": "namespace helper {" + OBSERVER + "}\nusing helper::receive;\n" + VARIABLE,
        "qualified": BOTH.replace("receive<V>", "::cx::rt::receive<V>"),
        "sibling": "namespace a {" + OBSERVER + "}\n" + BOTH.replace("receive<V>", "a::receive<V>"),
        "compound": BOTH.replace("receive<V>({});", "{ receive<V>({}) } noexcept;"),
        "nested": BOTH.replace("receive<V>({});", "requires requires { receive<V>({}); };"),
        "extra": BOTH.replace("receive<V>({});", "receive<V>({}); sizeof(V);"),
        "requirement-params": BOTH.replace("requires {", "requires(V v) {"),
        "not-empty": BOTH.replace("({})", "({0})"),
        "direct-init": BOTH.replace("({})", "(V{})"),
        "no-list": BOTH.replace("({})", "()"),
        "extra-list": BOTH.replace("({})", "({},{})"),
        "deduced": BOTH.replace("receive<V>", "receive"),
        "concrete": BOTH.replace("receive<V>", "receive<int>"),
        "ref": BOTH.replace("receive<V>", "receive<V&>"),
        "const": BOTH.replace("receive<V>", "receive<const V>"),
        "two-arguments": BOTH.replace("receive<V>", "receive<V,V>"),
        "partial": BOTH + "\ntemplate<class V> inline constexpr bool observed<V*> = false;",
    }
    for name, text in bad.items():
        _, _, rows = check.compile_source(name, unit(text), REFUSED)
        line = 3 + text.split("observed", 1)[0].count("\n")
        require(any(r["line"] == line and r["message"] == REFUSED for r in rows), name)
    check.compile_source("type-default", unit(BOTH.replace("class V", "class V=int")), "template parameter outside")

    uses = {
        "variable": "int marker(decltype(observed<int>));",
        "observer": "int marker(decltype(&receive<int>));",
        "observer-call": "int marker(decltype(receive<int>({}))*);",
        "runtime": "int fn(){return observed<int> ? 42 : 0;}",
        "runtime-observer": "int fn(){receive<int>({});return 42;}",
        "odr": "const bool* fn(){return &observed<int>;}",
        "assert": "static_assert(observed<int>);",
        "extern": "extern template const bool observed<int>;",
        "extern-observer": "extern template void receive<int>(const int&);",
        "specialization": "template<> inline constexpr bool observed<int> = false;",
        "specialize-observer": "template<> void receive<int>(const int&);",
    }
    for name, use in uses.items():
        _, _, rows = check.compile_source(name, unit(BOTH + "\n" + use), SELECTED)
        if name in ("variable", "observer", "observer-call"):
            require(len(rows) == 1 and rows[0]["line"] == 4, f"{name} unrelated refusal")
    check.compile_source("explicit", unit(BOTH + "\ntemplate const bool observed<int>;"),
                         "storage demand on a declaration-only default probe")
    prior = check.work / "prior.cpp"
    prior.write_text("int prior(){return 42;}\n")
    _, _, rows = check.compile_source("grouped", unit(BOTH), REFUSED, prior)
    require(any(Path(r["file"]).resolve() == check.work / "grouped.cpp" and r["line"] == 4
                and r["message"] == REFUSED for r in rows), "grouped probe admitted")
    print(f"Native default probe checks passed, {len(bad)+len(uses)+3} targeted refusals, "
          "ordinary and Strict targets returned 42, utility_core.hpp refusal at line 68")


if __name__ == "__main__":
    main()
