#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Reconcile real decimal expansion templates with unissued code and closed calls."""
import re

from native_s40_check import require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40strict_decimal_digits_cli import projection
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf
from native_self_bootstrap import checked_decimal_methods

HEADER = "#include <cx/decimal_digits_core.hpp>\n"


def controls(source):
    cut = source.index("template<size_t Capacity>\nconstexpr void expand_binary")
    prefix, body = source[:cut], source[cut:]
    for i, (old, new) in enumerate((
        ("uint32_t high = 0", "uint32_t high = 1"), ("int power,", "long power,"),
        ("if (!m && !high)", "if (!m || !high)"), ("power < 0 &&", "power <= 0 &&"),
        ("shift < -power", "shift <= -power"), ("m & 1", "m & 2"), ("m >>= 1", "m >>= 2"),
        ("power += shift", "power -= shift"), ("= 1000000000;", "= 100000000;"),
        ("Capacity / 9", "Capacity / 8"), ("Capacity / 9]{}", "Capacity / 9]"),
        ("int used = 0", "int used = 1"), ("high > 3", "high > 4"),
        ("Capacity != 11520", "Capacity != 792"), ("__builtin_trap();", "return;"),
        ("uint64_t(high) << 32", "uint64_t(high) << 31"), ("m >> 32", "m >> 33"),
        ("prefix % base", "prefix / base"), ("| uint32_t(m)", "| uint32_t(high)"),
        ("tail % base", "tail / base"), ("tail / base", "tail % base"),
        ("used++]", "++used]"), ("while (m)", "while (high)"), ("m /= base", "m %= base"),
        ("? -power : 0", "? power : 0"), ("power >= 29", "power >= 30"),
        ("1u << 29", "1 << 29"), ("power -= 29", "power -= 28"),
        ("1u << power", "1u >> power"), ("power <= -12", "power < -12"),
        ("244140625", "244140626"), ("power += 12", "power -= 12"),
        ("factor *= 5", "factor *= 4"), ("++power;", "--power;"), ("carry = 0", "carry = 1"),
        ("i < used", "i <= used"), ("factor + carry", "factor - carry"),
        ("value % base", "value / base"), ("carry = value /", "carry = value %"),
        ("uint32_t(carry)", "uint32_t(m)"), ("i--;)", "--i;)"),
        ("divisor = 100000000", "divisor = 10000000"), ("value < divisor", "value <= divisor"),
        ("text[n++]", "text[++n]"), ("char('0' +", "char('1' +"), ("value %= divisor", "value /= divisor"),
        ("out.count = n", "out.count = used"), ("n - decimals", "n + decimals"),
        ("out.trim();", "out.trim(); out.trim();"), ("out.trim();", "out.round(1);"),
        ("expand_binary(out, m, power);", "expand_binary(out, m, power, 0);"),
        ("expand_binary(out, m, power);", "expand_binary(out, power, m);"),
        ("expand_x87(x87_full&", "expand_x87(full&"),
        ("constexpr void expand(", "__attribute__((used)) constexpr void expand("),
    )):
        require(old in body, old)
        yield f"change-{i}", prefix + body.replace(old, new, 1) + MAIN
    for i, extra in enumerate((
        "auto p = &cx::detail::fp::expand;",
        "auto p = &cx::detail::fp::expand_binary<792>;",
        "void touch(cx::detail::fp::full& x){cx::detail::fp::expand(x,1,2);}",
        "inline void touch(cx::detail::fp::full& x){cx::detail::fp::expand_binary(x,1,2);}",
        "using X = cx::detail::fp::digits<792>;",
    )):
        yield f"demand-{i}", HEADER + extra + MAIN


def main():
    check = StrictCheck(__doc__)
    folder = check.sysroot / "usr/lib/cxc/freestanding-string/include" if check.sysroot else check.headers
    header = folder / "cx/decimal_digits_core.hpp"
    source = header.read_text().replace("#pragma once", "")
    renamed = source
    for i, name in enumerate(("detail", "fp", "digits", "text", "count", "point", "full", "x87_full", "Capacity",
                              "expand_binary", "expand", "expand_x87", "power", "m", "out", "high", "limb",
                              "base", "used", "carry", "i", "divisor", "trim", "value", "shift", "n")):
        renamed = re.sub(r"\b" + name + r"\b", "other_" + str(i), renamed)
    control, _, _ = check.compile_source("control", MAIN)
    machine = Elf(control.read_bytes()).function("main", 1)
    for name, text, count in (
        ("installed", HEADER, 6), ("renamed", renamed, 6),
        ("duplicate", HEADER + HEADER, 6), ("shared", HEADER + projection(action="trim()"), 7),
        ("coupled", "#include <bit>\n" + HEADER + projection(), 10),
    ):
        obj, proof, _ = check.compile_source(name, text + MAIN, required=(header,) if HEADER in text else ())
        elf = Elf(obj.read_bytes())
        require(checked_decimal_methods(proof) and proof["dormantDecimalMethods"] == proof["dormantDecimalAbsent"] == count
                and all(proof[k] == 1 for k in ("functions", "sourceFunctionsChecked", "machineFunctions", "abiFunctions"))
                and proof["runtimeCallChecks"] == proof["constantCallChecks"] == proof["abiCalls"] == 0
                and [r["symbol"] for r in elf.syms if r["symbol"]] == ["main"]
                and exact_body(machine, elf.function("main", 1)) and physical_elf(obj, proof), name)
        check.link_and_run(name, obj)
        if name == "installed":
            for key in ("dormantDecimalMethods", "dormantDecimalAbsent"):
                altered = proof.copy()
                del altered[key]
                require(not checked_decimal_methods(altered), key)
                for bad in (True, count - 1, count + 1, 0, -1, 4097):
                    altered[key] = bad
                    require(not checked_decimal_methods(altered), key)
            require(not checked_decimal_methods({**proof, "dormantDecimalExtra": 1}), "extra")
    negatives = list(controls(source))
    for name, text in negatives:
        path = check.work / f"{name}.cpp"
        path.write_text(text)
        check.run(name + "-ordinary", [*check.base, "-c", path, "-o", path.with_suffix(".ordinary.o")], 0)
        check.compile_source(name, path, "")
    prior = check.work / "prior.cpp"
    prior.write_text("int prior(){return 1;}\n")
    check.compile_source("group", HEADER + MAIN, "", prior)
    print("5 linked decimal expansions, 15 report controls,", len(negatives), "ordinary-positive and one group refusal")


if __name__ == "__main__":
    main()
