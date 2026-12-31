#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Reconcile a view's uninstantiated partial and the exact keys for its five aliases."""
import re

from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf

HEADER = "#include <string_view>\n"
RUNTIME = """int main(){
    char data[] = {65,66,67,0};
    std::string_view text(data);
    char16_t units[] = {67,68,69,0};
    std::u16string_view wide(units,3);
    if(text.size()!=3||text.find('B')!=1||text[0]!='A')return 1;
    if(wide.size()!=3||wide.find(units[1])!=1||wide.back()!=units[2])return 2;
    return 42;
}
"""


def refusals(text):
    for label, old, new in (
        ("policy", "Traits=char_traits<Char>", "Traits=char_traits<char>"),
        ("wrong-policy", "Char,char_traits<Char>> {", "Char,char_traits<char16_t>> {"),
        ("alias-field", "using reference=const Char&;", "using reference=Char&;"),
        ("field-mutable", "const Char* pointer_", "Char* pointer_"),
        ("extra-field", "size_t count_=0;", "size_t count_=0, extra=0;"),
        ("offset", "size_t count_=0;", "size_t count_=1;"),
        ("different-limit", "sizeof(Char)", "sizeof(char)"),
        ("sentinel", "npos=no_match", "npos=limit"),
        ("delete", "decltype(nullptr))=delete", "decltype(nullptr)){}"),
        ("construct", "count_(n)", "count_(0)"),
        ("read", "return pointer_[index];", "return *reinterpret_cast<const Char*>(pointer_);"),
        ("extern", "return pointer_[index];", "return pointer_[external(index)];"),
        ("global-ref", "return pointer_[index];", "return pointer_[::external(index)];"),
        ("global", "return pointer_[index];", "return pointer_[(external(index),index)];"),
        ("trap", "if(!p)__builtin_trap();", "if(!p)cx::rt::native_exception_detail::fail();"),
        ("asm", "return pointer_;", 'asm(""); return pointer_;'),
        ("demand", "return pointer_;", "static int object; return pointer_;"),
        ("argument", "return substr(pos,count).compare(other);",
                     "return substr(pos,count).empty();"),
        ("call", "traits_type::lt(pointer_[i],other.pointer_[i])",
                 "traits_type::compare(pointer_,other.pointer_,i)"),
        ("width", "size_type pos=0", "size_type pos=1"),
        ("mutable-out", "output=pointer_[index]", "output=*pointer_"),
        ("peer", "lhs.compare(rhs)==0", "lhs.compare(rhs)!=0"),
        ("extra-method", "constexpr bool empty()", "constexpr bool extra()const{return true;} constexpr bool empty()"),
        ("alias-repeat", "wstring_view=basic_string_view<wchar_t>", "wstring_view=basic_string_view<char>"),
        ("alias-explicit", "u8string_view=basic_string_view<char8_t>",
                           "u8string_view=basic_string_view<char8_t,char_traits<char8_t>>"),
        ("alias-removed", "using u16string_view=basic_string_view<char16_t>;", ""),
    ):
        require(old in text, label)
        src = text.replace(old, new, 1)
        if label in ("global-ref", "extern", "global"):
            src = "unsigned long external(unsigned long);\n" + src
        if label == "trap":
            src = src.replace("[[noreturn]] void", "void fail(); [[noreturn]] void", 1)
        yield label, src + MAIN
    for name, extra in (
        ("short-key", "void reserve(std::basic_string_view<char>*);"),
        ("full-key", "void reserve(std::basic_string_view<char,std::char_traits<char>>*);"),
        ("other", "void reserve(std::basic_string_view<int>*);"),
        ("new-policy", "void reserve(std::basic_string_view<char,int>*);"),
        ("extra-formation", "void reserve(std::char_traits<char>*);"),
        ("declared", "extern template class std::basic_string_view<char>;"),
        ("complete", "static_assert(sizeof(std::string_view)>0);"),
        ("constant", "static_assert(std::string_view().empty());"),
        ("address", "auto method=&std::wstring_view::size;"),
    ):
        yield name, HEADER + extra + MAIN
    yield "exercise", HEADER + RUNTIME


def main():
    check = StrictCheck(__doc__)
    public = check.headers
    if not check.sysroot:
        public = ROOT / "sdk/native-minimal/freestanding-headers/include"
        check.base += ["-ffreestanding", "-I", public]
    path = check.headers / "cx/native_string_view.hpp"
    policy = path.with_name("native_char_traits.hpp")
    text = path.read_text().replace("#pragma once", "")
    renamed = text
    for i, old in enumerate(("Char", "Traits", "basic_string_view", "pointer_", "count_", "traits_type",
                             "size_type", "npos", "no_match", "limit", "string_view", "substr",
                             "throw_view_substr_out_of_range")):
        renamed = re.sub(r"\b" + old + r"\b", "id_" + str(i), renamed)
    baseline, _, _ = check.compile_source("baseline", MAIN)
    machine = Elf(baseline.read_bytes()).function("main", 1)
    for name, source, required in (("public", HEADER, [public / "string_view", path, policy]),
                                   ("renamed", renamed, [policy])):
        obj, summary, _ = check.compile_source(name, source + MAIN, required=required)
        elf = Elf(obj.read_bytes())
        require(all(summary[k] == 1 for k in ("functions", "sourceFunctionsChecked", "runtimeFunctionChecks",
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
        obj = src.with_suffix(".ordinary.o")
        check.run(name + "-ordinary", [*check.base, "-c", src, "-o", obj], 0)
        if name == "exercise":
            check.link_and_run(name, obj)
        check.compile_source(name, src, "")
    prior = check.work / "prior.cpp"
    prior.write_text("int prior(){return 1;}\n")
    check.compile_source("group", HEADER + MAIN, "", prior)
    print("Strict view forms, renamed family, ordinary runtime exercise,", len(negative),
          "ordinary-compiled refusals and group refusal")


if __name__ == "__main__":
    main()
