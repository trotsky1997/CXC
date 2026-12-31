# SPDX-License-Identifier: Apache-2.0
"""Check the reduction table and x87 outputs independently with fixed-point pi and Decimal."""
from decimal import Decimal, localcontext
import json
from pathlib import Path
import re
import struct

from native_s40_check import require


BITS = 16640
SCALE = 1 << (BITS + 96)
X87 = struct.Struct("<QQQHHHH")


def arctangent_inverse(divisor):
    # Fixed-point alternating series. Each term's integer division
    # truncates by less than one unit. The omitted tail is below one.
    power, odd, sign, total = SCALE // divisor, 1, 1, 0
    while power:
        total += sign * (power // odd)
        power //= divisor * divisor
        odd += 2
        sign *= -1
    return total


def check_pi(source):
    pi = 16*arctangent_inverse(5) - 4*arctangent_inverse(239)
    # Fewer than 3700 and 1100 terms respectively, including the tails.
    # Both endpoints must give exactly the same integer reciprocation.
    low = (2*SCALE << BITS) // (pi + 65536)
    high = (2*SCALE << BITS) // (pi - 65536)
    table = source.read_text().split("two_over_pi[] = {", 1)[1].split("};", 1)[0]
    words = [int(w, 16) for w in re.findall(r"0x([a-f0-9]{8})u", table)]
    require(len(words) == BITS // 32 and low == high == sum(v << (32*i) for i, v in enumerate(words)),
            "invalid Payne-Hanek reciprocal limbs")
    return pi


def x87(value):
    n, d = abs(value).as_integer_ratio()
    require(n != 0, "unexpected zero after non-tiny reduction")
    e = n.bit_length() - d.bit_length()
    if n << max(0, -e) < d << max(e, 0):
        e -= 1
    require(-16382 <= e <= 0, "unexpected reference exponent")
    q, r = divmod(n << (63 - e), d)
    if 2*r > d or 2*r == d and q & 1:
        q += 1
    if q == 1 << 64:
        q >>= 1
        e += 1
    return q, (0x8000 if value < 0 else 0) | (16383 + e)


def reference(pi, mantissa, tag):
    e = (tag & 0x7fff) - 16383
    if e < -34:
        return (mantissa, tag), (1 << 63, 16383)
    # Exact scaled integer argument. Divide by pi directly instead of
    # reproducing the finite-window multiplication in the target code.
    scaled = (2*SCALE*mantissa) >> (63-e) if e < 63 else (2*SCALE*mantissa) << (e-63)
    quadrant, residual = divmod(scaled, pi)
    if residual*2 > pi:
        quadrant += 1
        residual -= pi
    z = Decimal(residual) / Decimal(2*SCALE)
    # Power series in 110-digit arithmetic, with extra terms beyond
    # x87 precision. The target operates at 64 significand bits.
    sine = cosine = Decimal(0)
    term = Decimal(1)
    for i in range(88):
        if i & 1:
            sine += term
        else:
            cosine += term
        term *= z / (i+1)
        if i & 1:
            term = -term
    s, c = ((sine, cosine), (cosine, -sine), (-sine, -cosine), (-cosine, sine))[quadrant % 4]
    return x87(-s if tag & 0x8000 else s), x87(c)


def verify_extended(path: Path, source: Path):
    pi = check_pi(source)
    count = 0
    required = {(0, 0), (0, 0x8000), (1, 0), ((1 << 64)-1, 0x7ffe),
                (1 << 63, 16383+63), ((1 << 63)+1, 16383+63)}
    worst = [0, 0]
    with localcontext() as context:
        context.prec = 110
        for m, a, b, e, ta, tb, reserved in X87.iter_unpack(path.read_bytes()):
            count += 1
            required.discard((m, e))
            require(not reserved and e & 0x7fff != 0x7fff, "invalid finite x87 row")
            for i, ((n, t), (p, u)) in enumerate(zip(((a, ta), (b, tb)), reference(pi, m, e))):
                detail = (i, hex(m), hex(e), hex(n), hex(t), hex(p), hex(u))
                require(t >> 15 == u >> 15 and (t & 0x7fff != 0) == bool(n >> 63), detail)
                distance = abs(n-p + ((max(1, t & 0x7fff) - max(1, u & 0x7fff)) << 63))
                require(distance <= (8 if p else 0), (detail, distance))
                worst[i] = max(distance, worst[i])
    require(count == 334 and not required, (count, required))
    path.with_suffix(".summary.json").write_text(json.dumps({"pairs": count, "maxUlp": worst}, indent=2) + "\n")
    print("x87 pairs", count, "maximum observed ULP distance", worst, flush=True)
