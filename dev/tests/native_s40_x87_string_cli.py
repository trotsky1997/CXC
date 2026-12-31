#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check selected Linux x87 std::to_string against exact Decimal intervals."""
import argparse
from decimal import Decimal, ROUND_CEILING, ROUND_FLOOR, ROUND_HALF_EVEN, localcontext
from pathlib import Path
from random import Random

from native_s40_check import NativeCheck, ROOT

BIT = 1 << 63
FIXTURES = ROOT / "dev/tests/fixtures"


def corpus():
    for sign in (0, 0x8000):
        for m in (0, 1, 2, BIT - 1):
            yield m, sign
        for m in (BIT, BIT + 1, BIT + (BIT >> 1)):
            yield m, sign | 0x7fff
        # Powers of two, the subnormal transition, fixed rounding ties
        # (1/128 and 3/128), large integers and the largest finite value.
        for e in (1, 2, 16376, 16377, 16382, 16383, 16445, 16446, 16447, 32766):
            for m in (BIT, BIT + 1, BIT + BIT // 2, 2 * BIT - 1):
                yield m, sign | e
    rng = Random(8732)
    for _ in range(96):
        yield BIT | rng.getrandbits(63), rng.randrange(1, 32767) | (rng.getrandbits(1) << 15)


def spelling(m, bits, edition):
    sign, e = "-" if bits >> 15 else "", bits & 0x7fff
    if e == 0x7fff:
        return sign + ("inf" if m == BIT else "nan")
    step = Decimal(2) ** (max(1, e) - 16383 - 63)
    value = step * m
    if edition == 23:
        return sign + format(value, ".6f")
    if not m:
        return sign + "0"
    lower = value - step / (4 if e > 1 and m == BIT else 2)
    upper = value + step / 2
    for precision in range(1, 22):
        grid = Decimal(1).scaleb(value.adjusted() + 1 - precision)
        rounded = [value.quantize(grid, mode) for mode in (ROUND_HALF_EVEN, ROUND_FLOOR, ROUND_CEILING)]
        for candidate in rounded:
            if lower < candidate < upper or (m % 2 == 0 and candidate in (lower, upper)):
                candidate = candidate.normalize()
                mantissa, exponent = format(candidate, "e").split("e")
                scientific = f"{mantissa}e{int(exponent):+03d}"
                # Fixed form can print an exact integer without extra digits.
                fixed = format(value if value == int(value) else candidate, "f")
                if "." in fixed:
                    fixed = fixed.rstrip("0").rstrip(".")
                return sign + min((fixed, scientific), key=len)
    raise AssertionError((m, bits))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    rows = list(corpus())
    for edition in (23, 29):
        check = NativeCheck(args.compiler, args.directory / str(edition), args.runner, edition=edition)
        check.headers.mkdir()
        cases = check.headers / "x87_cases.inc"
        cases.write_text("""#pragma once
struct Number {
    unsigned long long significand;
    unsigned short sign_exponent;
};

constexpr Number corpus[] = {
""" + "".join(f"{{0x{m:x}ULL, 0x{bits:x}}},\n" for m, bits in rows) + "};\n")
        with localcontext() as context:
            context.prec = 12000  # even the smallest exponent's midpoint is exact
            expected = "".join(spelling(m, bits, edition) + "\n" for m, bits in rows).encode("ascii")
        (check.work / "expected").write_bytes(expected)
        obj = check.compile_source(FIXTURES / "native_x87_string/main.cpp", flags=["-I", str(check.headers)],
                                   required=[cases, check.decimal_header(),
                                             check.decimal_header("decimal_representation.hpp"),
                                             check.decimal_header("native_char_string.hpp")])
        check.link_and_run("x87", [obj], stdout=expected)
        check.reject_semantic(FIXTURES / "native_string_integer/unsupported.cpp",
                              "ambiguous call to overloaded function")
        print(edition, len(rows), "exact x87 spellings")


if __name__ == "__main__":
    main()
