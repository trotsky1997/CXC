#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Keep decimal rounding leaves dormant, including signed negation at INT_MIN."""
import re

from native_s40_check import require
from native_s40_current_posttoken_weak_exact_roles import Elf
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf
from native_self_bootstrap import checked_decimal_methods


PREFIX = "#include <cx/decimal_digits_core.hpp>\nnamespace cx::detail::fp {\n"


def positive(check, name, code, methods):
    obj, proof, _ = check.compile_source(name, code + MAIN)
    elf = Elf(obj.read_bytes())
    require(checked_decimal_methods(proof) and proof["dormantDecimalMethods"] == methods
            and proof["functions"] == proof["machineFunctions"] == 1
            and proof["runtimeCallChecks"] == proof["constantCallChecks"] == 0
            and [r["symbol"] for r in elf.syms if r["symbol"]] == ["main"] and physical_elf(obj, proof), name)
    check.link_and_run(name, obj)


def reject(check, name, snippet):
    path = check.work / f"{name}.cpp"
    path.write_text(snippet)
    check.run(name + "-ordinary", [*check.base, "-c", path, "-o", path.with_suffix(".ordinary.o")], 0)
    check.compile_source(name, path, "")


def main():
    check = StrictCheck(__doc__)
    folder = check.sysroot / "usr/lib/cxc/freestanding-string/include" if check.sysroot else check.headers
    source = (folder / "cx/decimal_representation.hpp").read_text()
    length = source[source.index("constexpr int exp_length"):source.index("template<class Out>")]
    style = re.search(r"enum class decimal_style [^;]+;", source).group()
    snippet = PREFIX + length + style + "\n}\n"
    positive(check, "length", PREFIX + length + "}\n", 7)
    positive(check, "style", snippet, 7)
    positive(check, "renamed", re.sub(r"\b(value|decimal|u|exp_length|decimal_style|fixed)\b", r"other_\1",
                                      snippet), 7)
    changes = (
        ("true", "false"), ("bool decimal", "int decimal"), ("value < 0", "value <= 0"),
        ("? -value", "? value"), ("2 +", "3 +"), ("u >= 1000", "u > 1000"), ("? 4", "? 5"),
        ("100 ?", "101 ?"), ("10 ||", "10 &&"), ("? 2 : 1", "? 2 : 3"),
        ("class decimal_style", "class decimal_style : int"), (", fixed,", ", fixed = 1,"),
        (", hex", ", general2, hex"), ("constexpr int", "static constexpr int"),
    )
    for i, (old, new) in enumerate(changes):
        require(snippet.count(old) == 1, old)
        reject(check, f"changed-{i}", snippet.replace(old, new) + MAIN)
    extra = (
        "int run(int x){return cx::detail::fp::exp_length(x);}",
        "int run(){return cx::detail::fp::exp_length(-2147483647 - 1);}",
        "auto ptr = &cx::detail::fp::exp_length;",
        "inline int other(){return cx::detail::fp::exp_length(0,false);}",
    )
    for i, text in enumerate(extra):
        reject(check, f"use-{i}", snippet + text + MAIN)
    print("3 rounding leaves,", len(changes) + len(extra), "ordinary-compiled refusals")


if __name__ == "__main__":
    main()
