#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Prove the selected bounded view declarations. Do not license borrowed pointers."""
import argparse
import hashlib
import json
from pathlib import Path
import re

from native_s40_check import NativeCheck, ROOT, require
from native_s40strict_extent_record_cli import MAIN, header_identity
from native_s40strict_span_inputs_cli import verify

PUBLIC = ROOT / "sdk/native-minimal/freestanding-headers/include/span"
OWNER = ROOT / "sdk/runtime/include/cx/native_span.hpp"
PREAMBLE = "#include <span>\n"
SYMBOL = "_ZSt14dynamic_extent"


def sample():
    # Keep the whole live declaration, including constraints, protected
    # operations and both byte views. Only the header guard is file-local.
    text = OWNER.read_text()
    require(text.count("#pragma once") == 1, OWNER)
    return text.replace("#pragma once", "")


def positives():
    yield "public", PREAMBLE
    yield "component", "#include <cx/native_span.hpp>\n"
    yield "repeat", "#include <array>\n" + PREAMBLE * 2
    body = sample()
    for name, other in [("span", "Borrow"), ("count_", "length_"), ("pointer_", "head_"),
                        ("compatible", "can_share"), ("max_count", "limit"), ("offset", "advance"),
                        ("valid", "bounded"), ("try_subspan", "try_slice"), ("as_bytes", "inspect_bytes"),
                        ("as_writable_bytes", "edit_bytes"), ("Extent", "Width"), ("T", "Item")]:
        body = re.sub(r"\b" + name + r"\b", other, body)
    yield "renamed", body


def mutations():
    # The ordinary compiler must accept every change below, including
    # changes in deferred bodies that would fail if they were selected.
    for label, old, new in (
        ("default-length", "Extent=dynamic_extent", "Extent=0"),
        ("trait", "!cx::rt::is_reference<T>", "!cx::rt::is_const<T>"),
        ("volatile", "typename cx::rt::remove_volatile<T>", "typename cx::rt::remove_const<T>"),
        ("trait-or", "__is_object(T) &&", "__is_object(T) ||"),
        ("alignment", "alignof(T)<=16", "alignof(T)<=32"),
        ("limit", "/sizeof(T);", "/sizeof(int);"),
        ("wrong-maximum", "Extent<=max_count", "Extent>=max_count"),
        ("uninitialized", "pointer_=nullptr", "pointer_"),
        ("wrong-initial-count", "count_=0", "count_=1"),
        ("pointer-test", "pointer!=nullptr", "pointer==nullptr"),
        ("count-range", "count<=max_count", "count>=max_count"),
        ("count-mismatch", "count==Extent", "count!=Extent"),
        ("pointer-offset", "pointer_+n;", "pointer_-n;"),
        ("exposed-count", "extent=Extent;", "extent=dynamic_extent;"),
        ("default-constructor", "Extent==0)", "Extent!=0)"),
        ("inverted-check", "if(!valid(data,count))__builtin_trap();", "if(valid(data,count))__builtin_trap();"),
        ("bad-count", ":pointer_(data),count_(count)", ":pointer_(data),count_(0)"),
        ("deduced-width", ":span(source,N)", ":span(source,N+1)"),
        ("removed-delete", "span(array<U,N>&&) = delete;", "span(array<U,N>&&);"),
        ("inverted-delete", "!cx::rt::is_const<T>::value", "cx::rt::is_const<T>::value"),
        ("bool-source", "!cx::rt::is_same<U,bool>", "!cx::rt::is_same<U,int>"),
        ("reverse", "compatible<U,T>", "compatible<T,U>"),
        ("const-qualification", "compatible<const U,T>", "compatible<U,T>"),
        ("text-element", "is_same<T,const char>", "is_same<T,char>"),
        ("conversion-explicit", "&& N==dynamic_extent", "|| N==dynamic_extent"),
        ("conversion-width", "Extent==N || N==dynamic_extent", "Extent==N || N!=dynamic_extent"),
        ("other-method", "span(source.data(),source.size())", "span(source.begin(),source.size())"),
        ("wrong-byte-size", "count_*sizeof(T)", "count_*sizeof(char)"),
        ("end", "offset(count_)", "offset(0)"),
        ("unchecked-index", "index>=count_", "index>count_"),
        ("front", "(*this)[0]", "(*this)[1]"),
        ("back", "(*this)[count_-1]", "(*this)[count_]"),
        ("failure-value", "if(!valid(data,count))return false;", "if(!valid(data,count))return true;"),
        ("assign", "output=offset(index);", "output=pointer_;"),
        ("subtract-early", "if(first>count_)return false;", ""),
        ("incorrect-remainder", "remaining=count_-first;", "remaining=count_+first;"),
        ("bad-width", "count>remaining", "count<remaining"),
        ("wrong-result", "?remaining:count", "?count:remaining"),
        ("uninitialized-result", "if(!try_subspan(first,count,result))__builtin_trap();", ""),
        ("last-begin", "offset(count_-count)", "offset(count_+count)"),
        ("guide-result", "span(const array<T,N>&)->span<const T,N>", "span(const array<T,N>&)->span<T,N>"),
        ("guide-length", "span(T (&)[N])->span<T,N>", "span(T (&)[N])->span<T>"),
        ("guide-binding", "span(vector<T,A>&)->span<T>", "span(vector<T,A>&)->span<A>"),
        ("incomplete-family", "span(basic_string_view<char,Traits>)->span<const char>;", ""),
        ("byte-limit", "dynamic_extent : N*sizeof(T)", "dynamic_extent : N*sizeof(char)"),
        ("byte-cast", "reinterpret_cast<const byte*>", "reinterpret_cast<byte*>"),
        ("byte-count", "source.size_bytes()", "source.size()"),
        ("write-guard", "requires (!cx::rt::is_const<T>::value)\nspan<byte,", "requires (true)\nspan<byte,"),
    ):
        body = sample()
        require(old in body, label)
        yield label, body.replace(old, new, 1) + MAIN


def negatives():
    yield from mutations()
    for label, statement in (
        ("explicit", "template class std::span<int>;"),
        ("extern", "extern template class std::span<int,4>;"),
        ("alias", "using View=std::span<int>;"),
        ("short-key", "using Again=std::span<const char>;"),
        ("full-key", "using Again=std::span<const char,std::dynamic_extent>;"),
        ("size", "static_assert(sizeof(std::span<int>)>0);"),
        ("instance", "int use() { std::span<int> s; return s.empty(); }"),
        ("read", "int use() { int a[2]={}; std::span<int> s(a,2);return s[0]; }"),
        ("ctad", "int use() { int a[2]={}; std::span s(a); return s.size(); }"),
        ("escape", "auto p=&std::span<int>::size;"),
        ("projection", "auto p=&std::as_bytes<int,2>;"),
        ("writable", "auto p=&std::as_writable_bytes<int,2>;"),
        ("observe", "static_assert(cx::rt::native_span_detail::compatible<int,const int>);"),
    ):
        yield label, PREAMBLE + statement + "\n" + MAIN
    # Repeated variable-template cache hits around the old two-bit
    # maximum and the new saturating value. The original declaration
    # makes four unconstrained-cv requests, counting the first formation.
    for n in (1, 2, 250, 251, 252, 253, 256):
        term = "cx::rt::native_span_detail::compatible<U,T>"
        yield f"extra-{n}", sample().replace(term, "(" + " && ".join([term] * (n+1)) + ")", 1) + MAIN


def run(c):
    for name, prefix in positives():
        verify(c, name, prefix + MAIN, [SYMBOL])
        for suffix in (".deps.json", "-ordinary.deps.json"):
            path = c.work / (name + suffix)
            if name != "renamed":
                header_identity(c, path, OWNER.name)
            if PREAMBLE in prefix:
                entry, = (x for x in json.loads(path.read_text())["inputs"] if Path(x["path"]).name == "span")
                actual = Path(entry["path"]).resolve(strict=True)
                require(actual.is_relative_to(c.sysroot) and actual.read_bytes() == PUBLIC.read_bytes() and
                        entry["sha256"] == hashlib.sha256(PUBLIC.read_bytes()).hexdigest(), path)
    for name, text in negatives():
        verify(c, name, text, None)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cxc", type=Path, required=True)
    p.add_argument("--directory", type=Path, required=True)
    p.add_argument("--runner", type=Path)
    args = p.parse_args()
    check = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    run(check)
    print(f"Strict bounded views, {len(list(positives()))} pairs and {len(list(negatives()))} refusals")


if __name__ == "__main__":
    main()
