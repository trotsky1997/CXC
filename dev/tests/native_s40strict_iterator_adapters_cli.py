#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Dormant cursor declarations. Require identical physical sections, one empty sentinel and no selected cursor."""
from pathlib import Path
import hashlib
import json
import re

from native_s40_check import ROOT, require
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf
from native_strict_new_types_cli import loadable

REAL = "#include <iterator>\n"


def mutate(text, before, after):
    require(text.count(before) == 1, ("test selector drift", before))
    return text.replace(before, after)


def controls(t):
    partial, sep, _ = t.partition("template<class C,class Traits=char_traits<C>> class istreambuf_iterator {")
    require(bool(sep), "missing input cursor")
    yield "truncated-family", partial + "}\n"
    for label, source, replacement in (
        ("reference", "is_lvalue_reference<source_reference>", "is_lvalue_reference<Iterator>"),
        ("category", "iterator_category=random_access_iterator_tag;", "iterator_category=forward_iterator_tag;"),
        ("exception", "noexcept(*current_)", "noexcept(++current_)"),
        ("move-copy", "current_(cx::rt::move(base))", "current_(base)"),
        ("extra-read", "return static_cast<reference>(*current_);", "(void)*current_;return static_cast<reference>(*current_);"),
        ("subscript", "return static_cast<reference>(current_[n]);", "return static_cast<reference>(current_[n+1]);"),
        ("wrong-zero", "current_ ? 0 :", "current_ ? 1 :"),
        ("selection", "return move_iterator<It>(cx::rt::move(position));", "return move_iterator<It>(position);"),
        ("factory-cv", "make_move_iterator(It position)", "make_move_iterator(const It position)"),
        ("volatile", "default_sentinel_t default_sentinel{}", "default_sentinel_t default_sentinel{}; volatile int state{}"),
        ("sentinel-copy", "default_sentinel{};", "default_sentinel{}; inline constexpr default_sentinel_t duplicate{};"),
        ("readable", "if (!count_) __builtin_trap();", "if (count_) __builtin_trap();"),
        ("negative-range", "if (count<0)", "if (count<=0)"),
        ("swap-constraint", "operator--() requires(bidirectional)", "operator--() requires(random)"),
        ("single-pass", "if constexpr (single)", "if constexpr (random)"),
        ("rollback", "catch (...) { ++count_; throw; }", "catch (...) { --count_; throw; }"),
        ("wrong-distance", "other.count_-count_", "count_-other.count_"),
        ("overflow", "count_>__PTRDIFF_MAX__+n", "count_>=__PTRDIFF_MAX__+n"),
        ("index-bound", "if (n>=count_)", "if (n>count_)"),
        ("guide", "(Iterator,D) -> counted_iterator<Iterator>", "(Iterator,D) -> counted_iterator<D>"),
        ("array-end", "return owner+N;", "return owner+N-1;"),
        ("array-size", "return N;", "return N+1;"),
        ("projection", "decltype(owner.end()) {\n    return owner.end();\n}\n// Actual", "decltype(owner.end()) {\n    return owner.begin();\n}\n// Actual"),
        ("reverse-step", "operator++(){--current;", "operator++(){++current;"),
        ("reverse-difference", "return other.current-current;", "return current-other.current;"),
        ("reverse-address", "return previous.operator->();", "return previous;"),
        ("output-address", ": container(__builtin_addressof(owner))", ": container(&owner)"),
        ("output-overload", "container->push_back(item)", "container->push_front(item)"),
        ("output-position", "position_=container_->insert(position_,item);++position_", "position_=container_->insert(position_,item);--position_"),
        ("wrong-proxy", "return proxy(Traits::to_char_type(buffer_->sbumpc()))", "return proxy(Traits::to_char_type(buffer_->sgetc()))"),
        ("stream-source", "basic_istream<C,Traits>;", "basic_streambuf<C,Traits>;"),
        ("stream-width", "basic_streambuf<C,Traits>*", "basic_streambuf<char,Traits>*"),
        ("stream-end", "return !buffer_ ||", "return !buffer_ &&"),
        ("stream-concrete", "using char_type=C;", "using char_type=char;"),
        ("stream-extra", "C value_;", "C value_; C extra_;"),
    ):
        yield label, mutate(t, source, replacement)
    for label, extra in (
        ("extra-dependent", "template<class U> void consume(std::move_iterator<U>*);"),
        ("extra-stream", "template<class C,class T> void consume(std::basic_streambuf<C,T>*);"),
        ("extra-reverse", "template<class T> void borrow(std::reverse_iterator<T>*);"),
        ("unevaluated", "using C=decltype(std::make_move_iterator((int*)nullptr));"),
        ("layout", "static_assert(sizeof(std::counted_iterator<int*>) > 0);"),
        ("address", "int live(){return &std::default_sentinel != nullptr;}"),
        ("read", "int live(int*p){return *std::move_iterator<int*>(p);}"),
        ("actual", "int live(int*p){return *std::counted_iterator<int*>(p,1);}"),
        ("storage", "std::reverse_iterator<int*> value{};"),
        ("begin-use", "int live(){int x[2]={};return *std::begin(x);}"),
        ("array-call", "int live(){int a[42];return int(std::size(a));}"),
        ("explicit", "template class std::reverse_iterator<int*>;"),
    ):
        yield label, REAL + extra


def main():
    parser = StrictCheck.parser(__doc__)
    parser.add_argument("--probe-production", action="store_true", help="Require <vector> to reach its own separate obligations")
    args = parser.parse_args()
    check = StrictCheck(__doc__, args)
    if check.sysroot:
        headers = runtime = check.headers
    else:
        minimal = ROOT / "sdk/native-minimal"
        headers, runtime = minimal / "freestanding-headers/include", check.headers
        check.base += ["-ffreestanding", *["-I" + str(d) for d in sorted(minimal.glob("freestanding-*/include"))]]
    header = headers / "iterator"
    inputs = [headers / "iosfwd", runtime / "cx/iterator_core.hpp", runtime / "cx/utility_core.hpp",
              runtime / "cx/iosfwd_declarations.hpp"]
    raw = header.read_text()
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
        required = [*inputs, header] if real else inputs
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

    pair("iterator", REAL, accepted=True, real=True)
    pair("before", "#include <iosfwd>\n" + REAL, accepted=True, real=True)
    # Keep the member protocols, change local and declaration names.
    renamed = raw
    for old in ("Iterator", "move_iterator", "counted_iterator", "Traits", "current_", "count_", "n", "position_", "ended"):
        renamed = re.sub(r"\b" + old + r"\b", "other_" + old, renamed)
    pair("renamed", renamed, accepted=True)
    for name, case in controls(raw):
        pair(name, case, real=case.startswith(REAL))
    if args.probe_production:
        diagnostics = pair("vector", "#include <vector>\n", real=True)
        names = [Path(row["file"]).name for row in diagnostics if row["unsupported"]]
        require("iterator" not in names and "native_vector.hpp" in names, names)
    print("cursor ordinary/Strict pairs", tested)


if __name__ == "__main__":
    main()
