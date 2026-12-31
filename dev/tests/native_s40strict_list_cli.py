#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Strict unmaterialized list descriptors, checked reductions and guarded nested searches."""
import argparse
import hashlib
import json
from pathlib import Path

from native_s40_check import ROOT, NativeCheck, require
from native_s40_current_posttoken_weak_exact_roles import Elf

LIST = "#include <initializer_list>\n"
RANGE = "#include <cx/algorithm_primitives.hpp>\n"
MAIN = "int main(){return 42;}\n"
HEADERS = ROOT / "sdk/native-minimal/freestanding-headers/include"
REDUCTION = """namespace ranking {
using cx::rt::algorithm::min_element;
using cx::rt::algorithm::max_element;
using cx::rt::algorithm::find_if;
template<class Value,class Rel>
constexpr Value pick(std::initializer_list<Value> entries,Rel lt) {
    if(!entries.size()) __builtin_trap();
    return *ranking::min_element(entries.begin(),entries.end(),lt);
}
template<class Value>
constexpr Value pick(std::initializer_list<Value> entries) {
    return ranking::pick(entries,cx::rt::algorithm::less_values{});
}
}
"""
SEARCH = """namespace token {
template<class A,class B,class Equal>
constexpr A locate(A start,A limit,B query,B finish,Equal eq) {
    if(query==finish)return start;
    for(;start!=limit;++start) {
        auto at=start;
        auto key=query;
        for(;;) {
            if(at==limit)return limit;
            if(!eq(*at,*key))break;
            if(++key==finish)return start;
            ++at;
        }
    }
    return limit;
}
template<class A,class B>
constexpr A locate(A start,A limit,B query,B finish) {
    return token::locate(start,limit,query,finish,cx::rt::algorithm::equal_values{});
}
}
"""


def reduction_count(count):
    # The two free observers form the same dependent class once and share
    # its lookup on the second use; another 253 formations leave 254 hits.
    pattern = """template<class V,class Lt>
constexpr V pickINDEX(std::initializer_list<V> xs,Lt before){
    if(!xs.size())__builtin_trap();
    return *many::max_element(xs.begin(),xs.end(),before);
}
"""
    return LIST + RANGE + "namespace many {using cx::rt::algorithm::max_element;\n" + "".join(
        pattern.replace("INDEX", str(i)) for i in range(count)) + "}\n" + MAIN


def changed(text, before, after):
    require(text.count(before) == 1, before)
    return text.replace(before, after)


def variants():
    # Isolated source mutations of the complete descriptor definition.
    # The real sysroot and every included file stay unchanged.
    descriptor = (HEADERS / "initializer_list").read_text()
    for label, old, new in (
        ("mutable", "const E* first_;", "mutable const E* first_;"),
        ("width", "size_t count_;", "unsigned int count_;"),
        ("order", "const E* first_;\n    size_t count_;", "size_t count_;\n    const E* first_;"),
        ("initializer", "count_(0)", "count_(1)"),
        ("null", "first_(nullptr)", "first_(0)"),
        ("width-alias", "size_type=size_t", "size_type=unsigned int"),
        ("iterator-alias", "iterator=const E*;\n    using", "iterator=E*;\n    using"),
        ("public-field", "const E* first_;", "public: const E* first_;"),
        ("extra-field", "size_t count_;", "size_t count_; bool other_;"),
        ("throwing", "empty() const noexcept", "empty() const noexcept(false)"),
        ("sentinel", "count_==0 ? first_ : first_+count_", "first_+count_"),
        ("wrong-end", "first_+count_", "first_+count_+1"),
        ("nonempty", "return count_==0;", "return count_!=0;"),
        ("access", "return list.end();", "return list.begin();"),
        ("mutable-arg", "end(initializer_list<E> list)", "end(initializer_list<E>& list)"),
    ):
        yield label, changed(descriptor, old, new) + MAIN
    for label, old, new in (
        ("absent-guard", "if(!entries.size()) __builtin_trap();", ""),
        ("inverted", "!entries.size()", "entries.size()"),
        ("wrong-guard", "!entries.size()", "!entries.empty()"),
        ("no-stop", "__builtin_trap()", "(void)0"),
        ("reversed", "entries.begin(),entries.end()", "entries.end(),entries.begin()"),
        ("data", "entries.begin()", "entries.data()"),
        ("guard-only", "entries.begin(),entries.end()", "entries.end(),entries.end()"),
        ("unknown-return", "ranking::min_element", "ranking::find_if"),
        ("unexpected-op", "less_values", "equal_values"),
        ("empty-view", "pick(entries,", "pick(std::initializer_list<Value>{},"),
        ("not-reduced", "constexpr Value pick(std::initializer_list<Value> entries,Rel lt)",
         "constexpr const Value& pick(std::initializer_list<Value> entries,Rel lt)"),
    ):
        yield label, LIST + RANGE + changed(REDUCTION, old, new) + MAIN
    for label, old, new in (
        ("unbounded", "if(at==limit)return limit;", ""),
        ("missing-query", "if(query==finish)return start;", ""),
        ("bypass", "if(at==limit)", "if(at!=limit)"),
        ("aliased", "auto key=query;", "auto& key=query;"),
        ("wrong-cursor", "auto at=start;", "auto at=limit;"),
        ("wrong-pattern", "auto key=query;", "auto key=finish;"),
        ("same-input", "eq(*at,*key)", "eq(*at,*at)"),
        ("retry", "break;", "continue;"),
        ("stuck", "++at;", ""),
        ("backwards", "++start", "--start"),
        ("late", "++key==finish", "key++==finish"),
        ("wrong-result", "finish)return start;\n            ++at", "finish)return at;\n            ++at"),
        ("wrong-order", "locate(start,limit", "locate(limit,start"),
        ("instead-of-equal", "equal_values", "less_values"),
    ):
        yield label, RANGE + changed(SEARCH, old, new) + MAIN
    for label, text in (
        ("concrete", "int main(){std::initializer_list<int> x{};return 42;}"),
        ("backing-array", "int main(){std::initializer_list<int> x{1,2};return *x.begin();}"),
        ("complete", "int main(){return sizeof(std::initializer_list<int>);}"),
        ("name-only", "int accept(std::initializer_list<int>*);" + MAIN),
        ("free-address", "int probe(decltype(&std::begin<int>));" + MAIN),
        ("class-alias", "using L=std::initializer_list<int>;" + MAIN),
        ("implicit", "int main(){return ranking::pick({42,51});}"),
        ("unevaluated", "int probe(decltype(ranking::pick<int>({42})));" + MAIN),
        ("searched", "int probe(decltype(token::locate<int*,long*>(nullptr,nullptr,nullptr,nullptr)));" + MAIN),
    ):
        yield label, LIST + RANGE + REDUCTION + SEARCH + text + "\n"
    yield "saturated", reduction_count(254)
    yield "public-consumer", """#include <algorithm>
int main() {
    int seq[]={3,4,3,4,2};
    int pat[]={3,4,2};
    if(std::search(seq,seq+5,pat,pat+3)!=seq+2)return 1;
    return std::max({33,42,20});
}
"""


def compile_probe(check, label, text, reject=False):
    path = check.work / (label + ".cpp")
    path.write_text(text)
    ordinary = check.compile_source(path, label + "-ordinary", course_object=True)
    obj = path.with_suffix(".obj")
    report = path.with_suffix(".safety.jsonl")
    dep = path.with_suffix(".deps.json")
    check.run(label, [*check.base, "--strict", f"--safety-report={report}", f"--dependency-facts={dep}",
                      "-c", path, "-o", obj], expected=int(reject))
    rows = [json.loads(line) for line in report.read_text().splitlines()]
    summary, = (r for r in rows if r["kind"] == "summary")
    issues = [r for r in rows if r.get("code") == "CXN0001" and r.get("unsupported")]
    if reject:
        require(issues and not summary["accepted"] and not obj.exists(), label)
        if label == "earlier-descriptor":
            require(any(Path(x["file"]).name == "initializer_list" for x in issues), issues)
        if label == "between-overloads":
            require(all(Path(x["file"]) == path and x["line"] > text.splitlines().index(
                "inline namespace later {}") + 1 for x in issues), issues)
        if label in {"implicit", "unevaluated", "searched"}:
            require(any("specialization outside checked iterator range" in i["message"] for i in issues), label)
        if label == "public-consumer":
            # Exercise the complete public header. Its later ranges dependencies
            # and real concrete uses are outside these declaration witnesses.
            fact = json.loads((check.work / (label + "-ordinary.deps.json")).read_text())
            for original in (HEADERS / "algorithm", HEADERS / "initializer_list", HEADERS / "ranges",
                             ROOT / "sdk/runtime/include/cx/algorithm_primitives.hpp"):
                item, = (r for r in fact["inputs"] if Path(r["path"]).name == original.name)
                require(hashlib.sha256(Path(item["path"]).read_bytes()).hexdigest() == item["sha256"] ==
                        hashlib.sha256(original.read_bytes()).hexdigest(), item)
            edge = (HEADERS / "algorithm").read_text().splitlines().index("#include <ranges>") + 1
            require(all(Path(i["file"]).name != "initializer_list" and
                        (Path(i["file"]).name != "algorithm" or i["line"] > edge) for i in issues), issues)
            check.link_and_run(label + "-ordinary-run", [ordinary])
        if label == "saturated":
            require(any(item["line"] == 4 + 5 * 253 for item in issues), label)
        return
    require(not issues and summary["accepted"] and summary["objectBytes"] == obj.stat().st_size and
            all(summary["validated" + k] for k in ("LowIR", "ABI", "Machine", "Object")) and
            all(summary[k] == 1 for k in ("sourceFunctionsChecked", "functions", "machineFunctions",
                                          "abiFunctions", "runtimeFunctionChecks")) and
            all(summary[k] == 0 for k in ("selectedCallChecks", "constantCallChecks", "templateCallChecks",
                                           "runtimeCallChecks", "objectCallChecks")), (label, summary))
    require([s["symbol"] for s in Elf(obj.read_bytes()).syms if s["symbol"]] == ["main"], label)
    facts = json.loads(dep.read_text())
    require(facts["accepted"] and facts["complete"] and facts["safety"] == "strict" and
            facts["source"] == str(path) and facts["object"] == str(obj), facts)
    for row in facts["inputs"]:
        actual = Path(row["path"]).resolve(strict=True)
        require(actual == path or actual.is_relative_to(check.sysroot), actual)
    for directive, original in ((LIST, HEADERS / "initializer_list"),
                                (RANGE, ROOT / "sdk/runtime/include/cx/algorithm_primitives.hpp")):
        if directive in text:
            item, = (r for r in facts["inputs"] if Path(r["path"]).name == original.name)
            require(hashlib.sha256(Path(item["path"]).read_bytes()).hexdigest() == item["sha256"] ==
                    hashlib.sha256(original.read_bytes()).hexdigest(), item)
    check.link_and_run(label + "-ordinary-run", [ordinary])
    check.link_and_run(label + "-strict-run", [obj])


def declaration_points(check):
    # Empty inline namespaces also inject implicit using-directives.
    # Point-of-definition does not move when their scopes reopen later.
    def extension(name):
        return "namespace " + name + " { inline namespace late {} }\n"

    ranking, token = extension("ranking"), extension("token")
    observer = extension("std")  # model a later library inline namespace, with no declarations
    compile_probe(check, "later-descriptor", LIST + observer + MAIN)
    compile_probe(check, "later-search", RANGE + SEARCH + token + MAIN)
    compile_probe(check, "later-reduction", RANGE + LIST + REDUCTION + ranking + MAIN)
    compile_probe(check, "earlier-descriptor", observer + LIST + MAIN, reject=True)
    compile_probe(check, "earlier-search", RANGE + token + SEARCH + MAIN, reject=True)
    compile_probe(check, "earlier-reduction", RANGE + LIST + ranking + REDUCTION + MAIN, reject=True)
    compile_probe(check, "mixed-order", RANGE + token + SEARCH + token.replace("late", "newer") + MAIN, reject=True)
    split = changed(SEARCH, "template<class A,class B>\n", "inline namespace later {}\ntemplate<class A,class B>\n")
    compile_probe(check, "between-overloads", RANGE + split + MAIN, reject=True)
    compile_probe(check, "later-demand", LIST + observer + "int probe(decltype(&std::begin<int>));\n" + MAIN, reject=True)


def run(check):
    declaration_points(check)
    compile_probe(check, "descriptor", LIST + MAIN)
    compile_probe(check, "together", RANGE + LIST + MAIN)
    compile_probe(check, "custom", LIST + RANGE + REDUCTION + SEARCH + MAIN)
    compile_probe(check, "opposite", RANGE + LIST + REDUCTION.replace("ranking::min_element", "ranking::max_element") + MAIN)
    compile_probe(check, "last-counted", reduction_count(253))
    for label, text in variants():
        compile_probe(check, label, text, reject=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--cxc", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    run(check)
    print("Strict list descriptors, reductions, nested search and refusal boundaries PASS")


if __name__ == "__main__":
    main()
