#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Verify the three dormant representation readers, including both x87 branches."""
import re

from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf
from native_s40_strict_check import StrictCheck
from native_s40strict_decimal_rounding_cli import reject
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf
from native_self_bootstrap import checked_float_predicates


def positive(check, name, code):
    obj, proof, _ = check.compile_source(name, code + MAIN)
    fields = ("dormantFloatFunctions", "dormantFloatEdges", "dormantFloatAbsent")
    require(checked_float_predicates(proof) and tuple(proof[k] for k in fields) == (19, 18, 19) and
            proof["functions"] == proof["machineFunctions"] == 1 and
            proof["runtimeCallChecks"] == proof["constantCallChecks"] == 0 and
            [r["symbol"] for r in Elf(obj.read_bytes()).syms if r["symbol"]] == ["main"] and
            physical_elf(obj, proof), name)
    for field in fields:
        require(not checked_float_predicates({k: v for k, v in proof.items() if k != field}), field)
        for v in (0, proof[field] - 1, float(proof[field]), True):
            require(not checked_float_predicates({**proof, field: v}), field)
    for field in ("dormantFloatExtra", "emptyTranslationUnit"):
        require(not checked_float_predicates({**proof, field: True}), field)
    check.link_and_run(name, obj)


def main():
    check = StrictCheck(__doc__)
    if not check.sysroot:
        check.base += ["-ffreestanding", "-I", ROOT / "sdk/native-minimal/freestanding-headers/include"]
    source = (check.headers / "cx/native_floating_classification.hpp").read_text().replace("#pragma once", "")
    altered = re.sub(r"\b(native_float_detail|u32|u64|bits|value|extended_bits|result|raw|significand|"
                     r"sign_exponent|x|m|b|e|isnan|isinf|isfinite|isnormal|signbit)\b", r"alt_\1", source)
    positive(check, "installed", "#include <cx/native_floating_classification.hpp>\n")
    positive(check, "renamed", altered)
    changes = (
        ("u32,value", "u32,-value"), ("u64,value", "u64,0.5"),
        ("u64 significand;", "u64 significand = 1;"), ("unsigned short sign_exponent", "short sign_exponent"),
        ("result{}", "result{1,2}"), ("&value", "&result"),
        ("raw,8", "raw,7"), ("raw+8,2", "raw+6,2"), ("raw+8,2", "raw+8,1"),
        ("&result.significand,raw", "&result.sign_exponent,raw"),
        ("std::memcpy", "std::memmove"), ("return result", "return {}"),
        ("0x00800000u", "0x00800001u"), ("0x7ff0000000000000ul", "0x7ff0000000000001ul"),
        ("0x80000000u", "0x40000000u"), ("&~U(S)", "&U(S)"), ("bits(x)&U(S)", "bits(-x)&U(S)"),
        (">U(I)", ">=U(I)"), ("==U(I)", "!=U(I)"), ("<U(I)", "<=U(I)"),
        ("m>=U(N)", "m>U(N)"), ("&&m", "||m"), ("!=U(0)", "==U(0)"),
        ("if consteval", "if !consteval"), ("__builtin_isnan(x)", "__builtin_isinf(x)"),
        ("__builtin_signbit(x)", "__builtin_signbit(-x)"), ("__builtin_isfinite(x)!=0", "__builtin_isfinite(x)==0"),
        ("0x7fff)==0x7fff", "0x7ffe)==0x7fff"), ("0x8000000000000000ul;", "0x8000000000000001ul;"),
        ("e!=0&&", "e!=1&&"), ("&0x8000)", "&0x4000)"), ("b.significand!=", "b.significand=="),
        ("constexpr bool isinf(T", "inline bool isinf(T"),
    )
    for i, (old, new) in enumerate(changes):
        require(old in source, old)
        reject(check, f"change-{i}", source.replace(old, new, 1) + MAIN)
    uses = (
        "inline bool consumer(float v) { return std::isfinite(v); }",
        "inline bool consumer(long double v) { return std::isnormal(v); }",
        "inline auto other(double v) { return cx::rt::native_float_detail::bits(v); }",
        "inline auto other(long double v) { return cx::rt::native_float_detail::bits(v); }",
        "auto p = static_cast<bool(*)(double) noexcept>(&std::signbit);",
        "cx::rt::native_float_detail::extended_bits extra{};",
    )
    for i, suffix in enumerate(uses):
        reject(check, f"extra-{i}", source + suffix + MAIN)
    print("2 floating classification units,", len(changes) + len(uses), "ordinary-compiled refusals")


if __name__ == "__main__":
    main()
