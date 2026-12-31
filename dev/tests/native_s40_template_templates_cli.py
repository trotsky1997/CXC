#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Real C++26 and C++29 concept and variable template arguments on ordinary Native."""
import argparse
import ast
import json
from pathlib import Path

from native_s40_check import NativeCheck, require


PROBE = """#include <concepts>
template<class T> inline constexpr int bytes=sizeof(T);
template<template<class> concept P,template<class> auto V,P T>
constexpr auto result(T){return V<T>;}
static_assert(result<std::integral,bytes>(3)==sizeof(int));
int main(){return result<std::integral,bytes>(char{})!=1;}"""

DECLS = """template<class T> concept small = sizeof(T)<8;
template<class T> concept big = sizeof(T)>=8;
template<class T> struct Tag {};
template<class T> inline constexpr long adjust = 40+sizeof(T);
template<class T> inline constexpr long other = 38+sizeof(T);
template<class A,class B> inline constexpr long linked = sizeof(A)+sizeof(B);
template<class A,class B> concept multi = true;
template<template<class> concept P,template<class> auto V,P T>
constexpr auto use(T) {return V<T>;}
"""
CASES = {
    "forward": """template<template<class> concept P,template<class> auto V,class T>
int forward_to(T x){return use<P,V>(x);}
static_assert(use<small,adjust>(3)==44);
int main(){return forward_to<small,other>(1);}""",
    "storage": """template<class T> inline T counter=12;
template<template<class> auto V> int change(){V<int> +=15;return ++V<int>;}
int main(){const int value=change<counter>();return value+counter<int>-14;}""",
    "overloads": """template<template<class> concept C> int pick(int x){return C<int>?x:0;}
template<template<class> auto V> int pick(int x){return V<char>;}
template<template<class> class T> int pick(int x){return 0;}
int main(){return pick<small>(1)+pick<adjust>(5)+pick<Tag>(0);}""",
    "class": """template<template<class> concept P,template<class> auto V>
struct Data {template<P T> static constexpr int call(T t){return V<T>;}};
int main(){return Data<small,other>::call(1);}""",
    "constraint": """template<template<class> concept P,class T> requires P<T>
constexpr int test(T x){return x;}
template<template<class> concept P,class T> constexpr bool check(){return P<T>;}
static_assert(!check<small,long>() && check<big,long>());
int main(){return test<small>(42);}""",
    "sfinae": """template<template<class> concept C,C T> int check(T){return 7;}
template<template<class> concept C> int check(...){return 42;}
int main(){return check<big>(0);}""",
    "two": """template<template<class,class> concept C,template<class,class> auto V>
int sum(){return C<int,char>?V<int,char>+37:0;}
int main(){return sum<multi,linked>();}""",
    "integer": """template<int N> concept positive=N>0;
template<int N> constexpr int twice=2*N;
template<template<int> concept C,template<int> auto V,int N>
int f(){return C<N>?V<N>:7;}int main(){return f<positive,twice,21>();}""",
}
INVALID = {
    "unsatisfied": "use<big,other>(1)",
    "variable_as_concept": "use<adjust,other>(1)",
    "concept_as_variable": "use<small,big>(1)",
    "class_as_variable": "use<small,Tag>(1)",
    "class_as_concept": "use<Tag,other>(1)",
    "arity_concept": "use<multi,other>(1)",
    "arity_variable": "use<small,linked>(1)",
}


def write(check, name, body):
    source = check.work / (name + ".cpp")
    source.write_text(body + "\n")
    return source


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner")
    parser.add_argument("--cx-root", type=Path, help="cross-check the selected CX catalog probe byte for byte")
    args = parser.parse_args()
    if args.cx_root:
        catalog = (args.cx_root / "src/feature_catalog.cpp").read_text()
        entry = catalog.split('{"template-parameters",', 1)[1].split('{},', 1)[0].strip()
        require(ast.literal_eval("(" + entry + ")") == ("c++26", PROBE), "CX probe changed")
    args.directory.mkdir(parents=True, exist_ok=False)
    for edition in (23, 26, 29):
        check = NativeCheck(args.compiler, args.directory / str(edition), args.runner, edition=edition)
        check.base += ["-nostdinc", "-nostdinc++"]
        if edition == 23:
            source = write(check, "earlier_edition", PROBE)
            diag = check.work / "earlier.diag.json"
            obj = check.work / "earlier.o"
            check.run("earlier", [*check.base, f"--diagnostic-facts={diag}", "-c", source, "-o", obj], expected=1)
            report = json.loads(diag.read_text())
            first = report["diagnostics"][0]
            require(report["complete"] and not report["accepted"] and not obj.exists() and
                    first["stage"] == "parse" and first["location"]["line"] == 3, report)
            continue
        probe = check.compile_source(write(check, "catalog", PROBE))
        check.link_and_run("catalog", [probe], expected=0)
        if edition == 26:
            continue
        for label, body in CASES.items():
            obj = check.compile_source(write(check, label, DECLS + body))
            check.link_and_run(label, [obj])
        for label, expression in INVALID.items():
            check.reject_semantic(write(check, label, DECLS + "int main(){return " + expression + ";}"),
                                  "no viable function for the call")
        for label, expression in {"specialization": "small<int>,other", "value": "small,other<int>"}.items():
            check.reject_semantic(write(check, label, DECLS + "int main(){return use<" + expression + ">(1);}"),
                                  "a template template-argument that names no template")
        for kind, param in (("auto", "variable"), ("concept", "concept")):
            check.reject_semantic(write(check, "body_arity_" + kind, DECLS +
                                        "template<template<class> " + kind + " V> int read(){return V<int,char>;}"),
                                  "a " + param + " template parameter requires matching arguments")


if __name__ == "__main__":
    main()
