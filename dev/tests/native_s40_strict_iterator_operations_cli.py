#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Require exact deferred iterator operations on the real header and altered translation units."""
from pathlib import Path
import re

from native_s40_check import require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40_strict_reference_cast_cli import REFUSED


def main():
    check = StrictCheck(__doc__)
    sdk = check.headers / "cx/iterator_core.hpp"
    traits = check.headers / "cx/type_traits_core.hpp"
    header = "#include <cx/iterator_core.hpp>\n"
    end = "\nint main(){return 42;}\n"
    obj, report, _ = check.compile_source("sdk", header + end, required=(sdk, traits))
    require(report["lookupIdentityChecks"] == 11 and report["typeOnlyTemplateChecks"] == 16
            and report["typeOnlyTemplateAliasChecks"] == 15 and report["typeOnlyTemplatePartialChecks"] == 8,
            "missing identity checks")
    machine = Elf(obj.read_bytes()).function("main", 1)
    check.link_and_run("sdk", obj)

    # Separate generated translation units. Never modify or override the SDK
    # header, and never count the altered text as an installed header input.
    text = sdk.read_text().replace("#pragma once", "")
    anchors = ("constexpr void advance(", "constexpr Iterator next(", "constexpr Iterator prev(",
               "constexpr typename iterator_traits<Iterator>::difference_type")
    starts = [text.rindex("template<class", 0, text.index(a)) for a in anchors]
    stops = [*starts[1:], text.index("} // namespace cx::rt")]
    parts = [text[i:j] for i, j in zip(starts, stops)]
    names = ("iterator_traits", "Iterator", "Distance", "position", "displacement", "Traits", "Difference",
             "PointerDifference", "Category", "count", "first", "last", "n", "advance", "next", "prev", "distance")
    renamed = re.sub(r"\b(" + "|".join(names) + r")\b", r"renamed_\1", text)
    for name, source, operations in (
            ("renamed", renamed, 4),
            ("advance", text[:starts[1]] + "\n}", 1),
            ("previous", text[:starts[0]] + parts[2] + "\n}", 1),
            ("distance", text[:starts[0]] + parts[3] + "\n}", 1)):
        path, stats, _ = check.compile_source(name, source + end, required=(traits,))
        elf = Elf(path.read_bytes())
        require(stats["lookupIdentityChecks"] == 7 + operations
                and all(stats[k] == 1 for k in ("functions", "sourceFunctionsChecked", "runtimeFunctionChecks",
                                               "machineFunctions", "abiFunctions"))
                and all(stats[k] == 0 for k in ("templateInstanceChecks", "templateCallChecks", "runtimeCallChecks"))
                and [s["symbol"] for s in elf.syms if s["symbol"]] == ["main"]
                and exact_body(machine, elf.function("main", 1)), name)
    _, stats, _ = check.compile_source("unrelated", header + """
template<class T> T echo(T x){return x;}
int caller(){return echo(42);}""" + end, required=(sdk,))
    require(stats["templateInstanceChecks"] == stats["templateCallChecks"] == 1, "unrelated primary")

    changes = {
        "advance-param": (0, "Iterator& position", "Iterator position"),
        "advance-spec": (0, "displacement) {", "displacement) noexcept {"),
        "advance-default": (0, "Distance displacement", "Distance displacement=1"),
        "advance-trait": (0, "iterator_traits<Iterator>", "iterator_traits<Distance>"),
        "advance-offset": (0, "Traits::difference_type", "Traits::value_type"),
        "advance-category": (0, "Traits::iterator_category", "Traits::reference"),
        "advance-assert": (0, "Difference, PointerDifference", "Difference, Distance"),
        "advance-int": (0, "Distance,int", "Distance,unsigned int"),
        "advance-or": (0, "::value ||", "::value &&"),
        "advance-tag": (0, "Category,input_iterator_tag", "Category,output_iterator_tag"),
        "advance-cast": (0, "static_cast<Difference>", "static_cast<Distance>"),
        "advance-initializer": (0, "(displacement);", "(position);"),
        "advance-zero": (0, "n == 0", "n != 0"),
        "advance-random": (0, "position += n", "position -= n"),
        "advance-signed": (0, "n > 0", "n >= 0"),
        "advance-backward": (0, "--position; ++n", "++position; ++n"),
        "advance-counter": (0, "++position; --n", "++position; ++n"),
        "advance-postfix": (0, "++position;", "position++;"),
        "advance-guard": (0, "if (n < 0) __builtin_trap();", ""),
        "advance-builtin": (0, "__builtin_trap()", "__builtin_unreachable()"),
        "advance-extra": (0, "position += n;", "position += n; ++position;"),
        "advance-target": (0, "if constexpr", "if"),
        "next-param": (1, "Iterator position", "Iterator& position"),
        "next-default": (1, "count=1", "count=0"),
        "next-missing": (1, "count=1", "count"),
        "next-typed": (1, "difference_type count", "value_type count"),
        "next-callee": (1, "cx::rt::advance", "advance"),
        "next-args": (1, "position,count", "count,position"),
        "next-result": (1, "return position;", "return count;"),
        "prev-signed": (2, "count==0", "count<0"),
        "prev-default": (2, "count=1", "count=2"),
        "prev-tag": (2, "Category,bidirectional_iterator_tag", "Category,forward_iterator_tag"),
        "prev-random": (2, "position-=count", "position+=count"),
        "prev-loop": (2, "count<0", "count>0"),
        "prev-delta": (2, "--position;--count", "--position;++count"),
        "prev-result": (2, "return position;", "return count;"),
        "distance-param": (3, "Iterator last", "Iterator& last"),
        "distance-result": (3, "difference_type\ndistance", "value_type\ndistance"),
        "distance-width": (3, "char*", "int*"),
        "distance-fast": (3, "first==last", "first!=last"),
        "distance-zero": (3, "return 0", "return 1"),
        "distance-order": (3, "last-first", "first-last"),
        "distance-count": (3, "count=0", "count=1"),
        "distance-loop": (3, "first!=last", "first==last"),
        "distance-overflow": (3, "__PTRDIFF_MAX__", "0"),
        "distance-cast": (3, "static_cast<Difference>", "static_cast<Iterator>"),
        "distance-trap": (3, "__builtin_trap()", "__builtin_unreachable()"),
        "distance-direction": (3, "++first", "++last"),
        "distance-counter": (3, "++count", "--count"),
        "distance-final": (3, "return count;", "return 0;"),
    }
    for name, (part, old, new) in changes.items():
        require(old in parts[part], name)
        altered = text[:starts[part]] + parts[part].replace(old, new, 1) + text[stops[part]:]
        _, _, rows = check.compile_source(name, altered + end, REFUSED)
        require(any(r["message"] == REFUSED and r["line"] == text[:starts[part]].count("\n") + 1
                    and Path(r["file"]).resolve() == check.work / f"{name}.cpp" for r in rows), name)

    uses = {
        "call-advance": "int use(){char* p=nullptr; cx::rt::advance(p,0); return 1;}",
        "call-next": "int use(){char* p=nullptr; auto r=cx::rt::next(p,0); return 1;}",
        "call-prev": "int use(){char* p=nullptr; auto r=cx::rt::prev(p,0); return 1;}",
        "call-distance": "int use(){char* p=nullptr; auto r=cx::rt::distance(p,p); return 1;}",
        "address-advance": "int marker(decltype(&cx::rt::advance<char*,int>));",
        "address-next": "int marker(decltype(&cx::rt::next<char*>));",
        "address-prev": "int marker(decltype(&cx::rt::prev<char*>));",
        "address-distance": "int marker(decltype(&cx::rt::distance<char*>));",
        "default-next": "int marker(decltype(cx::rt::next(static_cast<char*>(nullptr))));",
        "default-prev": "int marker(decltype(cx::rt::prev(static_cast<char*>(nullptr))));",
        "explicit": "template void cx::rt::advance<char*,int>(char*&,int);",
        "extern": "extern template void cx::rt::advance<char*,int>(char*&,int);",
        "full": "template<> constexpr void cx::rt::advance<char*,int>(char*&,int){}",
    }
    for name, source in uses.items():
        reason = "explicit instantiation" if name == "explicit" else "specialization"
        _, _, rows = check.compile_source(name, header + source + end, reason + " of a declaration-only iterator operation")
        if name.startswith(("address-", "default-")):
            require(len(rows) == 1 and Path(rows[0]["file"]).resolve() == sdk, name)
    prior = check.work / "prior.cpp"
    prior.write_text("int prior(){return 42;}\n")
    _, _, rows = check.compile_source("grouped", header + end, REFUSED, prior)
    require({38, 78, 89, 115} <= {r["line"] for r in rows if r["message"] == REFUSED}, "grouped operation")
    print(f"Strict iterator header returned 42, {len(changes)+len(uses)+1} targeted refusals")


if __name__ == "__main__":
    main()
