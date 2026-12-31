#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Prove dormant range algorithms, separate from selected scalar constant calls."""
import argparse
import hashlib
import json
from pathlib import Path
import re

from native_s40_check import NativeCheck, ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40strict_dispatch_tag_cli import physical_elf
from native_s40strict_extent_record_cli import MAIN, header_identity
from native_s40strict_span_cli import SYMBOL
from native_s40strict_span_inputs_cli import BITS, check_data, verify

HEADER = ROOT / "sdk/native-minimal/freestanding-headers/include/algorithm"
PUBLIC = "#include <algorithm>\n"
TAGS = ("begin", "end", "size", "data", "find", "find_if", "count", "any_of", "all_of", "none_of",
        "sort", "reverse", "transform")


def declaration_source():
    text = HEADER.read_text()
    require(text.count("#pragma once") == 1, HEADER)
    return text.replace("#pragma once", "")


def positives():
    yield "public", PUBLIC + MAIN, 0
    yield "ordered", "#include <ranges>\n" + PUBLIC + MAIN, 0
    yield "twice", PUBLIC + PUBLIC + "#include <ranges>\n" + MAIN, 0
    yield "maximum", PUBLIC + "int main(){constexpr int x=std::max(40,42);return x;}\n", 1
    yield "minimum", PUBLIC + "int main(){constexpr int x=std::min(42,43);return x;}\n", 1
    # Rename only declarations local to this input. The dependent imports
    # still resolve against the real ranges and algorithm primitives.
    changes = {"dangling": "NoPosition", "in_out_result": "Ends", "identity": "AsIs",
               "readable": "cursor", "Kind": "Mode", "quantifier": "PredicateKind",
               "apply": "project", "projection": "selector", "Test": "Decide",
               "FindIf": "Conditional", "transform_one": "convert", "match": "test_value"}
    yield "renamed", re.sub(r"\b\w+\b", lambda m: changes.get(m[0], m[0]), declaration_source()) + MAIN, 0


def negatives():
    text = declaration_source()
    for name, old, new in (
        ("discard-default", "dangling() noexcept=default", "dangling() noexcept=delete"),
        ("discard-pack", "dangling(T&&...)", "dangling(T&...)"),
        ("discard-effect", "dangling(T&&...) noexcept {}", "dangling(T&&...) noexcept { throw 2; }"),
        ("result-member", "I in; O out;", "I in; I out;"),
        ("result-order", "I in; O out;", "O out; I in;"),
        ("alias-order", "in_out_result<I,O>", "in_out_result<O,I>"),
        ("read-iterator", "++i;", "--i;"),
        ("read-predicate", "i!=i;", "i==i;"),
        ("read-constraint", "is_same_v<start_t<R>,finish_t<R>>", "is_same_v<start_t<R>,start_t<R>>"),
        ("read-type", "decltype(*declval<start_t<R>&>())", "decltype(declval<start_t<R>&>())"),
        ("borrow-condition", "is_lvalue_reference_v<R> ||", "is_lvalue_reference_v<R> &&"),
        ("borrow-result", "else return dangling{};", "else return it;"),
        ("project-identity", "const noexcept{return x;}", "const noexcept{return *x;}"),
        ("project-return", "return f(std::forward<T>(value));", "return f(value);"),
        ("project-decltype", "decltype(f(std::forward<T>(value)))", "decltype(f(value))"),
        ("project-lvalue", "decltype((value.*member))", "decltype(value.*member)"),
        ("project-body", "return value->*member;", "return value.*member;"),
        ("closure-capture", "auto match=[&]", "auto match=[=]"),
        ("closure-parameter", "auto match=[&](auto& value)", "auto match=[&](auto value)"),
        ("closure-test", "==target;", "!=target;"),
        ("closure-order", "apply(fn,selected_detail::apply(projection,value))",
         "apply(projection,selected_detail::apply(fn,value))"),
        ("target-reverse", "std::find_if(first(r),last(r)", "std::find_if(last(r),first(r)"),
        ("target-negate", "std::find_if(first(r)", "std::find_if_not(first(r)"),
        ("target-count", "std::count_if(first(r)", "std::find_if(first(r)"),
        ("target-lifetime", "result<R>(std::find_if", "result<T>(std::find_if"),
        ("enum-tag", "any,all,none", "any,none,all"),
        ("enum-select", "Kind==quantifier::all", "Kind==quantifier::any"),
        ("enum-branch", "std::all_of(first(r)", "std::any_of(first(r)"),
        ("enum-product", "quantifier::all> all_of", "quantifier::any> all_of"),
        ("enum-final", "std::none_of(first(r)", "std::all_of(first(r)"),
        ("sort-concept", "random_access_range R", "bidirectional_range R"),
        ("sort-guard", "(!is_const_v<", "(is_const_v<"),
        ("sort-default", "C=cx::rt::algorithm::less_values", "C=cx::rt::algorithm::equal_values"),
        ("sort-end", "std::sort(first(r),end,less)", "std::sort(first(r),first(r),less)"),
        ("sort-project", "selected_detail::apply(projection,b)", "selected_detail::apply(projection,a)"),
        ("reverse-end", "std::reverse(first(r),end)", "std::reverse(first(r),first(r))"),
        ("transform-move", "end,std::move(out)", "end,out"),
        ("transform-return", "unary_transform_result<decltype(input),O>", "unary_transform_result<O,decltype(input)>"),
        ("transform-source", "input,std::transform(", "end,std::transform("),
        ("transform-target", "apply(fn,selected_detail::apply(projection,x))", "apply(fn,x)"),
        ("object-rebind", "selected_detail::FindIf find_if{}", "selected_detail::Find find_if{}"),
        ("object-missing", "inline constexpr selected_detail::Transform transform{};", ""),
    ):
        require(old in text, name)
        yield name, text.replace(old, new, 1) + MAIN
    for name, body in (
        ("extra-call", "namespace std::ranges::selected_detail {int apply(int);}"),
        ("extra-result", "namespace std::ranges::selected_detail {int result(int);}"),
        ("extra-selector", "using TestAll=std::ranges::selected_detail::Test<std::ranges::selected_detail::quantifier::all>;"),
        ("extra-shape", "using Position=std::ranges::unary_transform_result<int,int>;"),
        ("observe", "static_assert(std::ranges::selected_detail::readable<int[3]>);"),
        ("take-address", "auto probe=&std::ranges::count;"),
        ("return-reference", "const auto& probe(){return std::ranges::find;}"),
        ("discard-demand", "auto lost(){return std::ranges::dangling{2};}"),
        ("project-demand", "int f(int n){return std::ranges::selected_detail::identity{}(n);}"),
        ("invoke", "int f(){int a[3]={}; return *std::ranges::find(a,0);}"),
        ("predicate-demand", "bool test(int){return true;} bool f(){int a[3]={};return std::ranges::all_of(a,test);}"),
        ("unsupported", "void unsafe(){throw 8;}"),
    ):
        yield name, PUBLIC + body + "\n" + MAIN


def pair(c, name, source, calls):
    src = c.work / f"{name}.cpp"
    src.write_text(source)
    ordinary = c.compile_source(src, name + "-ordinary", course_object=True)
    obj, report, deps = [src.with_suffix(s) for s in (".obj", ".safety.jsonl", ".deps.json")]
    c.run(name, [*c.base, "--strict", f"--safety-report={report}", f"--dependency-facts={deps}",
                 "-c", src, "-o", obj])
    proof = json.loads(report.read_text().splitlines()[-1])
    tags = ["_ZSt8in_place"] + [f"_ZNSt6ranges{len(tag)}{tag}E" for tag in TAGS]
    require(proof["kind"] == "summary" and proof["accepted"] and
            proof["sourceFunctionsChecked"] == proof["machineFunctions"] == 1 and
            proof["inlineTagsVerified"] == len(tags) and
            proof["inlineTags"] == [{"name": tag, "bits": 0} for tag in tags] and
            proof["inlineExtentsVerified"] == 1 and proof["inlineExtents"] == [{"name": SYMBOL, "bits": BITS}] and
            proof["selectedCallChecks"] == proof["templateCallChecks"] == proof["constantCallChecks"] == calls and
            not proof["templateInstanceChecks"] and not proof["runtimeCallChecks"] and not proof["objectCallChecks"] and
            physical_elf(obj, proof), name)
    ordinary_elf, strict_elf = (Elf(path.read_bytes()) for path in (ordinary, obj))
    require(exact_body(ordinary_elf.function("main", 1), strict_elf.function("main", 1)), name)
    for suffix, elf in (("-ordinary", ordinary_elf), ("", strict_elf)):
        check_data(elf, name, [SYMBOL])
        require(sorted(s["symbol"] for s in elf.syms if s["symbol"]) == sorted(["main", SYMBOL, *tags]), name)
        for tag in tags:
            item, = [s for s in elf.syms if s["symbol"] == tag]
            i = item["sectionIndex"]
            require(item["type"] == 1 and item["binding"] == 2 and item["size"] == 1 and
                    elf.names[i] == ".rodata" and elf.content(i) == b"\x00", tag)
        facts = c.work / (name + suffix + ".deps.json")
        for header in ("algorithm_primitives.hpp", "native_span.hpp", "native_string_view.hpp"):
            header_identity(c, facts, header)
        for leaf in (("ranges", "algorithm") if PUBLIC in source else ("ranges",)):
            item, = [r for r in json.loads(facts.read_text())["inputs"] if Path(r["path"]).name == leaf]
            path = Path(item["path"]).resolve(strict=True)
            require(path.is_relative_to(c.sysroot) and hashlib.sha256(path.read_bytes()).hexdigest() ==
                    item["sha256"] == hashlib.sha256(HEADER.with_name(leaf).read_bytes()).hexdigest(), name)
    c.link_and_run(name + "-ordinary-run", [ordinary])
    c.link_and_run(name + "-strict-run", [obj])


def run(check):
    for name, source, calls in positives():
        pair(check, name, source, calls)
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
    print(f"Strict range algorithms, {len(list(positives()))} pairs and {len(list(negatives()))} refusals")


if __name__ == "__main__":
    main()
