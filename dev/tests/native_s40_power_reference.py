# SPDX-License-Identifier: Apache-2.0
"""Compare extended power results to independently rounded Decimal references."""
from decimal import Decimal, localcontext
import json
from pathlib import Path
import struct
from native_s40_check import require


ROW = struct.Struct("<QQQHHHHiI")
UNIT, BIAS = 1 << 63, 16383
INFINITY = (UNIT, 0x7fff)
NAN = (UNIT + UNIT // 2, 0x7fff)
ONE = (UNIT, BIAS)


def unpack(mantissa, tag):
    e = tag & 0x7fff
    require((e != 0) == bool(mantissa >> 63), (mantissa, tag))
    if e == 0x7fff:
        x = Decimal("Infinity" if mantissa == UNIT else "NaN")
    else:
        x = Decimal(mantissa) * Decimal(2)**(max(e, 1) - BIAS - 63)
    return x.copy_negate() if tag >> 15 else x


def round_positive(x):
    n, d = x.as_integer_ratio()
    e = n.bit_length() - d.bit_length()
    if n << max(0, -e) < d << max(e, 0):
        e -= 1
    e = max(e, 1 - BIAS)
    denominator = d << max(e - 63, 0)
    q, r = divmod(n << max(63 - e, 0), denominator)
    if 2*r > denominator or 2*r == denominator and q & 1:
        q += 1
    if q == UNIT << 1:
        q >>= 1
        e += 1
    if e > BIAS:
        return INFINITY
    return q, 0 if q < UNIT else BIAS + e


def magnitude(a, b, integer):
    if b.is_infinite():
        if abs(a) == 1:
            return ONE, 0
        return (INFINITY if (abs(a) > 1) != b.is_signed() else (0, 0)), 0
    if a.is_zero():
        return (INFINITY, 34) if b.is_signed() else ((0, 0), 0)
    if a.is_infinite():
        return ((0, 0) if b.is_signed() else INFINITY), 0
    if a.is_signed() and not integer:
        return NAN, 33
    if abs(a) == 1:
        return ONE, 0
    order = abs(a).ln() * b
    if abs(order) > 11500:
        return ((0, 0) if order < 0 else INFINITY), 34
    # Keep the exact half-ulp at the bottom of the subnormal range.
    if integer and abs(a) in (2, Decimal("0.5")):
        power = int(b if abs(a) == 2 else -b)
        if power < -16445:
            return (0, 0), 34
    result = round_positive(abs(a)**b)
    return result, 34 if result == INFINITY or result[1] == 0 and b != 1 else 0


def reference(a, b):
    if b.is_zero() or a == 1:
        return ONE, 0
    if a.is_nan() or b.is_nan():
        return NAN, 0
    integer = b.is_finite() and b == b.to_integral_value()
    (mantissa, tag), error = magnitude(a, b, integer)
    if a.is_signed() and integer and int(b) & 1:
        tag |= 0x8000
    return (mantissa, tag), error


def verify_power(path: Path):
    count = worst = 0
    required = {(0, 0x8000), (UNIT, BIAS), (UNIT + 1, BIAS), (2*UNIT - 1, BIAS - 1),
                (1, 0), (UNIT, 1), (2*UNIT - 1, 0x7ffe), INFINITY}
    with localcontext() as context:
        context.prec = 150
        for x, y, n, tx, ty, tag, reserved, error, padding in ROW.iter_unpack(path.read_bytes()):
            count += 1
            required.discard((x, tx))
            a, b = unpack(x, tx), unpack(y, ty)
            actual = unpack(n, tag)
            (p, u), code = reference(a, b)
            detail = (count, hex(x), hex(tx), hex(y), hex(ty), hex(n), hex(tag), hex(p), hex(u), error, code)
            require(not reserved and not padding and error == code, detail)
            if (p, u) == NAN:
                require(actual.is_nan(), detail)
            elif u & 0x7fff == 0x7fff or not p:
                require((n, tag) == (p, u), detail)
            else:
                require(actual.is_finite() and n and tag >> 15 == u >> 15, detail)
                distance = abs(n-p + ((max(1, tag & 0x7fff) - max(1, u & 0x7fff)) << 63))
                require(distance <= 4, (detail, distance))
                worst = max(worst, distance)
    require(count == 1745 and not required, (count, required))
    path.with_suffix(".summary.json").write_text(json.dumps({"pairs": count, "maxUlp": worst}, indent=2) + "\n")
    print("x87 power pairs", count, "maximum observed ULP distance", worst, flush=True)
