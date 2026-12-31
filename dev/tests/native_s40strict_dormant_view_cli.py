#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Require a closed and unlowered view graph, including the real failure call."""
import re

from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf

HEADER = "#include <string_view>\n"
LENGTH = """namespace library {
inline std::size_t measure(std::string_view text) { return text.size(); }
}
"""
SLICE = """namespace library {
inline std::string_view part(std::string_view text, std::size_t first, std::size_t count) {
    return text.substr(first,count);
}
}
"""
FAIL = "cx::rt::native_exception_detail::throw_view_substr_out_of_range"


def refusals(view):
    for name, old, new in (
        ("emitted", "inline ", ""),
        ("forced", "inline ", "__attribute__((used)) inline "),
        ("other-width", "std::string_view", "std::wstring_view"),
        ("reversed", "first,count", "count,first"),
        ("discarded", "first,count", "first,first"),
        ("default", "first,count", "first"),
        ("derived-count", "first,count", "first,count+1"),
        ("conversion", "std::size_t count", "unsigned count"),
        ("non-value", "std::string_view text", "const std::string_view& text"),
        ("different-base", "text.substr", "std::string_view().substr"),
        ("extra-selection", "return text.substr", "text.size(); return text.substr"),
    ):
        require(old in SLICE, name)
        yield name, HEADER + SLICE.replace(old, new) + MAIN
    # Extra observations must be counted even if the normal root demand
    # list has already seen exactly the same callee.
    for name, other in (
        ("address", "auto saved=&library::part;"),
        ("member", "auto saved=&std::string_view::substr;"),
        ("size-address", "auto saved=&std::string_view::size;"),
        ("extra-default", "void reserve(std::basic_string_view<char>*);"),
        ("extra-policy", "void reserve(std::char_traits<char>*);"),
        ("full-key", "void reserve(std::basic_string_view<char,std::char_traits<char>>*);"),
        ("external-failure", "void invoke(){" + FAIL + "();}"),
        ("failure-address", "auto saved=&" + FAIL + ";"),
        ("static-demand", "auto sentinel=&std::string_view::npos;"),
        ("extra-constant", "static_assert(std::string_view().size()==0);"),
        ("detached", "inline auto extra(std::string_view v){return v.substr(0,1);}"),
        ("explicit", "template class std::basic_string_view<char>;"),
        ("extern", "extern template class std::basic_string_view<char>;"),
        ("member-late", "unsigned long call(std::string_view v){return v.size();}"),
    ):
        yield name, HEADER + SLICE + LENGTH + other + MAIN
    yield "demand", HEADER + SLICE + 'int main(){return library::part("abc",0,1).size();}\n'
    yield "late", HEADER + LENGTH + 'int main(){return std::string_view("abc").size();}\n'
    yield "foreign", HEADER + LENGTH + 'int main(){return library::measure("abc");}\n'
    yield "saturation", HEADER + "".join(LENGTH.replace("measure", f"read{i}") for i in range(255)) + MAIN
    for name, old, new in (
        ("trap-to-failure", "if(!valid(p,n))__builtin_trap()", "if(!valid(p,n))" + FAIL + "()"),
        ("second-hook", FAIL + "();", "foreign();"),
        ("changed-hook", "[[noreturn]] void", "void"),
        ("flag", "if(!try_substr", "if(foreign(),!try_substr"),
        ("extra-op", "return result;", "foreign();return result;"),
    ):
        require(old in view, name)
        yield name, "void foreign();\n" + view.replace(old, new, 1) + SLICE + MAIN


def main():
    check = StrictCheck(__doc__)
    public = check.headers
    if not check.sysroot:
        public = ROOT / "sdk/native-minimal/freestanding-headers/include"
        check.base += ["-ffreestanding", "-I", public]
    path = check.headers / "cx/native_string_view.hpp"
    policy = path.with_name("native_char_traits.hpp")
    text = path.read_text().replace("#pragma once", "")
    renamed = text + SLICE
    for i, old in enumerate(("Char", "Traits", "basic_string_view", "pointer_", "count_", "traits_type",
                             "size_type", "npos", "no_match", "limit", "string_view", "substr", "try_substr",
                             "valid", "offset", "throw_view_substr_out_of_range", "part", "library", "text")):
        renamed = re.sub(r"\b" + old + r"\b", "id_" + str(i), renamed)
    baseline, _, _ = check.compile_source("baseline", MAIN)
    machine = Elf(baseline.read_bytes()).function("main", 1)
    for name, source, methods, failures in (
        ("length", HEADER + LENGTH, 2, 0),
        ("slice", HEADER + SLICE, 9, 1),
        ("both", HEADER + SLICE + LENGTH, 11, 1),
        ("duplicate", HEADER + SLICE + SLICE.replace("part", "clip"), 10, 1),
        ("renamed", renamed, 9, 1),
    ):
        required = [public / "string_view", path, policy] if name != "renamed" else [policy]
        obj, summary, _ = check.compile_source(name, source + MAIN, required=required)
        elf = Elf(obj.read_bytes())
        require(summary["dormantViewMethods"] == summary["dormantViewAbsent"] == methods
                and summary["dormantViewFailureCalls"] == failures
                and summary["unusedNoreturnDeclarations"] == summary["unusedNoreturnAbsent"] == 1
                and all(summary[k] == 1 for k in ("functions", "sourceFunctionsChecked", "runtimeFunctionChecks",
                                                  "machineFunctions", "abiFunctions", "byteServiceClassChecks"))
                and all(summary[k] == 0 for k in ("templateInstanceChecks", "templateCallChecks",
                                                  "runtimeCallChecks", "constantCallChecks"))
                and exact_body(machine, elf.function("main", 1)) and physical_elf(obj, summary)
                and [row["symbol"] for row in elf.syms if row["symbol"]] == ["main"], name)
        check.link_and_run(name, obj)
    negative = list(refusals(text))
    for name, source in negative:
        src = check.work / (name + ".cpp")
        src.write_text(source)
        check.run(name + "-ordinary", [*check.base, "-c", src, "-o", src.with_suffix(".ordinary.o")], 0)
        check.compile_source(name, src, "")
    prior = check.work / "prior.cpp"
    prior.write_text("int prior(){return 1;}\n")
    check.compile_source("group", HEADER + SLICE + MAIN, "", prior)
    print("5 dormant view closures,", len(negative), "ordinary-compiled refusals and group refusal")


if __name__ == "__main__":
    main()
