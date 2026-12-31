#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Verify the actual string-to-decimal call graph including each x87 transfer and lambda."""
import re

from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40strict_decimal_rounding_cli import reject
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf
from native_self_bootstrap import checked_float_predicates


def variants(header):
    start = header.index("template<class Body=")
    end = header.index("static bool try_copy(", start)
    source = header[start:end]
    for i, (old, new) in enumerate((
        ("const Body body(value)", "const Body body(value, cx::detail::fp::decimal_style::fixed, 6)"),
        ("body.length()+body.negative", "body.length()"),
        ("body.length()+body.negative", "body.length()+body.length()"),
        ("body.length()+body.negative", "body.length()+!body.negative"),
        ("body.length()+body.negative", "body.length()-body.negative"),
        (r"result(count,'\0')", "result(count,'1')"),
        (r"result(count,'\0')", r"result(count+1,'\0')"),
        ("next=result.data()", "next=result.data()+1"),
        ("if(body.negative)", "if(!body.negative)"),
        ("*next++='-'", "*next++='+'"),
        ("*next++='-'", "*++next='-'"),
        ("[&]", "[&next]"),
        ("for(char byte:piece)", "for(auto byte:piece)"),
        ("*next++=byte", "*next++='0'"),
        ("*next++=byte", "*++next=byte"),
        ("body.emit(copy);", "body.emit(copy);body.emit(copy);"),
        ("body.emit(copy);", "copy(std::string_view());body.emit(copy);"),
        ("return result;", "return std::string();"),
    )):
        require(source.count(old) == 1, old)
        yield f"mutated-{i:02}", header[:start] + source.replace(old, new) + header[end:]
    for i, (old, new) in enumerate((
        ("from_floating(value);", "from_floating(-value);"),
        ("from_floating(value);", "from_floating(static_cast<double>(value));"),
        ("::bits(value));", "::bits(-value));"),
    )):
        require(old in header, old)
        yield f"wrapper-{i}", header.replace(old, new, 1)


def uses():
    access = "cx::rt::native_char_string_access::from_floating"
    reader = "cx::rt::native_float_detail::bits"
    for kind in ("float", "double", "long double"):
        key = kind.replace(" ", "-")
        yield "client-" + key, f"inline auto outer({kind} x){{return std::to_string(x);}}" + MAIN
        arg = f"{reader}(x)" if kind == "long double" else "x"
        tag = "<cx::detail::fp::extended_representation>" if kind == "long double" else ""
        yield "inner-" + key, f"inline auto outer({kind} x){{return {access}{tag}({arg});}}" + MAIN
    yield "twice", f"inline void twice(float x){{{access}(x);{access}(x);}}" + MAIN
    yield "reader", f"inline auto extra(long double x){{return {reader}(x);}}" + MAIN
    yield "copy", "inline auto extra(const cx::rt::native_float_detail::extended_bits& x){return x;}" + MAIN
    yield "address", "inline auto extra(){return static_cast<std::string(*)(float)>(&std::to_string);}" + MAIN
    yield "live", "int main(){return std::to_string(42.0).size();}"


def check_counts(proof):
    fields = ("dormantFloatFunctions", "dormantFloatEdges", "dormantFloatAbsent")
    require(tuple(proof[k] for k in fields) == (20, 20, 20) and checked_float_predicates(proof), "x87 closure")
    for key in (*fields, "dormantDecimalMethods", "dormantDecimalAbsent", "dormantViewMethods", "dormantViewAbsent"):
        for value in (True, proof[key] - 1, float(proof[key])):
            require(not checked_float_predicates({**proof, key: value}), key)
        require(not checked_float_predicates({k: v for k, v in proof.items() if k != key}), key)
    for family, size in (("View", 8), ("Decimal", 46)):
        bad = {**proof, f"dormant{family}Methods": size, f"dormant{family}Absent": size}
        require(not checked_float_predicates(bad), family)


def main():
    check = StrictCheck(__doc__)
    if check.sysroot:
        folder = check.sysroot / "usr/lib/cxc/freestanding-string/include/cx"
    else:
        check.base += ["-ffreestanding"]
        for directory in sorted((ROOT / "sdk/native-minimal").glob("freestanding-*/include")):
            check.base += ["-I", directory]
        folder = check.headers / "cx"
    path = folder / "native_char_string.hpp"
    header = path.read_text()
    base, _, _ = check.compile_source("baseline", MAIN)
    renamed = re.sub(r"\bfrom_floating\b", "converted_number", header)
    renamed = re.sub(r"\bpiece\b", "part_bytes", renamed)
    require(renamed != header, "renamed source")
    local = check.work / "renamed.hpp"
    local.write_text(renamed)
    for label, code, project in (("actual", "#include <string>\n", []), ("renamed", '#include "renamed.hpp"\n', [local])):
        required = [check.headers / "cx/native_floating_classification.hpp", folder / "decimal_representation.hpp"]
        if not project:
            required.append(path)
        obj, proof, _ = check.compile_source(label, code + MAIN, required=required, project_headers=project)
        check_counts(proof)
        require(proof["runtimeCallChecks"] == 0 and proof["functions"] == proof["machineFunctions"] == 1 and
                exact_body(Elf(base.read_bytes()).function("main", 1), Elf(obj.read_bytes()).function("main", 1)) and
                physical_elf(obj, proof), label)
        check.link_and_run(label, obj)
    for label, variant in variants(header):
        (check.work / f"{label}.hpp").write_text(variant)
        reject(check, label, f'#include "{label}.hpp"\n' + MAIN)
    for label, use in uses():
        reject(check, label, "#include <string>\n" + use)
    print("Two typed closures,", len(list(variants(header))), "body changes and", len(list(uses())), "extra uses refused")


if __name__ == "__main__":
    main()
