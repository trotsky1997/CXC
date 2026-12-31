#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check the two deferred decimal formatters and the single early length call."""
import re

from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf


INCLUDE = "#include <cx/decimal_representation.hpp>\n"


def controls(source):
    # Only change the formatter itself. All of these inputs must still
    # compile in ordinary mode, including the dependent arms of the ctor.
    start = source.index("template<size_t Capacity>\nstruct basic_representation")
    prefix, record = source[:start], source[start:]
    for name, old, new in (
        ("raw-length", "size_t length() const", "size_t length()"),
        ("length-unit", "mant.point : 1", "mant.point : 0"),
        ("length-alternate", "places != 0 || alternate", "places != 0 || negative"),
        ("length-default", "exponent, mark == 'e' || mark == 'E'", "exponent"),
        ("extra-binding", "return size_t(mant", "int ignored=exp_length(2);return size_t(mant"),
        ("hex-arg", "hex(binary<T> x,", "hex(binary<float> x,"),
        ("hex-shadow", "binary<T>::fraction()", "binary<T>::bias()"),
        ("hex-signed", "bit_width(m)", "bit_width(precision)"),
        ("hex-half", "shift - 1", "shift + 1"),
        ("hex-halfway", "tail == half", "tail > half"),
        ("hex-step", "i >= 0; --i", "i > 0; --i"),
        ("hex-digit", "alphabet[m & 15]", "alphabet[m & 31]"),
        ("hex-alphabet", "0123456789ABCDEF", "0123456789ABCDFF"),
        ("hex-repeat", "mant.trim();", "mant.trim(); mant.trim();"),
        ("style-base", "class Format=decimal_style", "class Format=int"),
        ("style-alias", "using fmt = Format;", "using fmt = T;"),
        ("style-initial", "Format style = {}", "Format style = Format::general"),
        ("initial-precision", "precision = -1", "precision = -2"),
        ("initial-alternate", "alternate(alt)", "alternate(upper)"),
        ("capacity", "Capacity == 11520", "Capacity == 792"),
        ("raw-sign", "sign_exponent & 0x8000", "sign_exponent & 0x4000"),
        ("raw-word", "m = value.significand", "m = value.sign_exponent"),
        ("integer-bit", "uint64_t(1) << 63", "uint64_t(1) << 62"),
        ("adjacent", "exponent > 1 &&", "exponent > 2 &&"),
        ("decimal-limit", "max_digits10", "digits10"),
        ("binary-scale", "scale = x.scale()", "scale = x.exponent()"),
        ("binary-finite", "special = !x.finite()", "special = x.finite()"),
        ("style-case", "!special && style == fmt::hex", "!special && style == fmt::fixed"),
        ("special-output", '"NAN"', '"NaN"'),
        ("special-bound", "i < 3; ++i", "i <= 3; ++i"),
        ("special-sign", "alternate = false;", "negative = false;"),
        ("conversion", "expand_binary(mant, m, scale)", "expand_binary(mant, m, max_digits)"),
        ("shortest-arg", "m, scale, close, max_digits", "m, scale, nan, max_digits"),
        ("strip-digit", "mant.text[n - 1] == '9'", "mant.text[n] == '9'"),
        ("short-count", "while (n > 1", "while (n > 0"),
        ("style-cut", "point <= -4 || point", "point <= -3 || point"),
        ("early-arg", "exp_length(point - 1)", "exp_length(point + 1)"),
        ("early-default", "exp_length(point - 1)", "exp_length(point - 1, true)"),
        ("early-sequence", "exp_length(point - 1)", "(exp_length(point - 1), exp_length(point - 1))"),
        ("fixed-length", "point >= n", "point > n"),
        ("cut-order", "keep : keep, keep < 0", "keep : keep, keep <= 0"),
        ("signed-round", "static_cast<long long>(mant.point)", "static_cast<unsigned>(mant.point)"),
        ("round-shift", "static_cast<long long>(precision) + 1", "static_cast<long long>(precision) + 2"),
        ("precision-reset", "if (!precision)", "if (precision)"),
        ("scientific-point", "exponent = mant.point - 1", "exponent = mant.point"),
        ("alternate-width", "precision) - mant.point", "precision) + mant.point"),
        ("short-alias", "basic_representation<792>", "basic_representation<32>"),
        ("wide-alias", "basic_representation<11520>", "basic_representation<792>"),
    ):
        require(record.count(old) == 1, (name, old, record.count(old)))
        yield name, prefix + record.replace(old, new) + MAIN
    for name, code in (
        ("explicit", "template struct cx::detail::fp::basic_representation<792>;"),
        ("extern", "extern template struct cx::detail::fp::basic_representation<11520>;"),
        ("layout", "static_assert(sizeof(cx::detail::fp::representation)>792);"),
        ("alias", "using Alias=cx::detail::fp::basic_representation<792>;"),
        ("binary", "using Binary=cx::detail::fp::binary<double>;"),
        ("length-address", "auto ptr=&cx::detail::fp::representation::length;"),
        ("hex-address", "auto ptr=&cx::detail::fp::representation::hex<float>;"),
        ("unrelated-call", "inline int more(int n){return cx::detail::fp::exp_length(n);}"),
    ):
        yield name, INCLUDE + code + MAIN
    yield "runtime", INCLUDE + "int main(){return cx::detail::fp::exp_length(42);}"
    yield "construct", INCLUDE + "int main(){cx::detail::fp::representation r(0.5);return int(r.length());}"


def main():
    check = StrictCheck(__doc__)
    if check.sysroot:
        headers = check.sysroot / "usr/lib/cxc/freestanding-string/include/cx"
    else:
        check.base += ["-ffreestanding", "-I", ROOT / "sdk/native-minimal/freestanding-headers/include"]
        headers = check.headers / "cx"
    header = headers / "decimal_representation.hpp"
    core = headers / "decimal_digits_core.hpp"
    text = header.read_text().replace("#pragma once", "").replace(
        '#include "decimal_digits_core.hpp"', "#include <cx/decimal_digits_core.hpp>")
    controls_list = list(controls(text))
    renamed = re.sub(r"\b(basic_representation|representation|extended_representation|precision|"
                     r"upper|binary|hex|decimal_style|exp_length|shortest|length|mant|scientific)\b", r"r_\1", text)
    baseline, _, _ = check.compile_source("baseline", MAIN)
    machine = Elf(baseline.read_bytes()).function("main", 1)
    for name, source, files in (("production", INCLUDE, (header, core)), ("renamed", renamed, (core,))):
        obj, summary, _ = check.compile_source(name, source + MAIN, required=files)
        elf = Elf(obj.read_bytes())
        require(summary["dormantDecimalMethods"] == summary["dormantDecimalAbsent"] == 7
                and all(summary[k] == 1 for k in ("functions", "sourceFunctionsChecked", "runtimeFunctionChecks",
                                                  "machineFunctions", "abiFunctions"))
                and all(summary[k] == 0 for k in ("runtimeCallChecks", "constantCallChecks"))
                and exact_body(machine, elf.function("main", 1)) and physical_elf(obj, summary)
                and [row["symbol"] for row in elf.syms if row["symbol"]] == ["main"], name)
        check.link_and_run(name, obj)
    for name, source in controls_list:
        path = check.work / f"{name}.cpp"
        path.write_text(source)
        check.run(name + "-ordinary", [*check.base, "-c", path, "-o", path.with_suffix(".ordinary.o")], 0)
        check.compile_source(name, path, "")
    prior = check.work / "prior.cpp"
    prior.write_text("int prior(){return 1;}\n")
    check.compile_source("group", INCLUDE + MAIN, "", prior)
    print("2 formatter checks,", len(controls_list), "ordinary-compiled refusals and group refusal")


if __name__ == "__main__":
    main()
