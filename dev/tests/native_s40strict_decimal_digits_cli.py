#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check unexecuted decimal work records, member substitutions and the complete demand graph."""
import re
from pathlib import Path

from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf


def digits(headers: Path):
    # Preserve the exact public template and both aliases. The expansion
    # engine and its wrappers have their own independent source proof.
    text = (headers / "cx/decimal_digits_core.hpp").read_text()
    start = text.index("#include <cstddef>")
    middle = text.index("using full = digits<")
    end = text.index("template<size_t Capacity>\nconstexpr void expand_binary")
    return text[start:middle] + "}\n", text[start:end] + "}\n"


def projection(alias="full", name="apply", action="round(1)"):
    return ("namespace usage { inline void " + name + "(cx::detail::fp::" + alias +
            "& value){ value." + action + "; } }\n")


def controls(decl, root):
    for name, old, new in (
        ("default", "size_t Capacity>", "size_t Capacity=4>"),
        ("changed-type", "size_t Capacity>", "unsigned Capacity>"),
        ("offset", "text[Capacity]", "text[Capacity+1]"),
        ("other-byte", "char text[", "signed char text["),
        ("payload", "{ '0' }", "{ '1' }"),
        ("point", "point = 1", "point = 2"),
        ("extra-field", "int count =", "int pad; int count ="),
        ("mutable", "int count =", "mutable int count ="),
        ("default-private", "struct digits", "class digits"),
        ("packed", "struct digits", "struct __attribute__((packed)) digits"),
        ("copy-source", "void trim()", "void trim(int n=0)"),
        ("nonconstant", "constexpr void cut", "void cut"),
        ("different-member", "void cut(int", "void cut(unsigned"),
        ("wide", "round(long long", "round(long"),
        ("weaker-guard", "count > 1", "count > 0"),
        ("advanced", "text[count - 1]", "text[count]"),
        ("reverse", "--count;", "++count;"),
        ("other-zero", "== '0'", "== '1'"),
        ("other-guard", "count > n + 1", "count > n"),
        ("low-bit", "& 1", "& 2"),
        ("tie-break", "n &&", "n ||"),
        ("alternate-input", "count = n", "count = n + 1"),
        ("other-carry", "++point", "++count"),
        ("unexpected-index", "text[0] = '1'", "text[1] = '1'"),
        ("early-stop", "else if (!count)", "else if (count)"),
        ("extra-call", "trim();", "trim();trim();"),
        ("flip", "cut(0, false)", "cut(0, true)"),
        ("call-to-self", "cut(0, false)", "round(n)"),
        ("nested-index", "up(int(n))", "up(int(n-1))"),
        ("changed-width", "digits<792>", "digits<791>"),
        ("changed-large", "digits<11520>", "digits<1024>"),
    ):
        require(old in decl, name)
        changed = decl.replace(old, new)
        if name == "default-private":
            changed = changed.replace("class digits\n{", "class digits\n{ public:")
        yield name, changed + root + MAIN
    for name, code in (
        ("root-address", "auto p=&usage::apply;"),
        ("other-method", "auto p=&cx::detail::fp::full::cut;"),
        ("third-alias", "using third=cx::detail::fp::digits<21>;"),
        ("already-formed", "using third=cx::detail::fp::digits<792>;"),
        ("extra-layout", "static_assert(sizeof(cx::detail::fp::x87_full)>11520);"),
        ("real-object", "cx::detail::fp::full live;"),
        ("force", "template struct cx::detail::fp::digits<792>;"),
        ("force-extern", "extern template struct cx::detail::fp::digits<792>;"),
        ("escape", "void consume(cx::detail::fp::full& x){x.round(1);}"),
        ("late-address", "auto p=&cx::detail::fp::x87_full::trim;"),
        ("extra-method", projection(name="other", action="cut(2,true)")),
        ("repeat", projection(name="other", action="trim(); value.trim()")),
        ("wrong-count", projection(name="other", action="round(0)")),
    ):
        yield name, decl + root + code + MAIN
    yield "entry", (decl + root + "int main(){cx::detail::fp::full value; usage::apply(value);return 42;}")
    yield "external", decl + root.replace("inline ", "") + MAIN
    yield "used", decl + root.replace("inline ", "__attribute__((used)) inline ") + MAIN


def main():
    check = StrictCheck(__doc__)
    headers = public = check.headers
    if check.sysroot:
        headers = check.sysroot / "usr/lib/cxc/freestanding-string/include"
    else:
        public = ROOT / "sdk/native-minimal/include"
        check.base += ["-ffreestanding", "-I", public]
    primary, decl = digits(headers)
    root = projection()
    both = decl + root + projection("x87_full", "extend")
    renamed = both
    for i, old in enumerate(("fp", "digits", "text", "point", "count", "n", "increase", "Capacity", "full",
                             "x87_full", "up", "trim", "round", "cut", "apply", "value", "extend")):
        renamed = re.sub(r"\b" + old + r"\b", "ident" + str(i), renamed)
    baseline, _, _ = check.compile_source("baseline", MAIN)
    machine = Elf(baseline.read_bytes()).function("main", 1)
    for name, source, count in (("primary", primary, 0), ("aliases", decl, 0),
                                ("short", decl + projection(action="trim()"), 2),
                                ("nested", decl + root, 5), ("both", both, 10),
                                ("renamed", renamed, 10), ("shared", both + projection(name="again"), 11)):
        obj, summary, _ = check.compile_source(name, source + MAIN)
        elf = Elf(obj.read_bytes())
        require(summary.get("dormantDecimalMethods", 0) == summary.get("dormantDecimalAbsent", 0) == count
                and summary.get("dormantViewMethods", 0) == 0
                and all(summary[k] == 1 for k in ("functions", "sourceFunctionsChecked", "runtimeFunctionChecks",
                                                  "machineFunctions", "abiFunctions"))
                and all(summary[k] == 0 for k in ("runtimeCallChecks", "constantCallChecks", "constantValueChecks"))
                and exact_body(machine, elf.function("main", 1)) and physical_elf(obj, summary)
                and [row["symbol"] for row in elf.syms if row["symbol"]] == ["main"], name)
        check.link_and_run(name, obj)
    negatives = list(controls(decl, root))
    for name, source in negatives:
        path = check.work / f"{name}.cpp"
        path.write_text(source)
        check.run(name + "-ordinary", [*check.base, "-c", path, "-o", path.with_suffix(".ordinary.o")], 0)
        check.compile_source(name, path, "")
    prior = check.work / "prior.cpp"
    prior.write_text("int prior(){return 1;}\n")
    check.compile_source("group", both + MAIN, "", prior)
    print("7 decimal work record checks,", len(negatives), "ordinary-compiled refusals and group refusal")


if __name__ == "__main__":
    main()
