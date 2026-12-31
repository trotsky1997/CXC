#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Semantic identities for declaration-only transformations and imported predicates."""

import argparse
import json
from pathlib import Path

from native_s40_check import NativeCheck, require

SHAPES = """#include <cx/type_traits_core.hpp>
namespace fact {
using cx::rt::is_same;
using cx::rt::is_lvalue_reference;
using cx::rt::is_reference;
using cx::rt::is_const;
using cx::rt::is_pointer;
using cx::rt::bool_constant;
template<class A,class B> inline constexpr bool identical=is_same<A,B>::value;
template<class T> inline constexpr bool ref=is_reference<T>::value;
template<class U> inline constexpr bool lref=is_lvalue_reference<U>::value;
template<class V> inline constexpr bool fixed=is_const<V>::value;
template<class W> inline constexpr bool star=is_pointer<W>::value;
template<class T> struct borrow { using value=__add_lvalue_reference(T); };
template<class A> struct ptr { using type=__add_pointer(A); };
template<class B> struct norm { using base=__decay(B); };
template<class Param> using plain=typename norm<Param>::base;
template<class C> struct element { using stripped=__remove_extent(C); };
template<class U> struct enumeration : bool_constant<__is_enum(U)> {};
namespace detail {
template<class U,bool Valid> struct pick {};
template<class U> struct pick<U,true>{using chosen=__underlying_type(U);};
}
template<class Input> struct inspect : detail::pick<Input,enumeration<Input>::value> {};
template<class X> using result=typename inspect<X>::chosen;
}
"""
MAIN = "int main(){return 42;}\n"


def invalid():
    for label, old, new in (
        ("reversed", "is_same<A,B>", "is_same<B,A>"),
        ("wrong-name", "is_pointer<W>::value", "is_pointer<W>::missing"),
        ("wrong-unary", "is_const<V>", "is_const<const V>"),
        ("false-specialization", "pick<U,true>", "pick<U,false>"),
        ("wrong-enum-query", "__is_enum(U)", "__is_integral(U)"),
        ("wrong-projection", "__underlying_type(U)", "__add_pointer(U)"),
        ("different-operand", "enumeration<Input>", "enumeration<Input*>"),
        ("unguarded", "enumeration<Input>::value", "true"),
        ("wrong-result", "inspect<X>::chosen", "inspect<X>::other"),
        ("constant-decay", "__decay(B)", "__decay(int)"),
        ("qualified-input", "__remove_extent(C)", "__remove_extent(const C)"),
        ("ignored-input", "__add_pointer(A)", "__add_pointer(int)"),
        ("runtime-field", "struct borrow {", "struct borrow { int stored;"),
        ("arbitrary-result", "norm<Param>::base", "norm<Param>::missing"),
    ):
        require(SHAPES.count(old) == 1, label)
        yield label, SHAPES.replace(old, new) + MAIN
    yield "use-transform", SHAPES + "using Target=fact::plain<int>;\n" + MAIN
    yield "concrete-enum", SHAPES + "enum class Tag:unsigned char{zero};using T=fact::result<Tag>;\n" + MAIN
    yield "explicit-wrapper", SHAPES + "template struct fact::borrow<int>;\n" + MAIN
    yield "read-imported", SHAPES + "int main(){return fact::star<int*>?42:1;}\n"


def compile_all(check):
    for name, text in [("types", SHAPES + MAIN), *invalid()]:
        source = check.work / (name + ".cpp")
        source.write_text(text)
        negative = name != "types"
        ordinary = check.compile_source(source, name + "-ordinary", course_object=True)
        if not negative:
            check.link_and_run("ordinary", [ordinary])
        obj = source.with_suffix(".obj")
        report = source.with_suffix(".safety.jsonl")
        check.run(name, [*check.base, "--strict", f"--safety-report={report}", "-c", source, "-o", obj],
                  expected=int(negative))
        rows = [json.loads(line) for line in report.read_text().splitlines()]
        summary, = (row for row in rows if row["kind"] == "summary")
        if negative:
            reasons = [row["message"] for row in rows if row.get("code") == "CXN0001" and row.get("unsupported")]
            require(not summary["accepted"] and not obj.exists() and reasons, (name, rows))
            if name in {"use-transform", "concrete-enum", "explicit-wrapper", "read-imported"}:
                require(any("predicate" in message for message in reasons), (name, reasons))
            continue
        require(summary["accepted"] and summary["objectBytes"] == obj.stat().st_size and
                all(summary["validated" + stage] for stage in ("LowIR", "ABI", "Machine", "Object")), summary)
        require(all(summary[k] == 1 for k in ("functions", "sourceFunctionsChecked", "abiFunctions",
                "machineFunctions")) and summary["lookupIdentityChecks"] >= 7 and
                summary["typeOnlySelectorEmptyPrimaryChecks"] == 2 and
                summary["typeOnlyTemplatePartialChecks"] == 8 and
                summary["typeOnlyForwardAliasChecks"] == 6, summary)
        check.link_and_run("strict", [obj])


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--cxc", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    compile_all(check)
    print("Strict transformations, enum selector and imported values PASS")


if __name__ == "__main__":
    main()
