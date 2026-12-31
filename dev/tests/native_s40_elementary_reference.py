# SPDX-License-Identifier: Apache-2.0
"""Independent Decimal oracle for the emitted IEEE-754 rows of elementary_math.cpp."""
from collections import Counter
from decimal import Decimal, localcontext
from functools import lru_cache
import json
import math
from pathlib import Path
import struct

from native_s40_check import require

NAMES = ("exp", "exp2", "expm1", "log", "log2", "log1p", "sinh", "cosh", "tanh", "hypot", "pow",
         "nextafter", "logb", "erf", "erfc", "sin", "cos")
ROW = struct.Struct("<IIQQQiI")


def number(width, bits):
    return struct.unpack("<f" if width == 4 else "<d", bits.to_bytes(width, "little"))[0]


def encoded(width, value):
    try:
        raw = struct.pack("<f" if width == 4 else "<d", value)
    except OverflowError:
        raw = struct.pack("<f", math.copysign(math.inf, value))
    return int.from_bytes(raw, "little")


def special(name, x, y):
    if name == "hypot":
        return math.hypot(x, y)
    if name == "pow":
        if x == 0 and math.isfinite(y) and y < 0:
            return math.copysign(math.inf, x) if y.is_integer() and int(y) % 2 else math.inf
        try:
            return math.pow(x, y)
        except ValueError:
            return math.nan
        except OverflowError:
            return -math.inf if x < 0 and y.is_integer() and int(y) % 2 else math.inf
    if name in ("log", "log2") and x == 0 or name == "log1p" and x == -1:
        return -math.inf
    if name == "exp2":
        return math.pow(2, x)
    try:
        return getattr(math, name)(x)
    except ValueError:
        return math.nan


@lru_cache(maxsize=None)
def reference(name, width, a, b):
    # Cache the bit patterns, since the two signed zeros compare equal.
    x, y = number(width, a), number(width, b)
    if name == "nextafter":
        if math.isnan(x) or math.isnan(y):
            return math.nan
        if x == y:
            return y
        if width == 8:
            return math.nextafter(x, y)
        if x == 0:
            return math.copysign(number(4, 1), y)
        # Binary32's adjacent values cannot be obtained by rounding one
        # binary64 step. Order its sign-magnitude bit patterns directly.
        return number(4, a + (1 if (x > 0) == (x < y) else -1))
    if name == "logb":
        if not math.isfinite(x):
            return abs(x)
        return math.frexp(x)[1] - 1 if x else -math.inf
    if name in ("sin", "cos"):
        return special(name, x, y)
    if name in ("erf", "erfc"):
        return getattr(math, name)(x)
    if not math.isfinite(x) or x == 0 or (name in ("pow", "hypot") and not math.isfinite(y)):
        return special(name, x, y)
    if name in ("log", "log2") and x < 0 or name == "log1p" and x <= -1:
        return special(name, x, y)
    # These bounds are outside binary64's representable transition bands.
    if name in ("exp", "exp2", "expm1", "sinh", "cosh", "tanh") and abs(x) > 1100:
        if name == "tanh":
            return math.copysign(1, x)
        if name == "sinh":
            return math.copysign(math.inf, x)
        if name == "cosh" or x > 0:
            return math.inf
        return -1.0 if name == "expm1" else 0.0
    if name == "pow" and (abs(y) > 1024 or x < 0 and not y.is_integer()):
        return special(name, x, y)
    with localcontext() as context:
        u, v = Decimal(x), Decimal(y)
        # Preserve the correction when forming 1+x or exp(x)-1 even at
        # the smallest binary64 subnormal. Decimal has independent range
        # reduction, exponentiation, square-root and logarithm routines.
        context.prec = 90 + (max(0, -u.adjusted()) if name in ("log1p", "expm1", "sinh", "tanh") else 0)
        if name == "log":
            return float(u.ln())
        if name == "log2":
            return float(u.ln() / Decimal(2).ln())
        if name == "log1p":
            return float((1 + u).ln())
        if name == "exp2":
            return float(Decimal(2) ** u)
        if name == "hypot":
            return float((u*u + v*v).sqrt())
        if name == "pow":
            return float(u ** v)
        if name == "exp":
            return float(u.exp())
        if name == "expm1":
            return float(u.exp() - 1)
        positive, negative = u.exp(), (-u).exp()
        if name == "sinh":
            return float((positive - negative) / 2)
        if name == "cosh":
            return float((positive + negative) / 2)
        return float((positive - negative) / (positive + negative))


def verify(path: Path):
    counts = Counter()
    worst = {}
    inputs = set()
    for op, width, a, b, actual, error, reserved in ROW.iter_unpack(path.read_bytes()):
        require(op < len(NAMES) and width in (4, 8) and not reserved, "invalid math result row")
        name = NAMES[op]
        x, y, value = (number(width, bits) for bits in (a, b, actual))
        # Unary results do not depend on the second argument.
        expected = encoded(width, reference(name, width, a, b if op >= 9 else 0))
        target = number(width, expected)
        key = f"{name}-{width*8}"
        counts[key] += 1
        inputs.add((key, a))
        detail = (name, width, x, y, value, target, error)
        if math.isnan(target):
            require(math.isnan(value), detail)
            if math.isinf(x) and name in ("sin", "cos"):
                require(error == 33, detail)
            if not math.isnan(x) and not math.isnan(y) and name in ("log", "log2", "log1p", "pow"):
                require(error == 33, detail)
            continue
        if math.isinf(target) or target == 0:
            require(actual == expected, detail)
        else:
            require(math.isfinite(value) and math.copysign(1, value) == math.copysign(1, target), detail)
        distance = abs(actual - expected)
        normal = abs(target) >= (2.0 ** (-126 if width == 4 else -1022))
        bound = 2 if not normal else (32 if name in ("pow", "erfc") else 8)
        if name in ("nextafter", "logb"):
            bound = 0
        if name in ("sin", "cos"):
            require(not error, detail)
            bound = 2
        require(distance <= bound, (detail, distance, bound))
        worst[key] = max(worst.get(key, 0), distance)
        if name in ("log", "log2", "logb") and x == 0 or name == "log1p" and x == -1:
            require(error == 34, detail)
        if name in ("exp", "exp2", "expm1") and math.isfinite(x) and math.isinf(value):
            require(error == 34, detail)
    for width, n in ((4, 970), (8, 1300)):
        sign = 1 << (width*8 - 1)
        for name in NAMES:
            key = f"{name}-{width*8}"
            require(counts[key] == n, (key, counts[key]))
            for bits in (0, sign, 1, sign | 1, encoded(width, math.inf),
                         encoded(width, -math.inf), encoded(width, math.nan)):
                require((key, bits) in inputs, (key, bits))
    path.with_suffix(".summary.json").write_text(json.dumps({"samples": counts, "maxUlp": worst}, indent=2) + "\n")
    print("elementary samples", sum(counts.values()), "maximum observed ULP distance", worst)
