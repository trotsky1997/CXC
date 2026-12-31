#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Verify the dormant decimal suffix, storage transfers and integer string clients."""
import re

from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40strict_decimal_client_cli import check_counts
from native_s40strict_decimal_rounding_cli import reject
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf
from native_self_bootstrap import checked_decimal_methods


def tail_variants(source):
    for i, (old, new) in enumerate((
        ("[21]", "[20]"), ("unsigned first=21", "unsigned first=20"),
        ("--first", "first--"), ("--first", "++first"), ("'0'+", "'1'+"),
        ("%10ULL", "%8ULL"), ("/=10ULL", "/=8ULL"), ("/=10ULL", "*=10ULL"),
        ("while(magnitude)", "while(!magnitude)"),
        ("if(negative)", "if(!negative)"), ("='-';", "='+';"),
        ("return first;", "return first+1;"),
    )):
        require(old in source, old)
        yield f"suffix-{i:02}", source.replace(old, new, 1)
    call = "cx::rt::native_decimal_tail(buf,5,false)"
    prefix = "#include <cx/native_decimal_tail.hpp>\n"
    yield "extra", prefix + "inline auto outer(){char buf[21];return " + call + ";}"
    yield "twice", prefix + "inline auto outer(){char buf[21];" + call + ";return " + call + ";}"
    yield "address", prefix + "inline auto outer(){return &cx::rt::native_decimal_tail;}"


def variants(header):
    start = header.index("struct native_char_string_access {")
    sub = header[start:]
    for i, (old, new) in enumerate((
        ("char digits[21]", "char digits[21]{}"),
        ("digits,magnitude,negative", "digits,magnitude,!negative"),
        ("digits,magnitude,negative", "digits,0ULL,negative"),
        ("digits+first", "digits+first+1"),
        ("21-first", "20-first"), ("21-first", "21+first"),
        ("if(!result.storage_", "if(result.storage_"),
        ("storage_.try_assign(digits", "storage_.try_append(digits"),
        ("return result;", "return std::string();"),
        ("value<0;", "value<=0;"),
        ("long long>(value)", "long long>(-value)"),
        ("negative?0ULL-bits:bits", "negative?bits:0ULL-bits"),
        ("negative?0ULL-bits:bits", "negative?1ULL-bits:bits"),
        ("bits:bits,negative", "bits:bits,!negative"),
        ("try_assign_from(source.storage_)", "try_assign_from(destination.storage_)"),
        ("return source &&", "return !source &&"),
        ("return source &&", "return source ||"),
        ("try_assign(source,char_traits_core::length(source))", "try_assign(source,0)"),
        ("try_append(source,count)", "try_assign(source,count)"),
        ("try_append(source,count)", "try_append(source,count+1)"),
        ("from_signed_decimal(value)", "from_signed_decimal(-value)"),
        ("from_decimal(value,false)", "from_decimal(value,true)"),
        ("from_decimal(value,false)", "from_decimal(value+1,false)"),
    )):
        require(old in sub, old)
        yield f"integer-{i:02}", header[:start] + sub.replace(old, new, 1)


def uses():
    owner = "cx::rt::native_char_string_access::"
    for i, kind in enumerate(("int", "long", "long long", "unsigned int", "unsigned long", "unsigned long long")):
        yield f"integer-client-{i}", f"inline auto outer({kind} x){{return std::to_string(x);}}" + MAIN
    for i, call in enumerate(("from_decimal(3,false)", "from_signed_decimal(-3)", "try_copy(a,b)",
                              'try_copy_c_string(a,"s")', 'try_append_bytes(a,"s",1)')):
        yield f"integer-extra-{i}", "inline auto outer(std::string& a,std::string& b){return " + owner + call + ";}" + MAIN
    yield "integer-address", "inline auto outer(){return &" + owner + "from_decimal;}" + MAIN
    yield "duplicate-tail", "inline auto outer(){char s[21];return cx::rt::native_decimal_tail(s,4,false);}" + MAIN
    yield "integer-live", "int main(){return std::to_string(42).size();}"


def verify(check, base, label, source, required, project=(), full=False):
    obj, proof, _ = check.compile_source(label, source + MAIN, required=required, project_headers=project)
    require(checked_decimal_methods(proof) and proof["runtimeCallChecks"] == 0
            and proof["functions"] == proof["machineFunctions"] == 1 and physical_elf(obj, proof)
            and exact_body(Elf(base.read_bytes()).function("main", 1), Elf(obj.read_bytes()).function("main", 1)), label)
    if full:
        check_counts(proof)
        require(proof["dormantDecimalMethods"] >= 59, "six wrappers, five members and suffix must be absent")
    else:
        require(proof["dormantDecimalMethods"] == 1 and not proof.get("dormantFloatFunctions"), "suffix isolation")
    check.link_and_run(label, obj)


def main():
    parser = StrictCheck.parser(__doc__)
    parser.add_argument("--with-string-client", action="store_true", help="Also require the complete string header")
    args = parser.parse_args()
    check = StrictCheck(__doc__, args)
    if check.sysroot:
        folder = check.sysroot / "usr/lib/cxc/freestanding-string/include/cx"
    else:
        check.base += ["-ffreestanding"]
        for directory in sorted((ROOT / "sdk/native-minimal").glob("freestanding-*/include")):
            check.base += ["-I", directory]
        folder = check.headers / "cx"
    path = folder / "native_decimal_tail.hpp"
    tail = path.read_text().replace("#pragma once", "")
    baseline, _, _ = check.compile_source("baseline", MAIN)
    verify(check, baseline, "suffix", "#include <cx/native_decimal_tail.hpp>\n", [path])
    renamed = re.sub(r"\bfirst\b", "offset", tail.replace("native_decimal_tail", "fill_suffix"))
    require(renamed != tail, "renamed suffix")
    verify(check, baseline, "offset", renamed, [])
    for label, code in tail_variants(tail):
        reject(check, label, code + MAIN)
    print("2 suffix units and", len(list(tail_variants(tail))), "ordinary-compiled refusals")
    if not args.with_string_client:
        return
    header = folder / "native_char_string.hpp"
    verify(check, baseline, "actual", "#include <string>\n", [path, header], full=True)
    renamed = header.read_text().replace("native_char_string_access", "char_access_for_test")
    renamed = renamed.replace("from_decimal", "make_digits").replace("from_signed_decimal", "make_number")
    alternate = check.work / "renamed.hpp"
    alternate.write_text(renamed)
    verify(check, baseline, "renamed", '#include "renamed.hpp"\n', [path], [alternate], True)
    for label, code in variants(header.read_text()):
        (check.work / f"{label}.hpp").write_text(code)
        reject(check, label, f'#include "{label}.hpp"\n' + MAIN)
    for label, code in uses():
        reject(check, label, "#include <string>\n" + code)
    print("2 clients and", len(list(variants(header.read_text()))) + len(list(uses())), "ordinary-compiled refusals")


if __name__ == "__main__":
    main()
