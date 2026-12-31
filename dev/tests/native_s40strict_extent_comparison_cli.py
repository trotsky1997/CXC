#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Verify closed fixed-extent comparison and deduction declarations with no selected function."""
import argparse
import json
from pathlib import Path

from native_s40_check import NativeCheck, require
from native_s40strict_extent_record_cli import MAIN, header_identity, verify


BASE = """#include <cstddef>
namespace list {
template<class E,std::size_t L> struct slot { using type=E[L]; };
template<class E> struct slot<E,0> { using type=unsigned char; };
}
namespace items {
using Size=std::size_t;
template<class Element,Size Count> struct Box {
  using Ptr=const Element*;
  using Ref=const Element&;
  using Amount=Size;
  typename list::slot<Element,Count>::type storage;
  constexpr Ptr start()const noexcept {if constexpr(Count)return storage;else return nullptr;}
  constexpr Amount count()const noexcept {return Count;}
  [[nodiscard]] constexpr bool clear()const noexcept{return Count==0;}
  constexpr Ref operator[](Amount pos)const noexcept {if(pos>=Count)__builtin_trap();return start()[pos];}
};
}
"""
COMPARE = """namespace items {
template<class Item,Size Extent>
constexpr bool operator==(const Box<Item,Extent>& x,const Box<Item,Extent>& y){
 if constexpr(Extent)for(Size k=0;k<Extent;++k)if(!(x[k]==y[k]))return false;
 return true;
}
template<class Item,Size Extent> requires(__is_integral(Item))
constexpr bool operator<(const Box<Item,Extent>& x,const Box<Item,Extent>& y) {
 for(Size k=0;k<Extent;++k){if(x[k]<y[k])return true;if(y[k]<x[k])return false;}
 return false;
}
template<class Item,Size Extent> requires(__is_integral(Item))
constexpr bool operator>(const Box<Item,Extent>& x,const Box<Item,Extent>& y){return y<x;}
template<class Item,Size Extent> requires(__is_integral(Item))
constexpr bool operator<=(const Box<Item,Extent>& x,const Box<Item,Extent>& y){return !(y<x);}
template<class Item,Size Extent> requires(__is_integral(Item))
constexpr bool operator>=(const Box<Item,Extent>& x,const Box<Item,Extent>& y){return !(x<y);}
}
"""
GUIDE = """namespace items {
template<class L,class... R> requires ((cx::rt::is_same<L,R>::value) && ...)
Box(L,R...) -> Box<L,1+sizeof...(R)>;
}
"""
TRAIT = "#include <cx/same_type_patterns.hpp>\n"
ALL = TRAIT + BASE + GUIDE + COMPARE
OP = "template<class Item,Size Extent>"
EQUAL, LESS, GREATER, ATMOST, ATLEAST = [OP + part for part in COMPARE.split(OP)[1:]]
SELECTIONS = "namespace items {\n"


def positives():
    yield "guide", TRAIT + BASE + GUIDE + MAIN
    yield "equal", BASE + SELECTIONS + EQUAL + "}\n" + MAIN
    yield "less", BASE + SELECTIONS + LESS + "}\n" + MAIN
    yield "all", ALL + MAIN
    yield "renamed", (ALL.replace("Box", "Grid").replace("Size", "Width").replace("Item", "Value")
                      .replace("Extent", "Depth").replace("items", "coords") + MAIN)


def negatives():
    for name, old, new in (
        ("eq-absent", "if constexpr(Extent)", ""),
        ("eq-false", "if constexpr(Extent)", "if constexpr(!Extent)"),
        ("eq-invert", "!(x[k]==y[k])", "x[k]==y[k]"),
        ("eq-alias", "!(x[k]==y[k])", "!(x[k]==x[k])"),
        ("eq-first", "!(x[k]==y[k])", "!(x[0]==y[0])"),
        ("eq-success", "return true;", "return false;"),
        ("eq-index", "Size k=0", "Size k=1"),
        ("eq-end", "k<Extent", "k<=Extent"),
        ("eq-step", "++k", "--k"),
        ("eq-extent", "Extent>& y", "Extent+1>& y"),
        ("eq-nonconst", "const Box<Item,Extent>& y", "Box<Item,Extent>& y"),
        ("eq-no-ref", "const Box<Item,Extent>& x", "const Box<Item,Extent> x"),
    ):
        require(EQUAL.count(old) == 1, name)
        yield name, BASE + COMPARE.replace(EQUAL, EQUAL.replace(old, new)) + MAIN
    for name, old, new in (
        ("different-type", "__is_integral(Item)", "__is_class(Item)"),
        ("unguarded", "requires(__is_integral(Item))", ""),
        ("wrong-order", "y[k]<x[k]", "x[k]<y[k]"),
        ("wrong-index", "y[k]<x[k]", "y[k]<x[0]"),
        ("wrong-result", "return true;", "return false;"),
        ("past-end", "k<Extent", "k<=Extent"),
        ("missing-reverse", "if(y[k]<x[k])return false;", ""),
    ):
        require(LESS.count(old) == 1, name)
        yield name, BASE + COMPARE.replace(LESS, LESS.replace(old, new)) + MAIN
    yield "forward-greater", BASE + COMPARE.replace("return y<x;", "return x<y;") + MAIN
    yield "forward-most", BASE + COMPARE.replace("!(y<x)", "!(x<y)") + MAIN
    yield "forward-least", BASE + COMPARE.replace("!(x<y)", "!(y<x)") + MAIN
    yield "without-less", BASE + COMPARE.replace(LESS, "") + MAIN
    yield "no-const-index", BASE.replace("pos)const", "pos)") + COMPARE + MAIN
    for name, old, new in (
        ("guide-short", "1+sizeof...", "sizeof..."),
        ("guide-long", "1+sizeof...", "2+sizeof..."),
        ("guide-constant", "1+sizeof...(R)", "1"),
        ("guide-any", " && ...", " || ..."),
        ("guide-same", "is_same<L,R>", "is_same<R,R>"),
        ("guide-guard", "requires ((cx::rt::is_same<L,R>::value) && ...)", ""),
        ("guide-ref", "Box(L,R...)", "Box(L&,R...)"),
    ):
        require(GUIDE.count(old) == 1, name)
        yield name, ALL.replace(GUIDE, GUIDE.replace(old, new)) + MAIN
    yield "instantiate", ALL + "template bool items::operator==<int,2>(const items::Box<int,2>&,const items::Box<int,2>&);\n" + MAIN
    yield "address", ALL + "auto escape(){return &items::operator==<int,2>;}\n" + MAIN
    yield "selected", ALL + "int main(){items::Box<int,2> b{{42,3}};return b==b?42:1;}\n"
    yield "ctad", ALL + "int main(){items::Box b{42,3};return b[0];}\n"
    yield "extra", ALL + "namespace items{template<class A,Size S> int extra(Box<A,S>*);}\n" + MAIN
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
        first = next(i for i, line in enumerate(lines, 1) if "operator==(const array<" in line)
        stop = next(i for i, line in enumerate(lines, 1) if " struct tuple_size;" in line)
        require(0 < first < stop and not any(Path(row["file"]).name == header.name and
                first <= row["line"] < stop for row in issues), name)
    elif name == "instantiate":
        require(any("explicit instantiation of a declaration-only extent comparison" in row["message"]
                    for row in issues), name)
    elif name in ("address", "selected", "extra"):
        require(any("specialization" in row["message"] for row in issues), name)
    else:
        require(any(Path(row["file"]) == src and "template" in row["message"] and row["line"]
                    for row in issues), name)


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
    print(f"Strict extent comparison, {len(list(positives()))} pairs and {len(list(negatives()))} refusals")


if __name__ == "__main__":
    main()
