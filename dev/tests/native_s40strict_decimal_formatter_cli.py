#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Reconcile the capacity-dependent formatter fields, nested method bindings and sink graph."""
import re
from pathlib import Path

from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf
from native_s40strict_decimal_digits_cli import digits
from native_s40strict_view_writer_cli import inputs


def selected(headers: Path):
    # Extract exact declarations through the two capacity layers. The
    # other methods of the spelling class require independent evidence.
    _, cells = digits(headers)
    blocks, use = inputs(headers)
    text = (headers / "cx/decimal_representation.hpp").read_text()
    first = text.index("template<size_t Capacity>\nstruct basic_representation")
    fields = text[first:text.index("constexpr size_t length()", first)]
    start = text.index("template<class Out>", first)
    emit = text[start:text.index("template<class T>\n\tconstexpr void hex", start)]
    aliases = text[text.index("using representation = basic_representation"):text.index("} // namespace")]
    decl = cells + blocks.rsplit("}", 1)[0] + fields + emit + "};\n" + aliases + "}\n"
    root = use.replace("std::size_t count", "const cx::detail::fp::representation& body")
    return decl, root.replace("cx::detail::fp::zeros(copy,count);", "body.emit(copy);")


def controls(decl, root):
    for name, old, new in (
        ("independent", "digits<Capacity> mant", "digits<792> mant"),
        ("next", "digits<Capacity> mant", "digits<Capacity+1> mant"),
        ("smaller", "basic_representation<792>", "basic_representation<21>"),
        ("duplicate", "basic_representation<11520>", "basic_representation<792>"),
        ("outer-default", "Capacity>\nstruct basic", "Capacity=21>\nstruct basic"),
        ("outer-packed", "struct basic_representation", "struct __attribute__((packed)) basic_representation"),
        ("different-default", "mark = 0", "mark = 1"),
        ("extra-field", "int exponent = 0", "int tag = 1; int exponent = 0"),
        ("count", "mant.count - begin", "mant.point - begin"),
        ("wrong-scale", "places - leading - size", "places - leading"),
        ("cursor", "text[--i]", "text[i--]"),
        ("extra-edge", "zeros(out, leading);", "zeros(out, leading); zeros(out, leading);"),
        ("invoke", "int point = mant.point;", "int point = mant.up(0);"),
        ("narrow-body", "emit(Out& out)", "emit(Out out)"),
        ("shadow", "class Out>\n\tconstexpr void emit", "class Out=int>\n\tconstexpr void emit"),
    ):
        require(old in decl, name)
        yield name, decl.replace(old, new) + root + MAIN
    for name, code in (
        ("address", "auto ptr=&usage::append;"),
        ("instantiate", "template struct cx::detail::fp::basic_representation<792>;"),
        ("extern", "extern template struct cx::detail::fp::basic_representation<792>;"),
        ("extra", "using word=cx::detail::fp::basic_representation<792>;"),
        ("other", "using word=cx::detail::fp::basic_representation<32>;"),
        ("other-layout", "static_assert(sizeof(cx::detail::fp::extended_representation)>11520);"),
        ("use", "void f(char* p,const cx::detail::fp::representation& d){ usage::append(p,d); }"),
        ("other-method", "struct Sink{void operator()(std::string_view){}};"
                         "auto method=&cx::detail::fp::representation::emit<Sink>;"),
    ):
        yield name, decl + root + code + MAIN
    yield "active", decl + root + "int main(){char b[32];cx::detail::fp::representation r;usage::append(b,r);return 42;}"


def main():
    check = StrictCheck(__doc__)
    headers = check.headers
    if check.sysroot:
        headers = check.sysroot / "usr/lib/cxc/freestanding-string/include"
    else:
        check.base += ["-ffreestanding", "-I", ROOT / "sdk/native-minimal/freestanding-headers/include"]
    decl, root = selected(headers)
    big = root.replace("::representation", "::extended_representation").replace("append", "wide")
    three = decl + root + root.replace("append", "again") + big
    renamed = three
    for i, old in enumerate(("fp", "Capacity", "digits", "text", "point", "count", "full", "x87_full",
                             "basic_representation", "representation", "extended_representation", "emit", "zeros",
                             "Out", "mant", "mark", "append", "copy", "body")):
        renamed = re.sub(r"\b" + old + r"\b", "label" + str(i), renamed)
    baseline, _, _ = check.compile_source("baseline", MAIN)
    machine = Elf(baseline.read_bytes()).function("main", 1)
    for name, source, copies in (("deferred", decl, 0), ("short", decl + root, 1), ("wide", decl + big, 1),
                                 ("shared", three, 3), ("renamed", renamed, 3)):
        obj, summary, _ = check.compile_source(name, source + MAIN)
        methods = 14 + 4 * copies if copies else 0
        elf = Elf(obj.read_bytes())
        require(summary.get("dormantViewMethods", 0) == summary.get("dormantViewAbsent", 0) == methods
                and summary.get("dormantViewFailureCalls", 0) == int(bool(copies))
                and summary.get("dormantDecimalMethods", 0) == 0
                and summary["constantValueChecks"] == copies
                and all(summary[k] == 1 for k in ("functions", "sourceFunctionsChecked", "runtimeFunctionChecks",
                                                  "machineFunctions", "abiFunctions"))
                and all(summary[k] == 0 for k in ("runtimeCallChecks", "constantCallChecks"))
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
    check.compile_source("group", three + MAIN, "", prior)
    print("5 formatter checks,", len(negatives), "ordinary-compiled refusals and group refusal")


if __name__ == "__main__":
    main()
