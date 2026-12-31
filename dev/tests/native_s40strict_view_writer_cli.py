#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check a dormant fixed-block writer, its nested view graph and captured byte cursor."""
import re
from pathlib import Path

from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf


def inputs(headers: Path):
    # Exercise the installed declarations as written. This selected-template
    # test does not qualify other templates in the containing headers.
    fp = (headers / "cx/decimal_representation.hpp").read_text()
    owner = (headers / "cx/native_char_string.hpp").read_text()
    first = fp.index("template<class Out>\nconstexpr void zeros(")
    zero = fp[first:fp.index("\n}", first)+2]
    start = owner.index("auto copy=[&](std::string_view piece)")
    callback = owner[start:owner.index("};", start)+2]
    decl = ("#include <string_view>\nnamespace cx::detail::fp {\nusing std::size_t;\n"
            "using std::string_view;\n" + zero + "\n}\n")
    root = ("namespace usage {\ninline void append(char* next,std::size_t count){\n"
            + callback + "\ncx::detail::fp::zeros(copy,count);\n}\n}\n")
    return decl, root


def negatives(decl: str, root: str):
    block = '"'+('0' * 64)+'"'
    for label, old, new in (
        ("empty", block, '""'),
        ("early-zero", block, r'"a\0b"'),
        ("wrong-storage", "constexpr string_view", "static constexpr string_view"),
        ("wrong-qualifier", "constexpr string_view", "const string_view"),
        ("wrong-test", "count >= block.size()", "count > block.size()"),
        ("step", "count -= block.size()", "count -= 1"),
        ("stop", "if (count)", "if (!count)"),
        ("range", "block.substr(0, count)", "block.substr(1, count)"),
        ("drop", "out(block);", "(void)block;"),
        ("non-progress", "block.size()", "block.max_size()"),
        ("twice", "out(block);", "out(block);out(block);"),
        ("escape", "out(block);", "use(block);out(block);"),
        ("other-sink", "out(block);", "Out copy(out);copy(block);"),
        ("template-extern", "constexpr void zeros", "void zeros"),
        ("template-copy", "Out& out", "Out out"),
    ):
        require(old in decl, label)
        src = decl.replace(old, new)
        if label == "escape":
            src = src.replace("template<class Out>", "void use(string_view); template<class Out>")
        yield label, src + root + MAIN
    for label, old, new in (
        ("emitted", "inline ", ""),
        ("used", "inline ", "__attribute__((used)) inline "),
        ("lambda-copy", "[&](std::string_view piece)", "[=](std::string_view piece) mutable"),
        ("named", "[&]", "[&next]"),
        ("other-element", "char byte:", "int byte:"),
        ("other-source", "byte:piece", "byte:std::string_view()"),
        ("no-increment", "*next++=byte", "*next=byte"),
        ("pre-increment", "*next++=byte", "*++next=byte"),
        ("other-byte", "*next++=byte", "*next++='x'"),
        ("call-after", "zeros(copy,count);", "zeros(copy,count);copy(std::string_view());"),
        ("extra-use", "zeros(copy,count);", "zeros(copy,count);cx::detail::fp::zeros(copy,count);"),
        ("other-count", "zeros(copy,count);", "zeros(copy,count+1);"),
        ("narrow-count", "std::size_t count", "unsigned count"),
    ):
        require(old in root, label)
        yield label, decl + root.replace(old, new) + MAIN
    sink = "struct Sink { void operator()(std::string_view){} };\n"
    for label, code in (
        ("root-address", "auto ptr=&usage::append;"),
        ("read-address", "auto ptr=&std::string_view::begin;"),
        ("external-sink", sink + "void fun(Sink& out){cx::detail::fp::zeros(out,4);}"),
        ("explicit", sink + "template void cx::detail::fp::zeros<Sink>(Sink&,std::size_t);"),
        ("extern", sink + "extern template void cx::detail::fp::zeros<Sink>(Sink&,std::size_t);"),
        ("unevaluated", sink + "static_assert(sizeof(&cx::detail::fp::zeros<Sink>)>0);"),
        ("late", "void use(char* data){usage::append(data,129);}"),
    ):
        yield label, decl + root + code + MAIN
    yield "execution", decl + root + "int main(){char bytes[129];usage::append(bytes,129);return 42;}\n"


def main():
    check = StrictCheck(__doc__)
    headers = public = check.headers
    if check.sysroot:
        headers = check.sysroot / "usr/lib/cxc/freestanding-string/include"
    else:
        public = ROOT / "sdk/native-minimal/freestanding-headers/include"
        check.base += ["-ffreestanding", "-I", public]
    decl, root = inputs(headers)
    family = decl + root
    renamed = family.replace("0"*64, "abc")
    for i, old in enumerate(("fp", "zeros", "Out", "out", "block", "count", "append", "copy", "next", "piece", "byte")):
        renamed = re.sub(r"\b" + old + r"\b", "id" + str(i), renamed)
    baseline, _, _ = check.compile_source("baseline", MAIN)
    machine = Elf(baseline.read_bytes()).function("main", 1)
    for name, body, copies in (("deferred", decl, 0), ("actual", family, 1), ("renamed", renamed, 1),
                               ("three", family + root.replace("append", "pad") + root.replace("append", "fill"), 3)):
        obj, summary, _ = check.compile_source(name, body + MAIN, required=[
            public / "string_view", check.headers / "cx/native_string_view.hpp"])
        elf = Elf(obj.read_bytes())
        methods = 14 + 3 * copies if copies else 0
        require(summary.get("dormantViewMethods", 0) == summary.get("dormantViewAbsent", 0) == methods
                and summary.get("dormantViewFailureCalls", 0) == int(bool(copies))
                and summary["constantValueChecks"] == copies
                and summary["unusedNoreturnAbsent"] == summary["unusedNoreturnDeclarations"] == 1
                and all(summary[k] == 1 for k in ("functions", "sourceFunctionsChecked", "runtimeFunctionChecks",
                                                  "machineFunctions", "abiFunctions"))
                and all(summary[k] == 0 for k in ("runtimeCallChecks", "constantCallChecks"))
                and exact_body(machine, elf.function("main", 1)) and physical_elf(obj, summary)
                and [row["symbol"] for row in elf.syms if row["symbol"]] == ["main"], name)
        check.link_and_run(name, obj)
    negative = list(negatives(decl, root))
    for name, body in negative:
        path = check.work / f"{name}.cpp"
        path.write_text(body)
        check.run(name + "-ordinary", [*check.base, "-c", path, "-o", path.with_suffix(".ordinary.o")], 0)
        check.compile_source(name, path, "")
    prior = check.work / "prior.cpp"
    prior.write_text("int prior(){return 1;}\n")
    check.compile_source("group", family + MAIN, "", prior)
    print("4 dormant view writer checks,", len(negative), "ordinary-compiled refusals and group refusal")


if __name__ == "__main__":
    main()
