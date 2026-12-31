#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Prove checked index pack projections and closed concrete sequence alias uses."""
import argparse
import hashlib
import json
from pathlib import Path

from native_s40_check import NativeCheck, ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40strict_sequence_cli import SOURCE


UTILITY = "#include <utility>\n"
MAIN = "int main() { return 42; }\n"
PROJECTIONS = """namespace client {
template<std::size_t... I> using Order=std::index_sequence<I...>;
template<std::size_t N> using Count=std::make_index_sequence<N>;
template<class T,T N> using Make=std::make_integer_sequence<T,N>;
template<class... T> using Types=std::index_sequence_for<T...>;
template<class T,std::size_t N,std::size_t... I> using First=std::index_sequence<I...>;
template<class T,class U,std::size_t... I> using Second=std::index_sequence<I...>;
}
"""


def repeats(count, term="std::index_sequence<4,1,4>"):
    return "".join(f"using S{i}={term};\n" for i in range(count))


def cases():
    yield "forward", UTILITY + PROJECTIONS, True
    yield "empty", UTILITY + "using Empty=std::make_index_sequence<0>;\n", True
    yield "extent", UTILITY + "using Last=std::make_index_sequence<128>;\n", True
    yield "unsorted", UTILITY + "using Pick=std::index_sequence<128,1,0,128>;\n", True
    yield "shared", UTILITY + PROJECTIONS + (
        "using Empty=std::index_sequence<>;using Same=std::make_index_sequence<0>;\n"
        "using One=std::make_index_sequence<1>;using SameOne=std::index_sequence<0>;\n"
        "using Both=std::index_sequence<0,1>;using Two=std::make_index_sequence<2>;\n"
        "using TwoAgain=std::make_index_sequence<2>;\n"), True
    yield "renamed", SOURCE + (
        "namespace names {using Keys=app::index_list<0,3,1>;using Other=app::make_index_list<7>;\n"
        "template<app::size_t... P> using Reorder=app::index_list<P...>;}\n"), True
    # Hits on an existing alias key must also be counted. 3 used to
    # mean '3 or more'. UINT8_MAX is deliberately never exact.
    for n in (2, 3, 4, 254, 255, 256):
        yield "repeat-" + str(n), UTILITY + repeats(n), n < 255
    # The declared pack alias already consumes one count substitution.
    for n in (253, 254):
        yield "make-" + str(n), UTILITY + repeats(n, "std::make_index_sequence<3>"), n < 254
    call = "int extra(std::index_sequence<4,1,4>*);\n"
    yield "unassigned-hit", UTILITY + repeats(3) + call, False
    yield "unassigned-saturation", UTILITY + repeats(254) + call, False
    yield "unassigned-prior", UTILITY + call + repeats(4), False
    yield "raw-repeat", UTILITY + repeats(1) + "int extra(std::integer_sequence<std::size_t,4,1,4>*);\n", False
    yield "generated-repeat", UTILITY + (
        "using Pair=std::make_index_sequence<2>;int extra(std::integer_sequence<std::size_t,0,1>*);\n"), False
    yield "generator-extra", UTILITY + (
        "using Pair=std::make_index_sequence<2>;int extra(std::selected_sequence_detail::generate<"
        "std::size_t,1,false,1>*);\n"), False
    yield "explicit", UTILITY + repeats(1) + "template struct std::integer_sequence<std::size_t,4,1,4>;\n", False
    yield "runtime", UTILITY + repeats(1) + "int count(){return S0::size();}\n", False
    yield "too-large", UTILITY + "using Extra=std::index_sequence<129>;\n", False
    yield "computed", UTILITY + "using Extra=std::make_index_sequence<1+1>;\n", False
    yield "demand", UTILITY + PROJECTIONS + "using Extra=client::Order<0,1>;\n", False
    yield "append", UTILITY + PROJECTIONS.replace("Order=std::index_sequence<I...", "Order=std::index_sequence<0,I..."), False
    yield "new-extent", UTILITY + PROJECTIONS.replace("make_index_sequence<N>", "make_index_sequence<N+1>"), False
    yield "default", UTILITY + PROJECTIONS.replace("N> using Count", "N=2> using Count"), False
    yield "nomination", UTILITY + "namespace std{inline namespace later{}}\n" + repeats(1), False


def run(c):
    source = c.work / "control.cpp"
    source.write_text(MAIN)
    control = c.compile_source(source, "control", course_object=True)
    reference = Elf(control.read_bytes()).function("main", 1)
    for label, body, accepted in cases():
        src = c.work / (label + ".cpp")
        src.write_text(body + MAIN)
        ordinary = c.compile_source(src, label + "-ordinary", course_object=True)
        obj, log, dep = [src.with_suffix(ext) for ext in (".obj", ".safety.jsonl", ".deps.json")]
        c.run(label, [*c.base, "--strict", f"--safety-report={log}", f"--dependency-facts={dep}",
                      "-c", src, "-o", obj], expected=int(not accepted))
        rows = [json.loads(line) for line in log.read_text().splitlines()]
        summary, = [r for r in rows if r["kind"] == "summary"]
        require(summary["accepted"] is accepted, label)
        if not accepted:
            issues = [r for r in rows if r.get("code") == "CXN0001" and r.get("unsupported")]
            require(issues and not obj.exists() and not dep.exists(), label)
            if label.startswith("unassigned") or label.endswith("-repeat") or label == "generator-extra":
                require(any("bounded integer sequence" in str(r) for r in issues), label)
            continue
        require(summary["objectBytes"] == obj.stat().st_size and
                all(summary["validated" + k] for k in ("LowIR", "ABI", "Machine", "Object")) and
                summary["functions"] == summary["sourceFunctionsChecked"] == summary["machineFunctions"] == 1 and
                exact_body(Elf(obj.read_bytes()).function("main", 1), reference) and
                exact_body(Elf(ordinary.read_bytes()).function("main", 1), reference), label)
        facts = json.loads(dep.read_text())
        require(facts["accepted"] and facts["complete"] and facts["safety"] == "strict", label)
        header = (ROOT / "sdk/runtime/include/cx/utility_core.hpp" if label == "renamed" else
                  ROOT / "sdk/native-minimal/freestanding-headers/include/utility")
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
    print("Strict bounded pack projections and concrete sequence uses PASS")


if __name__ == "__main__":
    main()
