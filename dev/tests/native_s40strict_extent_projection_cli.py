#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Verify fixed-extent scalar and indexed projections without instantiation."""
import argparse
import json
from pathlib import Path

from native_s40_check import NativeCheck, require
from native_s40strict_extent_record_cli import MAIN, header_identity, verify

RECORD = """#include <cstddef>
#include <cx/utility_core.hpp>
namespace list {
template<class E,std::size_t L> struct slot { using type=E[L]; };
template<class E> struct slot<E,0> { using type=unsigned char; };
}
namespace items {
using Size=std::size_t;
using cx::rt::move;
template<class Element,Size Count> struct Box {
  using Ptr=Element*;
  using Ref=Element&;
  using Cptr=const Element*;
  using Cref=const Element&;
  using Amount=Size;
  typename list::slot<Element,Count>::type storage;
  constexpr Ptr start()noexcept {if constexpr(Count)return storage;else return nullptr;}
  constexpr Cptr start()const noexcept {if constexpr(Count)return storage;else return nullptr;}
  constexpr Ref operator[](Amount pos)noexcept {if(pos>=Count)__builtin_trap();return start()[pos];}
  constexpr Cref operator[](Amount pos)const noexcept {if(pos>=Count)__builtin_trap();return start()[pos];}
};
}
"""
PROJECTION = """namespace items {
using cx::rt::integral_constant;
template<class T> struct Length;
template<Size I,class T> struct ValueAt;
template<class E,Size L> struct Length<Box<E,L>>:integral_constant<Size,L>{};
template<Size P,class E,Size L> struct ValueAt<P,Box<E,L>> {
    static_assert(P<L,"index outside extent");
    using type=E;
};
}
"""
ACCESS = """namespace items {
template<Size I,class T,Size N> constexpr T& index(Box<T,N>& value) noexcept {
    static_assert(I<N,"bound");return value[I];
}
template<Size I,class T,Size N> constexpr const T& index(const Box<T,N>& value) noexcept {
    static_assert(I<N,"bound");return value[I];
}
template<Size I,class T,Size N> constexpr T&& index(Box<T,N>&& value) noexcept {
    return items::move(items::index<I>(value));
}
template<Size I,class T,Size N> constexpr const T&& index(const Box<T,N>&& value) noexcept {
    return items::move(items::index<I>(value));
}
}
"""
ALL = RECORD + PROJECTION + ACCESS


def repeated(count):
    accessor = """template<Size I,class T,Size N>
constexpr const T& read%d(const Box<T,N>& a)noexcept {static_assert(I<N);return a[I];}
"""
    return RECORD + "namespace items {\n" + "".join(accessor % i for i in range(count)) + "}\n" + MAIN


def positives():
    yield "projection", RECORD + PROJECTION + MAIN
    yield "access", RECORD + ACCESS + MAIN
    yield "all", ALL + MAIN
    yield "renamed", (ALL.replace("Length", "CountOf").replace("ValueAt", "Indexed").replace("index(", "obtain(")
                      .replace("::index<", "::obtain<").replace("items", "library") + MAIN)
    # One miss and n-1 repeated requests for exactly the same semantic key.
    for count in (3, 4, 5, 255):
        yield f"repeat-{count}", repeated(count)


def negatives():
    for name, old, new in (
        ("ordered-index", "P<L", "P<=L"),
        ("inverted-index", "P<L", "P>L"),
        ("absent-assert", 'static_assert(P<L,"index outside extent");', ""),
        ("wrong-alias", "using type=E;", "using type=E*;"),
        ("zero-base", "constant<Size,L>", "constant<Size,0>"),
        ("long-base", "constant<Size,L>", "constant<Size,L+1>"),
        ("changed-record", "Length<Box<E,L>>", "Length<Box<const E,L>>"),
        ("renumbered", "ValueAt<P,Box<E,L>>", "ValueAt<P,Box<E*,L>>"),
        ("member", "constant<Size,L>{};", "constant<Size,L>{int data;};"),
        ("storage", "using type=E;", "using type=E; static int state;"),
        ("unmeasured", "constant<Size,L>", "constant<int,L>"),
    ):
        require(PROJECTION.count(old) == 1, name)
        yield name, RECORD + PROJECTION.replace(old, new) + MAIN
    for name, old, new in (
        ("index-end", "I<N", "I<=N"),
        ("wrong-index", "value[I]", "value[0]"),
        ("past-end", "value[I]", "value[N]"),
        ("unguarded", 'static_assert(I<N,"bound");', ""),
        ("misdirected", "index<I>(value)", "index<N>(value)"),
        ("lost-move", "items::move(items::index<I>(value))", "items::index<I>(value)"),
        ("extra-effect", "return value[I]", "value[0]=value[I];return value[I]"),
        ("no-const", "const T& index", "T& index"),
        ("untyped", "T& index(Box<T,N>&", "T& index(Box<T,N+1>&"),
        ("trailing-constraint", "noexcept {", "noexcept requires(true) {"),
    ):
        require(old in ACCESS, name)
        yield name, RECORD + ACCESS.replace(old, new, 1) + MAIN
    one = ACCESS.split("template<Size I,class T,Size N> constexpr const T&")[0] + "}\n"
    yield "borrowed", RECORD + one + "auto address(){return &items::index<0,int,2>;}\n" + MAIN
    yield "instantiate", RECORD + one + "template int& items::index<0,int,2>(items::Box<int,2>&) noexcept;\n" + MAIN
    yield "selected", ALL + "int main(){items::Box<int,2> b{{42,0}};return items::index<0>(b);}\n"
    yield "read-size", ALL + "static_assert(items::Length<items::Box<int,2>>::value==2);\n" + MAIN
    yield "form-type", ALL + "using Target=items::ValueAt<0,items::Box<int,2>>::type;\n" + MAIN
    yield "extra", ALL + "namespace items {template<Size I,class T,Size N> int consume(Box<T,N>*);}\n" + MAIN
    yield "unrelated", ALL + "namespace items {template<class T>struct Length<const T>{};}\n" + MAIN
    yield "saturated", repeated(256)
    yield "over", repeated(257)
    for header in ("array", "algorithm"):
        yield "sdk-" + header, f"#include <{header}>\nint unsafe(){{throw 1;}}\n" + MAIN


def refuse(c, name, text):
    src = c.work / f"{name}.cpp"
    src.write_text(text)
    c.compile_source(src, name + "-ordinary", course_object=True)
    obj, report, deps = [src.with_suffix(suffix) for suffix in (".obj", ".safety.jsonl", ".deps.json")]
    c.run(name, [*c.base, "--strict", f"--safety-report={report}", f"--dependency-facts={deps}",
                 "-c", src, "-o", obj], expected=1)
    rows = [json.loads(r) for r in report.read_text().splitlines()]
    issues = [r for r in rows if r.get("code") == "CXN0001" and r["unsupported"]]
    require(issues and rows[-1]["kind"] == "summary" and not rows[-1]["accepted"] and not obj.exists() and
            not deps.exists() and not rows[-1]["objectBytes"], name)
    if name.startswith("sdk-"):
        header = header_identity(c, c.work / f"{name}-ordinary.deps.json", "array.hpp")
        lines = header.read_text().splitlines()
        first = next(i for i, line in enumerate(lines, 1) if "struct tuple_size;" in line)
        stop = next(i for i, line in enumerate(lines, 1) if "namespace __cx_array" in line)
        require(0 < first < stop and not any(Path(row["file"]).name == header.name and
                first <= row["line"] < stop for row in issues), name)
    elif name in ("saturated", "over"):
        require(any("saturated dependent request count" in r["message"] for r in issues), name)
    elif name == "instantiate":
        require(any("explicit instantiation of a declaration-only extent projection" in r["message"]
                    for r in issues), name)
    elif name in ("borrowed", "selected", "read-size", "form-type", "extra"):
        require(any("specialization" in r["message"] for r in issues), name)
    else:
        require(any(Path(r["file"]) == src and r["line"] and "template" in r["message"] for r in issues), name)


def run(c):
    for name, text in positives():
        verify(c, name, text, True)
    for name, text in negatives():
        refuse(c, name, text)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cxc", type=Path, required=True)
    p.add_argument("--directory", type=Path, required=True)
    p.add_argument("--runner", type=Path)
    args = p.parse_args()
    c = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    c.base += ["-nostdinc", "-nostdinc++"]
    run(c)
    print(f"Strict indexed projections, {len(list(positives()))} pairs and {len(list(negatives()))} refusals")


if __name__ == "__main__":
    main()
