#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Prove the shape of the unselected decimal interval and nearest-even search."""
import re

from native_s40_check import require
from native_s40_strict_check import StrictCheck
from native_s40strict_decimal_rounding_cli import PREFIX, positive, reject
from native_s40strict_dispatch_tag_cli import MAIN


def mutations():
    yield from (
        ("digits<21>&", "digits<20>&"), ("const digits<21>", "digits<21>"),
        ("candidate.point !=", "candidate.point =="), ("candidate.point -", "limit.point -"),
        ("i < candidate.count", "i <= candidate.count"), ("&& i < limit", "|| i < limit"),
        ("++i)\n\t\tif", "i++)\n\t\tif"), ("!= limit.text[i]", "!= candidate.text[i]"),
        ("- limit.text[i]", "+ limit.text[i]"), ("- limit.count", "- candidate.count"),
        ("uint64_t m", "uint32_t m"), ("bool close", "unsigned close"), ("== 1)", "== 2)"),
        ("return 1;", "return 0;"), ("lower, upper", "lower, upper, extra"),
        ("low = m << 2", "low = m << 1"), ("uint32_t(m >> 62)", "uint32_t(m >> 61)"),
        ("lower, low -", "upper, low -"), ("close ? 1 : 2", "close ? 2 : 1"),
        ("scale - 2, high -", "scale + 2, high -"), ("low == 0", "low != 0"),
        ("upper, low + 2", "upper, low + 1"), ("- 2, high);", "- 2, high - 1);"),
        ("m & 1", "m & 2"), ("i = 1;", "i = 0;"), ("i <= max_digits", "i < max_digits"),
        ("exact.up(i)", "exact.up(i + 1)"), ("alt < 2", "alt < 1"),
        ("!= bool(alt)", "== bool(alt)"), ("digits<21> sample", "digits<22> sample"),
        ("= exact.point", "= exact.count"), ("j < i;", "j <= i;"),
        ("exact.text[j]", "exact.text[i]"), ("cut(i, raised)", "cut(i, !raised)"),
        ("-compare(sample", "compare(sample"), ("sample, upper", "sample, lower"),
        ("sample, lower", "sample, upper"), ("inside > 0", "inside >= 0"),
        ("!inside && even", "!inside || even"), ("? -i : i", "? i : -i"),
        ("return exact.count", "return max_digits"),
    )


def main():
    check = StrictCheck(__doc__)
    folder = check.sysroot / "usr/lib/cxc/freestanding-string/include" if check.sysroot else check.headers
    source = (folder / "cx/decimal_representation.hpp").read_text()
    start = source.index("template<size_t Capacity>\nconstexpr int compare")
    end = source.index("constexpr int exp_length")
    short = source.index("template<size_t Capacity>\nconstexpr int shortest")
    body = source[start:end]
    both = PREFIX + body + "}\n"
    positive(check, "compare", PREFIX + source[start:short] + "}\n", 6)
    positive(check, "both", both, 6)
    renamed = re.sub(r"\b(Capacity|limit|candidate|compare|shortest|exact|m|i|j|alt|lower|upper|sample|round_up)\b",
                     r"test_\1", both)
    positive(check, "renamed", renamed, 6)
    positive(check, "with-length", PREFIX + source[start:source.index("template<class Out>")] + "}\n", 7)
    for old, new in mutations():
        require(body.count(old) == 1, old)
    for i, (old, new) in enumerate(mutations()):
        reject(check, f"changed-{i}", PREFIX + body.replace(old, new) + "}\n" + MAIN)
    uses = (
        "auto ptr = &cx::detail::fp::shortest<792>;",
        "auto cmp = &cx::detail::fp::compare<11520>;",
        "using sample = cx::detail::fp::digits<21>;",
        "using sample = cx::detail::fp::digits<22>;",
        "inline int calc(cx::detail::fp::full& o){return cx::detail::fp::shortest(o,2,1,true,2);}",
    )
    for i, source in enumerate(uses):
        reject(check, f"demand-{i}", both + source + MAIN)
    prior = check.work / "prior.cpp"
    prior.write_text("int prior(){return 1;}\n")
    check.compile_source("group", both + MAIN, "", prior)
    print("4 interval searches,", len(uses) + len(list(mutations())), "ordinary-compiled refusals and group refusal")


if __name__ == "__main__":
    main()
