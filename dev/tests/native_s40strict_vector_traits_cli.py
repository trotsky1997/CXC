#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Isolate vector predicates before storage. This does not approve a vector lifetime."""
from pathlib import Path
import hashlib
import json
import re

from native_s40_check import ROOT, require
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf
from native_strict_new_types_cli import loadable


def mutate(text, before, after):
    require(text.count(before) == 1, ("test selector drift", before))
    return text.replace(before, after)


def controls(t):
    for label, source, replacement in (
        ("cv", "is_same<T,remove_cv_t<T>>", "is_same<T,T>"),
        ("bit", "!is_same<T,bool>", "!is_same<T,unsigned char>"),
        ("reference", "!is_reference<T>", "!is_lvalue_reference<T>"),
        ("array", "!array_type<T>", "array_type<T>"),
        ("object", "__is_object(T)", "__is_class(T)"),
        ("pair-key", "keyed_copy<pair<const K,V>>", "keyed_copy<pair<K,V>>"),
        ("pair-source", ",const pair<const K,V>&", ",pair<const K,V>&"),
        ("borrow", "declval<T&&>()", "declval<T&>()"),
        ("alignment", "alignof(T)<=16", "alignof(T)<=32"),
        ("destruct", "declval<T&>().~T()", "declval<T&>()"),
        ("byte", "is_same<T,unsigned char>", "is_same<T,signed char>"),
        ("pointer", "__is_convertible(U,T)", "__is_convertible(T,U)"),
        ("text", "__is_constructible(T,const std::string&)", "__is_constructible(T,std::string&)"),
        ("default", "class=void> struct forward_range", "class=int> struct forward_range"),
        ("formation", "typename It::iterator_category,decltype", "typename It::value_type,decltype"),
        ("step", "std::forward_iterator_tag", "std::input_iterator_tag"),
        ("ref-cv", "declval<It&>()),const T&", "declval<It&>()),T&&"),
        ("move", "std::move_iterator<const T*>", "std::move_iterator<T*>"),
        ("forward", "counted_string_input<T,decltype", "counted_string_input<It,decltype"),
        ("width", "__is_constructible(T,const unsigned long&)", "__is_constructible(T,const unsigned&)"),
        ("scalar", "wrapped_range_element<T,double,void>", "wrapped_range_element<T,float,void>"),
        ("counted", ": counted_string_input<T,const std::string&>", ": counted_string_input<T,std::string&>"),
        ("projection", "typename T::value_type,typename U::value_type", "typename T::value_type,typename T::value_type"),
        ("recursive", "recursive_values<T,U>::value", "recursive_values<U,T>::value"),
        ("wrapped", "__is_constructible(T,const U&)", "__is_constructible(U,const T&)"),
        ("overhead", " - 64)/sizeof(T)", " - 63)/sizeof(T)"),
        ("denominator", " - 64)/sizeof(T)", " - 64)/sizeof(char)"),
        ("overflow", "count > maximum_count<T>()", "count >= maximum_count<T>()"),
        ("zero", "if (!count ", "if (count "),
        ("bytes", "std::malloc(count*sizeof(T))", "std::malloc(count+sizeof(T))"),
    ):
        yield label, mutate(t, source, replacement)
    for label, extra in (
        ("layout", "static_assert(sizeof(V::element_shape<int>) > 0);"),
        ("selection", "static_assert(V::supported<unsigned char>::value);"),
        ("instantiation", "template struct V::copy_range_element<char,char>;"),
        ("query", "static_assert(V::maximum_count<int>() > 0);"),
        ("allocate", "unsigned char* live(){return V::allocate_bytes<unsigned char>(1);}"),
        ("extra-array", "template<class T> void extra(V::array_type<T>*);"),
        ("extra-predicate", "template<class T> void extra(V::moves_safely<T>*);"),
        ("extra-adapter", "template<class T> void extra(std::move_iterator<const T*>*);"),
        ("extra-pair", "template<class K,class V> void extra(cx::rt::pair<const K,V>*);"),
        ("extra-key", "template<class T,class U> void extra(V::recursive_values<T,U>*);"),
    ):
        yield label, t + extra.replace("V::", "cx::rt::finite_vector_detail::")


def main():
    parser = StrictCheck.parser(__doc__)
    parser.add_argument("--probe-production", action="store_true", help="Require <vector> to reach its own separate obligations")
    args = parser.parse_args()
    check = StrictCheck(__doc__, args)
    def component(name):
        if check.sysroot:
            return check.sysroot / "usr/lib/cxc" / ("freestanding-" + name) / "include/cx"
        return check.headers / "cx"

    if not check.sysroot:
        minimal = ROOT / "sdk/native-minimal"
        check.base += ["-ffreestanding", *["-I" + str(d) for d in sorted(minimal.glob("freestanding-*/include"))]]
    header = component("vector") / "native_vector.hpp"
    prefix, sep, _ = header.read_text().partition("template<class T> class owner {")
    require(sep and prefix.count("template<class T> unsigned char* allocate_bytes") == 1, "owner boundary")
    # Preserve all dependencies and the exact declarations. Close only
    # the namespace and remove the pragma when used as a main file.
    raw = mutate(prefix, "#pragma once\n", "") + "}\n"
    inputs = [component("string") / "native_char_string.hpp",
              component("functional") / "inline_object_slot.hpp",
              component("cstdlib") / "native_allocation_api.hpp",
              *(component("headers") / name for name in ("iterator_core.hpp", "utility_core.hpp",
                                                         "algorithm_primitives.hpp"))]
    tested = 0

    def pair(label, src, *, accepted=False, real=False):
        nonlocal tested
        path = check.work / (label + ".cpp")
        path.write_text(src + MAIN)
        ordinary = check.work / (label + ".ordinary.o")
        dep = check.work / (label + ".ordinary.json")
        check.run(label + "-ordinary", [*check.base, "--dependency-facts=" + str(dep), "-c", path, "-o", ordinary], 0)
        ledger = json.loads(dep.read_text())
        paths = {Path(i["path"]).resolve(): i["sha256"] for i in ledger["inputs"]}
        required = [*inputs, header, component("vector") / "native_vector_bool.hpp"] if real else inputs
        require(ledger["complete"] and ledger["accepted"] and ledger["objectBytes"] == ordinary.stat().st_size
                and all(paths.get(p) == hashlib.sha256(p.read_bytes()).hexdigest() for p in [path, *required]), label)
        obj, proof, diagnostics = check.compile_source(label, path, None if accepted else "", required=required)
        tested += 1
        if accepted:
            require(proof["inlineTags"] == [{"name": "_ZSt16default_sentinel", "bits": 0}]
                    and proof["inlineTagsVerified"] == 1 and proof["constantValueChecks"] >= 1 and physical_elf(obj, proof)
                    and loadable(obj) == loadable(ordinary) and proof["functions"] == proof["machineFunctions"] == 1
                    and not any(proof[k] for k in ("templateInstanceChecks", "templateCallChecks", "referenceBindings",
                                                   "runtimeCallChecks", "objectLifetimeChecks", "unsafe")), label)
            check.link_and_run(label, obj)
        else:
            require(not (check.work / (label + ".deps.json")).exists(), label)
        return diagnostics

    pair("checked-prefix", raw, accepted=True)
    renamed = raw
    for old in ("finite_vector_detail", "array_type", "element_shape", "moves_safely", "supported",
                "maximum_count", "allocate_bytes", "forward_range", "It", "count", "K", "T"):
        renamed = re.sub(r"\b" + old + r"\b", "other_" + old, renamed)
    pair("renamed", renamed, accepted=True)
    for name, case in controls(raw):
        pair(name, case)
    if args.probe_production:
        diagnostics = pair("vector", "#include <vector>\n", real=True)
        points = [(Path(r["file"]).name, r["line"]) for r in diagnostics if r["unsupported"]]
        require(points and points[0] == (header.name, prefix.count("\n") + 1)
                and any(name == "native_vector_bool.hpp" for name, _ in points), points)
    print("vector predicate ordinary/Strict pairs", tested, "header", hashlib.sha256(header.read_bytes()).hexdigest())


if __name__ == "__main__":
    main()
