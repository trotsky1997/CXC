#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check a closed, declaration-only family of policy specializations and its actual methods."""
import re

from native_s40_check import require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf

HEADER = "#include <cx/native_char_traits.hpp>\n"
RUNTIME = """int main() {
    using Unit = std::char_traits<char16_t>;
    char16_t a[] = {65,66,0}, b[] = {65,67,0};
    if (!Unit::eq(a[0],b[0]) || !Unit::lt(a[1],b[1])) return 1;
    if (Unit::length(a)!=2 || Unit::find(b,2,b[1])!=b+1 || Unit::find(a,2,b[1])) return 2;
    if (Unit::compare(a,b,2)!=-1 || Unit::compare(b,a,2)!=1 || Unit::compare(a,b,1)) return 3;
    return 42;
}
"""


def invalid(text):
    for name, old, new in (
        ("state", "::cx_mbstate;", "unsigned;"),
        ("offset", "off_type = long;", "off_type = int;"),
        ("position", "fpos<state_type>", "fpos<long>"),
        ("crossed", "::traits<char32_t> {}", "::traits<char16_t> {}"),
        ("more-fields", "::traits<char8_t> {}", "::traits<char8_t> {int data;}"),
        ("more-methods", "using char_type = T;", "using char_type = T; static int extra(){return 0;}"),
        ("element", "using char_type = T;", "using char_type = int;"),
        ("type", "eq(T a, T b)", "eq(T a, int b)"),
        ("default", "lt(T a, T b)", "lt(T a, T b = T{})"),
        ("non-static", "static constexpr bool lt", "constexpr bool lt"),
        ("op", "a == b", "a != b"),
        ("reverse", "a < b", "b < a"),
        ("extent", "n = 0", "n = 1"),
        ("next", "p[n]", "p[n+1]"),
        ("step", "++n;", "n+=2;"),
        ("bound", "i < n", "i <= n"),
        ("index", "data[i]", "data[n]"),
        ("caller", "if (eq(", "if (lt("),
        ("pointer", "return data + i", "return data + n"),
        ("comparison", "b[i] < a[i]", "a[i] < b[i]"),
        ("order", "return -1", "return 1"),
        ("shadow", "std::size_t i = 0", "std::size_t i = 0; i < n; ++i) if (i) return data;"
                                           " for (std::size_t i = 0"),
        ("mutable", "length(const T*", "length(T*"),
        ("missing", "template<> struct char_traits<char8_t> : cx::rt::code_unit_detail::traits<char8_t> {};", ""),
    ):
        require(old in text, name)
        yield name, text.replace(old, new, 1) + MAIN
    for name, extra in (
        ("opaque", "void visit(std::char_traits<char>*);"),
        ("base", "void visit(cx::rt::code_unit_detail::traits<char16_t>*);"),
        ("position-repeat", "void visit(std::fpos<cx_mbstate>*);"),
        ("other", "void visit(std::char_traits<unsigned>*);"),
        ("sizeof", "static_assert(sizeof(std::char_traits<char16_t>)==1);"),
        ("address", "auto ptr=&std::char_traits<char32_t>::eq;"),
        ("explicit", "template struct cx::rt::code_unit_detail::traits<char16_t>;"),
        ("external", "extern template struct cx::rt::code_unit_detail::traits<char16_t>;"),
    ):
        yield name, HEADER + extra + MAIN
    yield "direct", HEADER + "int main(){return std::char_traits<char8_t>::eq(1,1)?42:1;}"
    yield "exercise", HEADER + RUNTIME


def main():
    check = StrictCheck(__doc__)
    if not check.sysroot:
        check.base += ["-ffreestanding"]
    path = check.headers / "cx/native_char_traits.hpp"
    core = path.with_name("char_traits_core.hpp")
    text = path.read_text().replace("#pragma once", "")
    renamed = text
    for i, name in enumerate(("char_traits", "traits", "code_unit_detail", "fpos", "cx_mbstate", "T",
                              "off_type", "state_type", "pos_type", "char_type", "eq", "lt", "find", "compare")):
        renamed = re.sub(r"\b" + name + r"\b", "local_" + str(i), renamed)
    baseline, _, _ = check.compile_source("baseline", MAIN)
    machine = Elf(baseline.read_bytes()).function("main", 1)
    for name, source, required in (("public", HEADER, [path, core]), ("renamed", renamed, [core])):
        obj, summary, _ = check.compile_source(name, source + MAIN, required=required)
        elf = Elf(obj.read_bytes())
        require(summary["byteServiceClassChecks"] == 1 and summary["byteServiceDeclarationChecks"] == 11
                and all(summary[k] == 1 for k in ("functions", "sourceFunctionsChecked", "runtimeFunctionChecks",
                                                   "machineFunctions", "abiFunctions"))
                and all(summary[k] == 0 for k in ("templateInstanceChecks", "templateCallChecks",
                                                   "runtimeCallChecks", "constantCallChecks"))
                and exact_body(machine, elf.function("main", 1)) and physical_elf(obj, summary)
                and [row["symbol"] for row in elf.syms if row["symbol"]] == ["main"], name)
        check.link_and_run(name, obj)
    negatives = list(invalid(text))
    for name, source in negatives:
        src = check.work / (name + ".cpp")
        src.write_text(source)
        obj = src.with_suffix(".ordinary.o")
        check.run(name + "-ordinary", [*check.base, "-c", src, "-o", obj], 0)
        if name == "exercise":
            check.link_and_run(name, obj)
        check.compile_source(name, src, "")
    prior = check.work / "prior.cpp"
    prior.write_text("int prior(){return 1;}\n")
    check.compile_source("group", HEADER + MAIN, "", prior)
    print("Strict code-unit policies, renamed family, ordinary methods,", len(negatives),
          "ordinary-valid refusals and group refusal")


if __name__ == "__main__":
    main()
