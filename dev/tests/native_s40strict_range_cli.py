#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Native constexpr range declarations and immediate scalar consumption of selected references."""
import argparse
import hashlib
import json
from pathlib import Path

from native_s40_check import ROOT, NativeCheck, require
from native_s40_current_posttoken_weak_exact_roles import Elf

HEADER = "#include <cx/algorithm_primitives.hpp>\n"
MAIN = "int main(){return 42;}\n"
SELECT = """namespace choices {
template<class A> constexpr const A& larger(const A& x,const A& y) {
    return x<y ? y : x;
}
}"""
TRAVERSE = """namespace project {
template<class It,class V> constexpr It locate(It cur,It stop,const V& v) {
    for(;cur!=stop;++cur)if(*cur==v)return cur;
    return stop;
}
}"""
PRED = """namespace project {
struct Before {
    template<class A,class B> constexpr bool operator()(const A& x,const B& y)const {
        return x<y;
    }
};
}"""
DIST = """namespace project {
using N=decltype(sizeof(0));
template<class T> constexpr N offset(T* start,T* stop) {
    return start==stop ? 0 : static_cast<N>(stop-start);
}
}"""
PAIR = """template<class Forward> constexpr cx::rt::pair<Forward,Forward> cuts_INDEX(Forward a,Forward b) {
    for(;a!=b;++a)if(*a==*a)return {a,b};
    return {a,b};
}
"""


def variants():
    for pattern, old, new, name in (
        (SELECT, "x<y", "x<x", "self-compare"),
        (SELECT, "? y : x", "? y : y", "wrong-reference"),
        (SELECT, "? y : x", "? A{} : x", "temporary"),
        (SELECT, "x<y", "x<y || x==y", "other-predicate"),
        (SELECT, "return", "__builtin_trap();return", "extra"),
        (SELECT, "return", "static int count=0;++count;return", "state"),
        (SELECT, "const A& y", "const A& y={}", "default"),
        (SELECT, "const A& x", "volatile const A& x", "volatile"),
        (TRAVERSE, "++cur", "++stop", "past-end"),
        (TRAVERSE, "cur!=stop", "cur==stop", "empty"),
        (TRAVERSE, "cur!=stop", "cur!=cur", "self-test"),
        (TRAVERSE, "cur!=stop", "true", "unbounded"),
        (TRAVERSE, "++cur", "", "no-progress"),
        (TRAVERSE, "*cur==v", "*stop==v", "read-end"),
        (TRAVERSE, "if(*cur==v)return cur;", "*stop=v;", "write-end"),
        (TRAVERSE, "for(", "if(*cur==v)return cur;for(", "before-bound"),
        (TRAVERSE, "*cur==v", "cur[3]==v", "unguarded-index"),
        (TRAVERSE, "*cur==v", "foreign(cur)", "foreign-call"),
        (TRAVERSE, "return cur", "throw 0", "throw"),
        (TRAVERSE, "return cur", "delete cur", "delete"),
        (TRAVERSE, "return cur", "return &v", "address"),
        (TRAVERSE, "++cur", "++v", "mutate-constant"),
        (PRED, "return x<y", "return y<x", "swapped"),
        (PRED, "return x<y", "return x!=y", "predicate"),
        (PRED, "return", "throw 1;return", "throwing-pred"),
        (PRED, "struct Before {", "struct Before {int data;", "stateful"),
        (DIST, "stop-start", "start-stop", "inverted"),
        (DIST, "start==stop", "start!=stop", "distance-guard"),
        (DIST, " ? 0", " ? 1", "offset"),
        (DIST, "decltype(sizeof(0))", "unsigned int", "narrow-distance"),
    ):
        require(pattern.count(old) == 1, name)
        yield name, pattern.replace(old, new) + MAIN
    for label, text in (
        ("runtime", "int main(){return max(1,42);}"),
        ("runtime-same", "int main(){constexpr int i=max(42,3);return max(1,42);}"),
        ("other-key", "int tag(decltype(&max<unsigned>));int main(){constexpr int n=max(42,4);return n;}"),
        ("escape", "int main(){const int& i=max(1,42);return i;}"),
        ("nested", "int main(){constexpr int n=max(41,42)+0;return n;}"),
        ("not-pure", "int main(){constexpr int n=max(41+1,42);return n;}"),
        ("narrowed", "int main(){constexpr bool n=max(42,41);return n?42:0;}"),
        ("nonliteral", "int main(){constexpr int a=42;constexpr int b=max(a,1);return b;}"),
        ("floating", "int main(){constexpr double n=max(42.,41.);return 42;}"),
        ("declaration", "int tag(decltype(&min<int>));" + MAIN),
        ("iterator", "int tag(decltype(&find<int*,int>));" + MAIN),
        ("mutating", "int tag(decltype(&fill<int*,int>));" + MAIN),
        ("function-address", "int main(){auto x=&min<int>;return 42;}"),
        ("raw", "int main(){int x=1;auto n=forward_distance(&x,&x);return 42;}"),
        ("concrete-range", "int main(){int x=1;auto n=find(&x,&x,1);return 42;}"),
        ("predicate-instance", "int main(){return less_values{}(1,42)?42:1;}"),
        ("specific", "template const int& max<int>(const int&,const int&);" + MAIN),
    ):
        # Explicit qualified names avoid granting blanket using-directives.
        text = text.replace("max", "cx::rt::algorithm::max").replace("min", "cx::rt::algorithm::min")
        for name in ("find", "fill", "less_values", "forward_distance"):
            text = text.replace(name, "cx::rt::algorithm::" + name)
        yield label, HEADER + text + "\n"
    yield "saturated", repeated(252)


def repeated(n):
    # The installed header has four real formations of this dependent pair.
    # 251 more imply 254 repeats. Another reaches the uint8_t saturation point.
    return HEADER + "namespace cx::rt::many {\n" + "".join(
        PAIR.replace("_INDEX", str(i)) for i in range(n)) + "}\n" + MAIN


def compile_probe(check, label, text, reject=False, calls=0):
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
    if reject:
        issues = [r for r in rows if r.get("code") == "CXN0001" and r.get("unsupported")]
        require(issues and not summary["accepted"] and not obj.exists(), label)
        if label in {"other-key", "declaration", "iterator", "mutating"}:
            require(any("specialization outside checked iterator range" in item["message"] for item in issues), label)
        if label == "saturated":
            require(any(item["line"] == 3 + 4 * 251 for item in issues), label)
        return
    require(summary["accepted"] and summary["objectBytes"] == obj.stat().st_size and
            all(summary["validated" + k] for k in ("LowIR", "ABI", "Machine", "Object")) and
            all(summary[k] == 1 for k in ("sourceFunctionsChecked", "functions", "machineFunctions",
                                          "abiFunctions", "runtimeFunctionChecks")) and
            all(summary[k] == calls for k in ("selectedCallChecks", "constantCallChecks", "templateCallChecks")) and
            not summary["runtimeCallChecks"] and not summary["objectCallChecks"], (label, summary))
    require([s["symbol"] for s in Elf(obj.read_bytes()).syms if s["symbol"]] == ["main"], label)
    facts = json.loads(dep.read_text())
    require(facts["accepted"] and facts["complete"] and facts["safety"] == "strict" and
            facts["source"] == str(path) and facts["object"] == str(obj), facts)
    for row in facts["inputs"]:
        actual = Path(row["path"]).resolve(strict=True)
        require(actual == path or actual.is_relative_to(check.sysroot), actual)
    if HEADER in text:
        for name in ("algorithm_primitives.hpp", "utility_core.hpp", "iterator_core.hpp"):
            original = ROOT / "sdk/runtime/include/cx" / name
            item, = (r for r in facts["inputs"] if Path(r["path"]).name == name)
            require(hashlib.sha256(Path(item["path"]).read_bytes()).hexdigest() == item["sha256"] ==
                    hashlib.sha256(original.read_bytes()).hexdigest(), item)
        require(summary["lookupIdentityChecks"] >= 76, summary)
    check.link_and_run(label + "-ordinary-run", [ordinary])
    check.link_and_run(label + "-strict-run", [obj])


def run(check):
    compile_probe(check, "primitives", HEADER + MAIN)
    compile_probe(check, "joint", "#include <cstddef>\n#include <type_traits>\n#include <limits>\n" + HEADER + MAIN)
    compile_probe(check, "unrelated", TRAVERSE + PRED + DIST + MAIN)
    compile_probe(check, "renamed", SELECT + "int main(){constexpr int v=choices::larger(3,42);return v;}\n", calls=1)
    compile_probe(check, "selected", HEADER + """int main(){
        constexpr int a=cx::rt::algorithm::max(42,3);
        constexpr int b=cx::rt::algorithm::max(0,42);
        constexpr int c=cx::rt::algorithm::min(43,42);
        constexpr int d=cx::rt::algorithm::min(42,42);
        constexpr unsigned u=cx::rt::algorithm::min(4294967295u,42u);
        if(a!=42||b!=42||c!=42||d!=42||u!=42u)return 1;
        return b;
    }
""", calls=5)
    compile_probe(check, "last-counted", repeated(251))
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
    print("Strict algorithm primitives, scalar projections and rejection boundaries PASS")


if __name__ == "__main__":
    main()
