#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Cross-check dormant common-range declarations and the actual empty call objects."""
import argparse
import hashlib
import json
from pathlib import Path
import re

from native_s40_check import NativeCheck, ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf
from native_s40strict_extent_record_cli import MAIN, header_identity
from native_s40strict_span_cli import SYMBOL
from native_s40strict_span_inputs_cli import verify

HEADER = ROOT / "sdk/native-minimal/freestanding-headers/include/ranges"
PUBLIC = "#include <ranges>\n"
PREFIX = "#include <span>\n#include <string_view>\n#include <type_traits>\n#include <utility>\n"
PROJECTIONS = PREFIX + """namespace std::probe::it {
template<class A,size_t L> constexpr A* start(A (&v)[L]) noexcept { return v; }
template<class A,size_t L> constexpr A* stop(A (&v)[L]) noexcept { return v+L; }
template<class U> constexpr auto start(U& p) noexcept(noexcept(p.begin())) -> decltype(p.begin()) {
    return p.begin();
}
template<class U> constexpr auto stop(U& p) noexcept(noexcept(p.end())) -> decltype(p.end()) {
    return p.end();
}
template<class U> using first=decltype(it::start(declval<U&>()));
template<class U> using last=decltype(it::stop(declval<U&>()));
}
"""


def public_source():
    text = HEADER.read_text()
    require(text.count("#pragma once") == 1, HEADER)
    return text.replace("#pragma once", "")


def positives():
    yield "direct", PUBLIC, "ranges"
    yield "reinclude", PUBLIC + PREFIX + PUBLIC, "ranges"
    yield "reverse", "#include <string_view>\n" + PUBLIC, "ranges"
    yield "independent", PROJECTIONS, None
    # Preserve the semantic graph while changing both private and public names.
    changes = {"ranges": "walk", "selected_detail": "ops", "first": "start", "last": "stop",
               "R": "Group", "iterator_t": "position", "sized_range": "distance",
               "borrowed_range": "may_borrow", "enable_borrowed_range": "enabled", "Data": "Buffer"}
    yield "renamed", re.sub(r"\b\w+\b", lambda m: changes.get(m[0], m[0]), public_source()), "walk"


def negatives():
    for name, old, new in (
        ("array-begin", "return v;", "return v+1;"),
        ("array-length", "return v+L;", "return v+L-1;"),
        ("member-body", "return p.end();", "return p.begin();"),
        ("throw-condition", "noexcept(p.begin())", "noexcept(p.end())"),
        ("projection-type", "decltype(p.end())", "decltype(p.begin())"),
        ("alias-target", "decltype(it::start", "decltype(it::stop"),
        ("alias-arg", "it::start(declval<U&>", "it::start(declval<U&&>"),
    ):
        require(PROJECTIONS.count(old) == 1, name)
        yield name, PROJECTIONS.replace(old, new) + MAIN
    yield "alias-extra", PROJECTIONS + "namespace std::probe::it { template<class X> using added=first<X>; }\n" + MAIN
    yield "extra-overload", PROJECTIONS + "namespace std::probe::it { int stop(int); }\n" + MAIN
    text = public_source()
    for name, old, new in (
        ("missing-requirement", "    *selected_detail::first(r);", ""),
        ("reverse-difference", "selected_detail::last(r)-selected_detail::first(r);",
         "selected_detail::first(r)-selected_detail::last(r);"),
        ("wrong-sentinel", "is_same_v<start_t<R>,finish_t<R>>", "is_same_v<start_t<R>,start_t<R>>"),
        ("either", "is_pointer_v<start_t<R>> &&", "is_pointer_v<start_t<R>> ||"),
        ("borrow-all", "enable_borrowed_range=false", "enable_borrowed_range=true"),
        ("span-extent", "span<T,N>> = true", "span<T,N>> = false"),
        ("change-specialization", "<string_view> = true", "<string_view> = false"),
        ("change-permitted-type", "<string_view> = true", "<int> = true"),
        ("wrong-borrow", "is_lvalue_reference_v<R> ||", "is_lvalue_reference_v<R> &&"),
        ("unqualified-projection", "using iterator_t=selected_detail::start_t", "using iterator_t=selected_detail::finish_t"),
        ("relaxed-alias", "template<range R> using sentinel_t", "template<class R> using sentinel_t"),
        ("extra-value", "using range_value_t=remove_cvref_t", "using range_value_t=remove_cv_t"),
        ("weak-input", "concept input_range=range<R>", "concept input_range=borrowed_range<R>"),
        ("direction", "{ --i; }", "{ ++i; }"),
        ("offset", "i+n; i-n; i[n];", "i+n; i-n; i[0];"),
        ("wrong-object", "selected_detail::Begin begin{}", "selected_detail::End begin{}"),
        ("incorrect-dispatch", "member_size<R>)\n    constexpr auto", "!member_size<R>)\n    constexpr auto"),
        ("bad-address", "return r.data();", "return r.size();"),
        ("unguarded-call", "requires borrowed_range<R>\n    constexpr auto operator()",
         "requires range<R>\n    constexpr auto operator()"),
        ("bad-check", "first_position==last_position", "first_position!=last_position"),
        ("swap-offset", "last_position-first_position", "first_position-last_position"),
        ("nonzero-empty", "? 0 :", "? 1 :"),
        ("not-bool", "size())>,bool>", "size())>,char>"),
        ("not-contiguous", "decltype(ranges::data(", "decltype(ranges::size("),
        ("bad-effects", "return r.size();", "__builtin_trap(); return r.size();"),
        ("changed-check", "noexcept(noexcept(r.data()))", "noexcept(noexcept(r.size()))"),
        ("hidden-state", "struct End {", "struct End { static inline int extra;"),
        ("ordered", "selected_detail::Begin begin{};", "selected_detail::Begin begin{};\nint extra=1;"),
    ):
        require(text.count(old) >= 1, name)
        yield name, text.replace(old, new, 1) + MAIN
    for name, extra in (
        ("borrow-read", "static_assert(std::ranges::enable_borrowed_range<std::string_view>);"),
        ("borrow-instantiate", "static_assert(!std::ranges::enable_borrowed_range<int>);"),
        ("address", "auto saved = &std::ranges::data;"),
        ("value-read", "auto saved = std::ranges::size;"),
        ("qualified-address", "auto saved = &std::ranges::selected_detail::first<int,4>;"),
        ("endpoint-use", "int x() {int a[4]={};return *std::ranges::selected_detail::first(a);}"),
        ("concept-use", "static_assert(std::ranges::range<int[3]>);"),
        ("alias-use", "using Position = std::ranges::iterator_t<int[3]>;"),
        ("cpo-use", "int x() {int a[3]={};return *std::ranges::begin(a);}"),
        ("observe-member", "struct T {int* begin();int* end();};using I=std::ranges::iterator_t<T>;"),
        ("unsupported", "void fail(){throw 8;}"),
    ):
        yield name, PUBLIC + extra + "\n" + MAIN


def check_objects(c, name, owner, direct):
    summary = json.loads((c.work / (name + ".safety.jsonl")).read_text().splitlines()[-1])
    tags = ["_ZSt8in_place"]
    if owner:
        tags += [f"_ZNSt{len(owner)}{owner}{len(tag)}{tag}E" for tag in ("begin", "end", "size", "data")]
    require(summary["inlineTagsVerified"] == len(tags) and
            summary["inlineTags"] == [{"name": tag, "bits": 0} for tag in tags] and
            not summary["templateInstanceChecks"] and not summary["templateCallChecks"] and
            not summary["runtimeCallChecks"], name)
    for suffix in ("", "-ordinary"):
        stem = c.work / (name + suffix)
        obj = Elf(stem.with_suffix(".obj").read_bytes())
        require(sorted(s["symbol"] for s in obj.syms if s["symbol"]) == sorted(["main", SYMBOL, *tags]), name)
        for symbol in tags:
            entry, = [s for s in obj.syms if s["symbol"] == symbol]
            i = entry["sectionIndex"]
            require(entry["type"] == 1 and entry["binding"] == 2 and entry["size"] == 1 and
                    obj.names[i] == ".rodata" and obj.content(i) == b"\x00", symbol)
        deps = stem.with_suffix(".deps.json")
        for header in ("native_string_view.hpp", "native_span.hpp"):
            header_identity(c, deps, header)
        if direct:
            row, = [r for r in json.loads(deps.read_text())["inputs"] if Path(r["path"]).name == HEADER.name]
            path = Path(row["path"]).resolve(strict=True)
            require(path.is_relative_to(c.sysroot) and hashlib.sha256(path.read_bytes()).hexdigest() ==
                    row["sha256"] == hashlib.sha256(HEADER.read_bytes()).hexdigest(), name)


def run(check):
    for name, prefix, owner in positives():
        verify(check, name, prefix + MAIN, [SYMBOL])
        check_objects(check, name, owner, PUBLIC in prefix)
    for name, source in negatives():
        verify(check, name, source, None)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxc", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    run(check)
    print(f"Strict range access, {len(list(positives()))} pairs and {len(list(negatives()))} refusals")


if __name__ == "__main__":
    main()
