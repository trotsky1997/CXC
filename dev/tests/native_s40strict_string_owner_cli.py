#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check narrow string declarations, their shared requests and absence from Linux ELF."""
import json
import re

from native_s40_check import ROOT, require
from native_s40_strict_check import StrictCheck
from native_s40strict_decimal_rounding_cli import reject
from native_s40strict_dispatch_tag_cli import MAIN
from native_s40strict_string_access_cli import verify
from native_self_bootstrap import checked_string_declarations


FIELDS = {"dormantStringFunctions": 150, "dormantStringLimits": 2, "dormantStringEdges": 325,
          "dormantStringIncoming": 273, "dormantStringRoots": 24, "dormantStringAbsent": 152}


def evidence(proof):
    require(checked_string_declarations(proof), "missing owner graph")
    require({k: v for k, v in proof.items() if k.startswith("dormantString")} == FIELDS, "owner counts")
    require(not checked_string_declarations({**proof, "dormantStringExtra": 1}), "unrecognized evidence")
    require(not checked_string_declarations({k: v for k, v in proof.items() if k not in FIELDS}), "omitted family")
    for key in (*FIELDS, "dormantFloatFunctions", "dormantFloatAbsent", "dormantDecimalMethods",
                "dormantViewMethods", "dormantThrowAbsent", "inlineStorageClasses", "inlineStorageAbsent"):
        require(not checked_string_declarations({k: v for k, v in proof.items() if k != key}), key)
        for value in (True, 0, float(proof[key]), -1):
            require(not checked_string_declarations({**proof, key: value}), key)
        if key in FIELDS:
            require(not checked_string_declarations({**proof, key: proof[key] + 1}), key)


def mutations(header):
    for name, old, new in (
        ("limit", "__PTRDIFF_MAX__) - 64", "__PTRDIFF_MAX__) - 63"),
        ("npos", "npos = static_cast<size_type>(-1)", "npos = static_cast<size_type>(-2)"),
        ("access", "private:\n    friend struct", "public:\n    friend struct"),
        ("field", "storage_;\n    static void require", "storage_; int more;\n    static void require"),
        ("added", "static void require", "void extra(){} static void require"),
        ("exception", "get_allocator() const noexcept", "get_allocator() const"),
        ("virtual", "size_type length() const", "virtual size_type length() const"),
        ("default", "size_type position=0,size_type count=npos", "size_type position=1,size_type count=npos"),
        ("assign", "return assign(1,value);", "return append(1,value);"),
        ("repeat", "return storage_.capacity();", "return (storage_.capacity(),storage_.capacity());"),
        ("switch", "return storage_.capacity();", "return storage_.size();"),
        ("coalesced", "return storage_.size();", "return storage_.size()+storage_.size();"),
        ("bypass", "return storage_.empty();", "return !size();"),
        ("reader", "return storage_.c_str();", "return storage_.data();"),
        ("omitted", "return size();", "return 0;"),
        ("throw", "if (!valid) __builtin_trap();", "if (!valid) cx::rt::native_char_allocation_failure();"),
        ("ctor", "allocator_type& allocator = allocator_type()", "allocator_type& allocator = {}"),
    ):
        require(old in header, name)
        yield name, header.replace(old, new, 1)


def external():
    for i, stmt in enumerate((
        "return s.size();", "return s.length();", "return s.data();",
        "return s.c_str();", "return s.get_allocator();", "return s.substr();",
        "return s.compare(s);", "return s.find_first_of('c');", "return std::string(s);",
        "return std::string(4,'a');", "return std::allocator<char>();",
        "return std::invalid_argument(s.c_str());",
        "return std::out_of_range(s.c_str());",
        "cx::rt::native_char_allocation_failure();",
    )):
        yield f"client-{i}", "inline auto extra(const std::string& s){" + stmt + "}"
    yield "extra-char", "using Extra=std::basic_string<char>;"
    yield "extra-wide", "using Extra=std::allocator<wchar_t>;"
    yield "address", "inline auto extra(){return &std::string::size;}"
    yield "static", "std::string local;"
    yield "pointer", "inline auto extra(){return &std::string::npos;}"
    yield "temporary", "inline void extra(){std::string x; x.clear();}"


def main():
    check = StrictCheck(__doc__)
    if check.sysroot:
        folder = check.sysroot / "usr/lib/cxc/freestanding-string/include/cx"
    else:
        check.base += ["-ffreestanding"]
        for directory in sorted((ROOT / "sdk/native-minimal").glob("freestanding-*/include")):
            check.base += ["-I", directory]
        folder = check.headers / "cx"
    source = folder / "native_char_string.hpp"
    header = source.read_text()
    baseline, proof, _ = check.compile_source("baseline", MAIN)
    require(checked_string_declarations(proof) and not any(k in proof for k in FIELDS), "baseline")
    alternate = check.work / "other.hpp"
    alternate.write_text(re.sub(r"\b(native_limit|storage_|checked_length)\b", r"other_\1", header))
    for order in ("s", "es", "si", "is", "sm", "ms", "imsp", "asp", "r"):
        mapping = dict(s="string", i="iosfwd", m="memory", p="span", a="algorithm",
                       e="cx/native_stdexcept_abi.hpp")
        body = ('#include "other.hpp"\n' if order == "r" else
                "".join(f"#include <{mapping[ch]}>\n" for ch in order))
        verify(check, baseline, order, body, [] if order == "r" else [source],
               [alternate] if order == "r" else [], True)
        rows = (check.work / (order + ".safety.jsonl")).read_text().splitlines()
        evidence(json.loads(rows[-1]))
    count = 0
    for name, changed in mutations(header):
        (check.work / (name + ".hpp")).write_text(changed)
        reject(check, name, f'#include "{name}.hpp"\n' + MAIN)
        count += 1
    for name, snippet in external():
        reject(check, name, "#include <iosfwd>\n#include <string>\n" + snippet + "\n" + MAIN)
        count += 1
    print("9 owner closures and", count, "ordinary-compiled Strict refusals")


if __name__ == "__main__":
    main()
