#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Observe the floating layout selector without admitting an actual floating conversion."""
import re

from native_s40_check import ROOT, require
from native_s40_strict_check import StrictCheck
from native_s40strict_decimal_rounding_cli import positive, reject
from native_s40strict_dispatch_tag_cli import MAIN


def main():
    check = StrictCheck(__doc__)
    folder = check.sysroot / "usr/lib/cxc/freestanding-string/include" if check.sysroot else check.headers
    if not check.sysroot:
        check.base += ["-ffreestanding", "-I", ROOT / "sdk/native-minimal/freestanding-headers/include"]
    header = (folder / "cx/decimal_representation.hpp").read_text()
    source = header[:header.index("template<size_t Capacity>")].replace("#pragma once", "").replace(
        '#include "decimal_digits_core.hpp"', "#include <cx/decimal_digits_core.hpp>") + "}\n"
    altered = re.sub(r"\b(T|bits|binary|fraction|bias|implicit|sign|infinity|raw|negative|magnitude|"
                     r"exponent|finite|mantissa|scale|value)\b", r"test_\1", source)
    positive(check, "projection", source, 6)
    positive(check, "renamed", altered, 6)
    changed = (
        ("sizeof(T) == 4", "sizeof(T) == 8"), ("4, uint32_t, uint64_t", "4, uint64_t, uint32_t"),
        ("float> ||", "double> ||"), ("double>) &&", "float>) &&"),
        ("::is_iec559", "::is_specialized"), ("::radix == 2", "::radix == 3"),
        ("::digits - 1", "::digits - 2"), ("::max_exponent - 1", "::min_exponent - 1"),
        ("<< fraction()", "<< bias()"), ("8 * sizeof(T)", "4 * sizeof(T)"),
        ("sign() - implicit", "sign() + implicit"), ("bits raw;", "bits raw = {};"),
        ("explicit binary", "binary"), ("std::bit_cast<bits>(value)", "bits(value)"),
        ("<bits>(value)", "<bits>(-value)"), ("& sign()", "| sign()"),
        ("~sign()", "sign()"), (">> fraction()", ">> bias()"),
        ("< infinity()", "<= infinity()"), ("implicit() - 1", "implicit() + 1"),
        ("? implicit() : 0", "? implicit() : 1"), ("? exponent() : 1", "? exponent() : 0"),
        ("- bias() -", "+ bias() -"), ("constexpr int scale()", "constexpr long scale()"),
        ("bits magnitude() const", "bits magnitude()"), ("int exponent() const", "int exponent() const noexcept"),
    )
    for old, _ in changed:
        require(source.count(old) == 1, old)
    for i, (old, new) in enumerate(changed):
        reject(check, f"changed-{i}", source.replace(old, new) + MAIN)
    uses = (
        "using B = cx::detail::fp::binary<float>;",
        "using B = cx::detail::fp::binary<long double>;",
        "auto fp = &cx::detail::fp::binary<double>::scale;",
        "auto access = &cx::detail::fp::binary<float>::raw;",
        "inline bool test(double x){return cx::detail::fp::binary<double>(x).negative();}",
        "template<class U> constexpr bool test(){return std::is_same_v<U,double>;}",
    )
    for i, suffix in enumerate(uses):
        reject(check, f"selection-{i}", source + suffix + MAIN)
    print("2 binary selectors,", len(uses) + len(changed), "ordinary-compiled refusals")


if __name__ == "__main__":
    main()
