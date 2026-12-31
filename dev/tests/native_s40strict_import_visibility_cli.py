#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check direct qualified imports across arity, later nominations and completions."""
import argparse
import hashlib
import json
from pathlib import Path

from native_s40_check import NativeCheck, ROOT, require
from native_s40strict_record_elements_cli import FACTORY


UTILITY = "#include <utility>\n"
ALGORITHMS = "#include <cx/algorithm_primitives.hpp>\n"
MOVE = "namespace std { using cx::rt::algorithm::move; }\n"
LATE = "namespace std { inline namespace after_utility {} }\n"
MAIN = "int main() { return 42; }\n"


def cases():
    combined = ALGORITHMS + MOVE + UTILITY
    yield "earlier-three-arguments", combined, True
    yield "later-three-arguments", UTILITY + ALGORITHMS + MOVE, True
    yield "inline-after", UTILITY + LATE, True
    yield "both", combined + '#line 1 "before.hpp"\n' + LATE, True
    yield "inline-before", LATE + combined, False
    yield "early-and-late", LATE + UTILITY + "namespace std {inline namespace second{}}\n", False
    yield "using-still-checked", combined + "namespace std {namespace after_utility {} using namespace after_utility;}\n", False
    yield "view-demand", combined + LATE + "int test(){int x=1;return std::exchange(x,2);}\n", False
    yield "swap-demand", combined + LATE + "int test(){int x=1,y=2;std::swap(x,y);return x;}\n", False
    yield "factory-demand", combined + LATE + "int test(){return std::make_pair(1,2).first;}\n", False
    yield "dispatch-demand", combined + LATE + "using Tag=decltype(std::in_place_type<int>);\n", False
    yield "sequence-demand", combined + LATE + "using Sel=std::make_index_sequence<2>;\n", False
    yield "completion", combined + "namespace cx::rt {template<class T> class reference_wrapper{T* pointer;};}\n", False
    yield "renamed-completion", FACTORY + "namespace cx::rt {template<class E> class Borrow { E value; };}\n", False
    yield "completion-demand", FACTORY + (
        "namespace cx::rt {template<class E> class Borrow { E value; };}\n"
        "template class cx::rt::Borrow<int>;\n"), False
    yield "alias-demand", FACTORY + "using Sel=cx::rt::projection::result<int>;\n", False
    for name, extra in (
        ("unary", "template<class T> T& move(T&);"),
        ("default", "template<class T> T& move(T&, int=1);"),
        ("variadic", "template<class T> T& move(T&, ...);"),
        ("pack", "template<class T,class... U> T& move(T&, U...);"),
    ):
        yield name, ("namespace third {" + extra + "} namespace std {using third::move;}\n" + combined), False


def run(c):
    for label, body, accepted in cases():
        src = c.work / (label + ".cpp")
        src.write_text(body + MAIN)
        ordinary = c.compile_source(src, label + "-ordinary", course_object=True)
        obj, log, dep = [src.with_suffix(ext) for ext in (".obj", ".safety.jsonl", ".deps.json")]
        c.run(label, [*c.base, "--strict", f"--safety-report={log}", f"--dependency-facts={dep}",
                      "-c", src, "-o", obj], expected=int(not accepted))
        rows = [json.loads(line) for line in log.read_text().splitlines()]
        s, = [r for r in rows if r["kind"] == "summary"]
        require(s["accepted"] is accepted, label)
        if not accepted:
            issues = [r for r in rows if r.get("code") == "CXN0001" and r.get("unsupported")]
            require(issues and not obj.exists() and not dep.exists(), label)
            if "completion" in label:
                require(any(Path(d["file"]) == src and d["line"] for d in issues) and
                        not any(Path(d["file"]).name == "utility" for d in issues), label)
            if label in ("unary", "default", "variadic", "pack"):
                require(any(Path(d["file"]).name == "utility" and d["line"] == 32 for d in issues), label)
            continue
        require(s["objectBytes"] == obj.stat().st_size and s["inlineTagsVerified"] == 1 and
                all(s["validated" + k] for k in ("LowIR", "ABI", "Machine", "Object")) and
                s["functions"] == s["sourceFunctionsChecked"] == s["machineFunctions"] == 1, label)
        facts = json.loads(dep.read_text())
        require(facts["accepted"] and facts["complete"] and facts["safety"] == "strict", label)
        inputs = [ROOT / "sdk/native-minimal/freestanding-headers/include/utility",
                  ROOT / "sdk/runtime/include/cx/utility_core.hpp"]
        if ALGORITHMS in body:
            inputs.append(ROOT / "sdk/runtime/include/cx/algorithm_primitives.hpp")
        for header in inputs:
            item, = (x for x in facts["inputs"] if Path(x["path"]).name == header.name)
            actual = Path(item["path"]).resolve(strict=True)
            require(actual.is_relative_to(c.sysroot) and hashlib.sha256(actual.read_bytes()).hexdigest() ==
                    item["sha256"] == hashlib.sha256(header.read_bytes()).hexdigest(), label)
        c.link_and_run(label + "-ordinary-run", [ordinary])
        c.link_and_run(label + "-strict-run", [obj])


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--cxc", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    c = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    c.base += ["-nostdinc", "-nostdinc++"]
    run(c)
    print("Strict declaration point and import arity PASS")


if __name__ == "__main__":
    main()
