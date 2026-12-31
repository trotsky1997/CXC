#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Prove the dormant decimal emitter and verify that its entire callback graph stays out of ELF."""
import re
from pathlib import Path

from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf
from native_s40strict_view_writer_cli import inputs


def formatter(headers: Path, capacity: int):
    # Exercise the original method template over the two concrete field
    # layouts. This does not qualify the numeric conversion constructors.
    decl, root = inputs(headers)
    core = (headers / "cx/decimal_digits_core.hpp").read_text()
    fp = (headers / "cx/decimal_representation.hpp").read_text()
    digits = core[core.index("struct digits"):core.index("constexpr void trim()")].replace("Capacity", str(capacity))
    outer = fp[fp.index("struct basic_representation"):fp.index("constexpr size_t length()")]
    emit = fp[fp.index("\ttemplate<class Out>"):fp.index("\ttemplate<class T>\n\tconstexpr void hex")]
    decl = (decl.rsplit("}", 1)[0] + digits + "};\n" + outer.replace("digits<Capacity>", "digits")
            + emit + "};\n}\n")
    root = root.replace("std::size_t count", "const cx::detail::fp::basic_representation& body")
    return decl, root.replace("cx::detail::fp::zeros(copy,count);", "body.emit(copy);")


def negatives(decl: str, root: str):
    for label, old, new in (
        ("wrong-capacity", "text[792]", "text[16385]"),
        ("extra-field", "int count = 1", "int tag = 1; int count = 1"),
        ("mutable", "int exponent", "mutable int exponent"),
        ("different-mark", "char mark", "signed char mark"),
        ("default-true", "negative = false", "negative = true"),
        ("shadow-field", "int actual = point", "int alternate = point"),
        ("missing-constexpr", "constexpr void emit", "void emit"),
        ("forced", "constexpr void emit", "__attribute__((used)) constexpr void emit"),
        ("other-sink", "emit(Out&", "emit(Out"),
        ("other-part", "point = mant.point;", "point = mant.count;"),
        ("inclusive", "point < mant.count", "point <= mant.count"),
        ("zero-skipped", "point <= 0", "point < 0"),
        ("embedded-zero", 'out("0")', r'out("0\0")'),
        ("other-data", "mant.text, size_t(actual)", "mant.text+1, size_t(actual)"),
        ("fewer", "point - actual", "point - actual - 1"),
        ("alternate", "places || alternate", "places || special"),
        ("opposite", "leading > places", "leading < places"),
        ("tail-negative", "mant.count - begin", "begin - mant.count"),
        ("extra-tail", "places - leading - size", "places - size"),
        ("different-start", "mant.text + begin", "mant.text + actual"),
        ("missing-check", "if (size)", "if (true)"),
        ("smaller", "text[6]", "text[4]"),
        ("bad-cursor", "size_t i = sizeof text", "size_t i = 1"),
        ("digit", "u % 10", "u % 11"),
        ("reverse", "text[--i]", "text[i--]"),
        ("division", "u /= 10", "u /= 1"),
        ("repeat", "while (u)", "while (!u)"),
        ("pad", "mark == 'e'", "mark == 'p'"),
        ("sign", "? '-' : '+'", "? '+' : '-'"),
        ("write", "text + i, sizeof(text)", "text + i + 1, sizeof(text)"),
        ("duplicate", 'out(".");', 'out("."); out(".");'),
        ("other-store", "out, leading", "out, places"),
        ("pad-escape", "zeros(out, leading);", "auto p=&zeros<Out>;p(out,leading);"),
    ):
        require(old in decl, label)
        body = decl.replace(old, new)
        if label == "shadow-field":
            body = body.replace("actual", "alternate")
        yield label, body + root + MAIN
    for label, old, new in (
        ("copy-arg", "& body", " body"),
        ("nonconst", "const cx", "cx"),
        ("duplicate-call", "body.emit(copy);", "body.emit(copy); body.emit(copy);"),
        ("extra-lambda", "body.emit(copy);", "copy(std::string_view()); body.emit(copy);"),
        ("output-escape", "*next++=byte", "*next=byte"),
    ):
        require(old in root, label)
        yield label, decl + root.replace(old, new) + MAIN
    yield "not-closed", decl + MAIN
    yield "root-address", decl + root + "auto action=&usage::append;" + MAIN
    yield "independent", (decl + root + "struct Other { void operator()(std::string_view){} };"
                          "void use(const cx::detail::fp::basic_representation& r,Other& s){ r.emit(s); }" + MAIN)
    yield "address", (decl + root + "struct Other { void operator()(std::string_view){} };"
                       "auto action=&cx::detail::fp::basic_representation::emit<Other>;" + MAIN)
    yield "runtime", (decl + root + "int main(){cx::detail::fp::basic_representation r; char buf[8];"
                      "usage::append(buf,r); return 42;}")


def main():
    check = StrictCheck(__doc__)
    headers = public = check.headers
    if check.sysroot:
        headers = check.sysroot / "usr/lib/cxc/freestanding-string/include"
    else:
        public = ROOT / "sdk/native-minimal/freestanding-headers/include"
        check.base += ["-ffreestanding", "-I", public]
    decl, root = formatter(headers, 792)
    family = decl + root
    large = "".join(formatter(headers, 11520))
    renamed = family
    for i, old in enumerate(("fp", "digits", "mant", "text", "basic_representation", "exponent", "point", "actual",
                             "places", "mark", "special", "alternate", "leading", "i", "u", "emit", "zeros", "Out",
                             "out", "append", "copy", "piece", "byte", "body")):
        renamed = re.sub(r"\b" + old + r"\b", "field" + str(i), renamed)
    baseline, _, _ = check.compile_source("baseline", MAIN)
    machine = Elf(baseline.read_bytes()).function("main", 1)
    for name, body, copies in (("decimal", family, 1), ("renamed", renamed, 1), ("big", large, 1),
                               ("three", family + root.replace("append", "pad") + root.replace("append", "fill"), 3)):
        obj, summary, _ = check.compile_source(name, body + MAIN, required=[
            public / "string_view", check.headers / "cx/native_string_view.hpp"])
        elf = Elf(obj.read_bytes())
        methods = 14 + 4 * copies
        require(summary["dormantViewMethods"] == summary["dormantViewAbsent"] == methods
                and summary["dormantViewFailureCalls"] == 1 and summary["constantValueChecks"] == copies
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
    print("4 dormant formatter checks,", len(negative), "ordinary-compiled refusals and group refusal")


if __name__ == "__main__":
    main()
