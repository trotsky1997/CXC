#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Reconcile the actual allocator definition with the diagnostic string forward in either order."""
from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf
from native_s40_strict_check import StrictCheck
from native_s40strict_decimal_rounding_cli import reject
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf
from native_s40strict_span_cli import SYMBOL
from native_self_bootstrap import checked_float_predicates, checked_unique_declarations


def main():
    check = StrictCheck(__doc__)
    if not check.sysroot:
        check.base.append("-ffreestanding")
        for part in ("memory", "headers", "functional", "string"):
            check.base += ["-I", ROOT / f"sdk/native-minimal/freestanding-{part}/include"]
    alloc = "#include <cx/native_allocator.hpp>\n"
    owner = "#include <cx/native_unique_ptr.hpp>\n"
    diag = "#include <cx/native_stdexcept_abi.hpp>\n"
    span = "#include <span>\n"
    ranges = "#include <ranges>\n"
    full = ("#include <cx/decimal_representation.hpp>\n#include <optional>\n" + span +
            "#include <cx/native_floating_classification.hpp>\n" + owner)
    place = ["_ZSt8in_place"]
    objects = place + [f"_ZNSt6ranges{len(op)}{op}E" for op in ("begin", "end", "size", "data")]
    cases = (("diag-first", diag + alloc, []), ("diag-last", alloc + diag, []),
             ("span-first", span + owner, place), ("span-last", owner + span, place),
             ("ranges-first", ranges + owner, objects), ("ranges-last", owner + ranges, objects),
             ("combined", full, place + ["_ZSt7nullopt"]),
             ("later-implicit", alloc + "namespace {}\n", []),
             ("later-api", alloc + "namespace std {inline namespace late {}}\n", []),
             ("later-twice", alloc + '#line 1 "test.hpp"\nnamespace std {inline namespace after {}}\n'
                                    'namespace std {inline namespace last {}}\n', []),
             ("remapped", alloc + '#line 1 "earlier.cpp"\nnamespace {}\nnamespace {}\n', []))
    for name, src, tags in cases:
        obj, s, _ = check.compile_source(name, src + MAIN)
        require(checked_float_predicates(s) and checked_unique_declarations(s) and
                s["dormantUniqueFunctions"] == (36 if owner in src else 0) and
                s.get("dormantFloatFunctions", 0) == (19 if src == full else 0) and
                s["functions"] == s["machineFunctions"] == 1 and s["runtimeCallChecks"] == 0 and
                s.get("inlineTags", []) == [{"name": tag, "bits": 0} for tag in tags] and
                physical_elf(obj, s), name)
        elf = Elf(obj.read_bytes())
        require(sorted(x["symbol"] for x in elf.syms if x["symbol"]) ==
                sorted(["main", *tags] + ([SYMBOL] if tags else [])), name)
        check.link_and_run(name, obj)
    additions = (
        "namespace std {template<class T> class allocator;}",
        "namespace std {template<class T=char> class allocator;}",
        "namespace std {template<> class allocator<long>{};}",
        "extern template class std::allocator<int>;",
        "int probe(std::allocator<int>*);",
        "int probe(std::allocator<char>*);",
        "int probe(std::allocator<const int>*);",
        "using A=std::allocator<int>;",
        "template<class T> struct Other { std::allocator<T> a; };",
        "inline char* new_char(){return std::allocator<char>().allocate(1);}",
        "inline void release(char* p){std::allocator<char>().deallocate(p,1);}",
        "inline void consume(){std::unique_ptr<char> p;}",
        "namespace ext {template<class T> class C;template<class T> class C {int i;};}",
    )
    for i, suffix in enumerate(additions):
        reject(check, f"extra-{i}", (span + owner if i % 2 else owner + span) + suffix + MAIN)
    for i, prefix in enumerate(("namespace {}\n", '#line 999999 "later.cpp"\nnamespace {}\n')):
        reject(check, f"prior-{i}", prefix + alloc + MAIN)
    raw = (check.sysroot / "usr/lib/cxc/freestanding-memory/include" if check.sysroot else check.headers)
    source = (raw / "cx/native_allocator.hpp").read_text().replace("#pragma once", "")
    for i, marker in enumerate(("constexpr T* construct_at", "constexpr void destroy_at", "class allocator {")):
        require(marker in source, marker)
        start = source.rindex("template<", 0, source.index(marker))
        reject(check, f"active-{i}", source[:start] + "inline namespace active {}\n" + source[start:] + MAIN)
    print(len(cases), "allocator compositions,", len(additions) + 5, "ordinary-compiled refusals")


if __name__ == "__main__":
    main()
