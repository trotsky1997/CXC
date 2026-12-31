#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Require the whole dormant string parser graph, including the non-call C function references."""
import re

from native_s40_check import ROOT, require
from native_s40_strict_check import StrictCheck
from native_s40strict_decimal_rounding_cli import reject
from native_s40strict_dispatch_tag_cli import MAIN
from native_s40strict_string_access_cli import verify


MARKER = "namespace cx::rt::native_string_number_detail"
ENTRY = ("stoi", "stol", "stoll", "stoul", "stoull", "stof", "stod", "stold")


def renamed(header):
    start = header.index(MARKER)
    # Keep the external C ABI and exception class identities fixed.
    return header[:start] + re.sub(
        r"(?<!>::)\b(native_string_number_detail|parse|Result|Parser|Args|input|name|parser|args|position|"
        r"start|end|slot|saved|value|error|s|pos|base|stoi|stol|stoll|stoul|stoull|stof|stod|stold)\b",
        r"local_\1", header[start:])


def variants(header):
    start = header.index(MARKER)
    snippet = header[start:]
    foreign = ('extern "C" long foreign_parser(const char*,char**,int) noexcept;\n'
               'namespace std {using ::foreign_parser;}\n')
    yield "foreign-symbol", header[:start] + foreign + snippet.replace("pos, strtol, base", "pos, foreign_parser, base")
    foreign_slot = 'extern "C" int* other_slot() noexcept;\n'
    yield "foreign-slot", header[:start] + foreign_slot + snippet.replace("cx_errno_location()", "other_slot()")
    for idx, (old, new) in enumerate((
        ("input.c_str()", "input.data()"),
        ("char* end = nullptr", "char* end = (char*)start"),
        ("saved = *slot", "saved = 0"),
        ("*slot = 0", "*slot = 1"),
        ("*slot = 0", "*cx_errno_location() = 0"),
        ("parser(start, &end", "parser(start+1, &end"),
        ("parser(start, &end", "parser(start, nullptr"),
        ("&end, args...", "&end, (args + 1)..."),
        ("error = *slot", "error = saved"),
        ("if (!error)", "if (error)"),
        ("*slot = saved", "*slot = error"),
        ("end == start", "end != start"),
        ("invalid_argument(name)", "out_of_range(name)"),
        ("invalid_argument(name)", "invalid_argument(start)"),
        ("error == CX_ERANGE", "error != CX_ERANGE"),
        ("error == CX_ERANGE", "error == CX_EDOM"),
        ("error == CX_ERANGE", "error == 34"),
        ("out_of_range(name)", "invalid_argument(name)"),
        ("is_same<Result,int>", "is_same<Result,long>"),
        ("value < -", "value <= -"),
        ("- 1L ||", "- 2L ||"),
        ("1L || value", "1L && value"),
        ("value > __INT_MAX__", "value >= __INT_MAX__"),
        ("__INT_MAX__) throw std::out_of_range(name)", "__INT_MAX__) throw std::out_of_range(start)"),
        ("if (position)", "if (!position)"),
        ("end - start", "start - end"),
        ("end - start", "end - start + 1"),
        ("static_cast<Result>(value)", "static_cast<Result>(error)"),
        ("int base = 10", "int base = 16"),
        ('"stoi", s, pos', '"stol", s, pos'),
        ('"stol", s, pos', '"stol", s, nullptr'),
        ("s, pos, strtol, base", "s, pos, ::strtol, base"),
        ("s, pos, strtol, base", "s, pos, strtoll, base"),
        ("s, pos, strtoll, base", "s, pos, strtoll, 8"),
        ("s, pos, strtoul, base", "s, pos, strtoull, base"),
        ("s, pos, strtoull, base", "s, pos, strtoul, base"),
        ("s, pos, strtof)", "s, pos, strtod)"),
        ("s, pos, strtod)", "s, pos, strtold)"),
        ("s, pos, strtold)", "s, pos, strtof)"),
    )):
        require(old in snippet, old)
        yield f"parse-{idx:02}", header[:start] + snippet.replace(old, new, 1)


def uses():
    for name in ENTRY:
        yield name + "-caller", "inline auto caller(const std::string& s){return std::" + name + "(s);}" + MAIN
    for i, body in enumerate((
        "return &std::stoi;", "return &strtol;", "return &std::strtoull;", "return &cx_errno_location;",
        'return std::invalid_argument("x");', 'return std::out_of_range("x");',
        "return s.c_str();",
        'return cx::rt::native_string_number_detail::parse<int>("stoi",s,nullptr,strtol,10);',
        'return cx::rt::native_string_number_detail::parse<double>("stod",s,nullptr,strtod);',
        'return cx::rt::native_string_number_detail::parse<short>("extra",s,nullptr,strtol,10);',
    )):
        yield f"extra-{i:02}", "inline auto caller(const std::string& s){" + body + "}" + MAIN
    yield "used", 'int main(){return std::stoi(std::string("42"));}'


def main():
    check = StrictCheck(__doc__)
    if check.sysroot:
        folder = check.sysroot / "usr/lib/cxc/freestanding-string/include/cx"
    else:
        check.base += ["-ffreestanding"]
        for directory in sorted((ROOT / "sdk/native-minimal").glob("freestanding-*/include")):
            check.base += ["-I", directory]
        folder = check.headers / "cx"
    header = folder / "native_char_string.hpp"
    source = header.read_text()
    baseline, _, _ = check.compile_source("baseline", MAIN)
    verify(check, baseline, "actual", "#include <string>\n", [header], full=True)
    alternate = check.work / "renamed.hpp"
    alternate.write_text(renamed(source))
    verify(check, baseline, "renamed", '#include "renamed.hpp"\n', [], [alternate], True)
    count = 0
    for label, code in variants(source):
        (check.work / f"{label}.hpp").write_text(code)
        reject(check, label, f'#include "{label}.hpp"\n' + MAIN)
        count += 1
    for label, code in uses():
        reject(check, label, "#include <string>\n" + code)
        count += 1
    print("2 parser graphs and", count, "ordinary-compiled Strict refusals")


if __name__ == "__main__":
    main()
