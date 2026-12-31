#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Unsigned bit algorithms must keep their guards and remain unselected."""
from native_s40_check import require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf


def controls(src):
    for i, (old, new) in enumerate((
        ("4321", "1234"), ("native = little", "native = 1234"), ("enum class endian", "enum class endian : unsigned"),
        ("unsigned short>::value", "signed short>::value"), ("unsigned char>::value", "unsigned short>::value"),
        (">::value ||", ">::value &&"), ("unsigned long long>::value", "long long>::value"),
        ("width=sizeof(T)*8", "width=sizeof(T)*7"), ("shift%width+width", "shift%width-width"),
        ("if(!n)", "if(n)"), ("if(!n)return bits;", "if(!n)return 0;"),
        ("<unsigned long long>(bits)", "<unsigned long>(bits)"), ("value<<n", "bits<<n"),
        ("value>>(width-n)", "value>>(width+n)"), ("value<<n)|", "value<<n)&"),
        ("bits,-(shift%", "bits,(shift%"), ("bits,-(shift%", "bits,(-shift%"),
        ("std::rotl(bits", "rotl(bits"), ("while(bits!=0)", "while(bits==0)"),
        ("bits & (bits-1)", "bits & (bits+1)"), ("bits & (bits-1)", "bits | (bits-1)"),
        ("++count;", "--count;"), ("while(bits)", "while(!bits)"), ("bits>>1", "bits>>2"),
        ("return count;", "return bits;"), ("int count=0", "static int count=0"),
        ("sizeof(To)==sizeof(From)", "sizeof(From)==sizeof(From)"),
        ("__is_trivially_copyable(From)", "__is_trivially_copyable(To)"),
        ("bit_cast(const From&", "bit_cast(From&"), ("bit_cast(To,value)", "bit_cast(From,value)"),
        ("bit_cast(To,value)", "bit_cast(To,0)"), ("rotl(T bits,int shift)", "rotl(T bits,long shift)"),
        ("T rotr(T bits,int shift) noexcept", "T rotr(T bits,int shift)"),
    )):
        require(old in src, old)
        yield f"edit-{i}", src.replace(old, new, 1) + MAIN
    for name, expr in (
        ("rotate-left", "std::rotl(21u,1)"), ("rotate-right", "std::rotr(84u,1)"),
        ("count", "std::popcount(7u)"), ("width", "std::bit_width(7u)"),
        ("copy", "std::bit_cast<int>(42u)"),
    ):
        yield name, "#include <bit>\nint main(){return " + expr + ";}"
    yield "explicit-directive", "#include <bit>\nnamespace tail {} using namespace tail;\n" + MAIN
    yield "early", "namespace {}\n#include <bit>\n" + MAIN
    yield "between", src.replace("template<class T> concept", "} namespace {} namespace std { template<class T> concept") + MAIN
    yield "address", "#include <bit>\nauto p = &std::popcount<unsigned>;" + MAIN
    yield "explicit", "#include <bit>\ntemplate int std::bit_width<unsigned>(unsigned) noexcept;" + MAIN
    yield "constant", "#include <bit>\nstatic_assert(std::rotl(21u,1)==42u);" + MAIN


def main():
    check = StrictCheck(__doc__)
    header = check.headers / "bit"
    text = header.read_text().replace("#pragma once", "")
    alt = (text.replace("namespace std", "namespace application").replace("std::rotl", "application::rotl")
           .replace("selected_unsigned_bits", "integer").replace("rotl", "go_left").replace("rotr", "go_right")
           .replace("endian", "Choice").replace("little", "first").replace("big", "second")
           .replace("value=", "extended=").replace("value<<", "extended<<").replace("value>>", "extended>>"))
    control, _, _ = check.compile_source("plain", MAIN)
    body = Elf(control.read_bytes()).function("main", 1)
    for name, src in (("installed", "#include <bit>"), ("other-owner", alt),
                      ("reverse-choice", text.replace("native = little", "native = big")),
                      ("algorithm", "#include <bit>\n#include <compare>"),
                      ("later-global", "#include <bit>\nnamespace {}\n"),
                      ("later-inline", "#include <bit>\nnamespace std {inline namespace tail {}}\n"),
                      ("two-choices", "#include <bit>\nenum class Side { l=1, r=2, chosen=l };")):
        obj, proof, _ = check.compile_source(name, src + MAIN, required=(header,) if "<bit>" in src else ())
        choices = 1 + int(name == "two-choices")
        require(proof["enumDeclarationChecks"] == choices and proof["enumEnumeratorChecks"] == 3 * choices
                and all(proof[k] == 1 for k in ("sourceFunctionsChecked", "abiFunctions", "machineFunctions"))
                and proof["templateInstanceChecks"] == proof["templateCallChecks"] == 0
                and physical_elf(obj, proof) and exact_body(body, Elf(obj.read_bytes()).function("main", 1)), name)
        check.link_and_run(name, obj)
    for name, src in controls(text):
        path = check.work / (name + ".cpp")
        path.write_text(src)
        check.run(name + "-ordinary", [*check.base, "-c", path, "-o", check.work / (name + ".ordinary.o")], 0)
        check.compile_source(name, path, "")
    print("7 linked dormant bit declarations,", len(list(controls(text))), "ordinary-positive refusals")


if __name__ == "__main__":
    main()
