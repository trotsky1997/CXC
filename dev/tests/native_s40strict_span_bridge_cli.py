#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Bind the two declaration orders of borrowed views to the real character policy."""
import argparse
from pathlib import Path

from native_s40_check import NativeCheck, ROOT, require
from native_s40strict_extent_record_cli import MAIN, header_identity
from native_s40strict_opaque_policy_cli import variants
from native_s40strict_span_cli import SYMBOL
from native_s40strict_span_inputs_cli import verify

SPAN = "#include <span>\n"
TEXT = "#include <string_view>\n"
ABI = "#include <cx/native_stdexcept_abi.hpp>\n"
UNIT = "#include <cx/native_char_traits.hpp>\n"
ARRAY = "#include <array>\n"
SOURCES = ROOT / "sdk/runtime/include/cx"
BOTH = SPAN + TEXT


def positives():
    for name, prefix, other in (("abi", ABI, UNIT), ("fixed", ARRAY, TEXT), ("borrow", SPAN, TEXT)):
        yield name, prefix + other
        yield name + "-reverse", other + prefix
    yield "reinclude", BOTH + BOTH


def altered(file, old, new):
    text = (SOURCES / file).read_text()
    require(text.count("#pragma once") == text.count(old) == 1, file)
    return text.replace("#pragma once", "").replace(old, new)


def negatives():
    # Other opaque policy declarations have no independent definition proof.
    for name, text in variants():
        if name in ("later-default", "duplicate", "policy-hit", "specialized", "full-hit"):
            yield "opaque-" + name, text
    forward = "namespace std {template<class E> struct char_traits;}\n"
    view = "namespace std {template<class E,class F> class basic_string_view;}\n"
    yield "no-definition", ABI + forward + MAIN
    yield "no-alias", UNIT + forward + MAIN
    yield "third-forward", BOTH + forward + MAIN
    yield "no-default", SPAN + view + MAIN
    yield "no-borrower", view + TEXT + MAIN
    yield "no-borrower-reverse", TEXT + view + MAIN
    yield "unpaired-default", SPAN + ("namespace std {template<class C,class T=char_traits<C>> "
                                      "class basic_string_view;}\n") + MAIN
    yield "missing-alias", "#include <cx/native_string_fwd.hpp>\n" + TEXT + MAIN
    # Use the whole definition, including the partial specialization,
    # public aliases and out-of-range path. Change only the policy default.
    for name, wrong in (("fixed-policy", "char"), ("qualified-policy", "const Char"),
                        ("pointer-policy", "Char*")):
        yield name, SPAN + altered("native_string_view.hpp", "Traits=char_traits<Char>",
                                   f"Traits=char_traits<{wrong}>") + MAIN
    for name, statement in (
        ("unexpected", "namespace std {template<class E,class P=int> class unrelated;}"),
        ("extra-formation", "int accept(std::basic_string_view<char>*);"),
        ("extra-policy", "int accept(std::char_traits<char>*);"),
        ("next-policy", "int accept(std::char_traits<wchar_t>*);"),
        ("read", "int use() { std::span<int> v; return v.size(); }"),
        ("address", "auto get=&std::span<char>::data;"),
        ("make", "int use() { std::string_view v; std::span<const char> w(v); return w.size(); }"),
        ("throw", "int use() { throw 0; }"),
    ):
        yield name, BOTH + statement + "\n" + MAIN


def run(c):
    for name, prefix in positives():
        verify(c, name, prefix + MAIN, [SYMBOL] if SPAN in prefix else [])
        for suffix in (".deps.json", "-ordinary.deps.json"):
            path = c.work / (name + suffix)
            for header in ("native_char_traits.hpp", "native_string_fwd.hpp", "native_stdexcept_abi.hpp"):
                header_identity(c, path, header)
            if TEXT in prefix:
                header_identity(c, path, "native_string_view.hpp")
            if SPAN in prefix:
                header_identity(c, path, "native_span.hpp")
    for name, source in negatives():
        verify(c, name, source, None)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cxc", type=Path, required=True)
    p.add_argument("--directory", type=Path, required=True)
    p.add_argument("--runner", type=Path)
    args = p.parse_args()
    check = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    run(check)
    print(f"Strict declaration composition, {len(list(positives()))} pairs and {len(list(negatives()))} refusals")


if __name__ == "__main__":
    main()
