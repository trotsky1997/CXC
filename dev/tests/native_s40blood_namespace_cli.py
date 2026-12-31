#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check namespace and internal-linkage observations on real ordinary Native units."""
import argparse
import hashlib
import json
from pathlib import Path

from native_s40_check import NativeCheck, require


GROUPS = ("records", "functions", "instances", "calls")
HEADER = """namespace api::v1 {
namespace { int select(int); }
}
namespace library {
template<class> struct Left {};
template<class> struct Right {};
template<class T> using Alias = Left<T>;
template<template<class> class Policy> struct Box {};
}
"""
OWNER = """#include "opened.hpp"
namespace api::v1 {
namespace {
struct State { int id; };
int select(int x) { return x; }
int select(long) { return 7; }
}
static int offset(int);
int offset(int x) { return x + 1; }
}
namespace api { namespace v1 {
namespace {
int first() { return select(4) + select(1L) + sizeof(State); }
}
int entry() { return offset(5) + first(); }
} }
namespace sibling {
namespace {
int select(int x) { return x + 2; }
namespace nested { int visit() { return select(8); } }
}
int entry() { return nested::visit(); }
}
namespace facade {
inline namespace stable { static int value() { return 11; } }
}
int main() { return api::v1::entry() + sibling::entry() + facade::value(); }
"""
TEMPLATES = """#include "opened.hpp"
int pick(library::Box<library::Left>) { return 20; }
int pick(library::Box<library::Right>) { return 22; }
int from_alias(library::Box<library::Alias>) { return 1; }
int main() { return pick(library::Box<library::Left>{}) + pick(library::Box<library::Right>{}); }
"""


def digest(text):
    return hashlib.sha256(text.encode()).hexdigest()


def prefix(path):
    return "::@tu-" + digest("tu-v1:" + str(path))


def load(path, source):
    doc = json.loads(path.read_bytes())
    require(doc["schema"] == "cxc.native-impact-facts.v1" and doc["source"] == str(source)
            and doc["safety"] == "ordinary-native" and doc["accepted"], path)
    data = doc["declarationObservations"]
    require(data["schema"] == "cxc.native-observed-declarations.v1"
            and data["scope"] == "main-file" and data["reusable"] is False, path)
    w = data["work"]
    size = sum(len(json.dumps(data[k], separators=(",", ":")).encode()) - 2 for k in GROUPS)
    require(0 < w["nodes"] <= 16384 and 0 <= w["bindings"] <= 4096 and 0 <= w["maxDepth"] <= 32
            and w["rowBytes"] == size <= 524288 and
            w["rows"] == sum(len(data[k]) for k in GROUPS) <= 512, w)
    for group in GROUPS:
        require(len({r["identity"] for r in data[group]}) == len(data[group]), (path, group))
    for row in data["functions"]:
        sig = row["signature"]
        key = row["templateHead"] + ":" + sig
        require(sig.startswith(row["name"] + "(") and row["familyIdentity"] == digest("family-v1:" + key)
                and row["identity"] == digest("function-v1:" + key + ":" + (row["constraintHash"] or "")), row)
    return data, doc["definitionFacts"]


def compile_unit(check, label, text, *, run=False):
    parent = check.work / label
    parent.mkdir()
    source = parent / "unit.cpp"
    source.write_text(text)
    path = check.work / (label + ".impact.json")
    obj = check.compile_source(source, name=label, flags=[f"-I{check.headers}", f"--impact-facts={path}"])
    data, definitions = load(path, source)
    if run:
        check.link_and_run(label, [obj], expected=42)
    return source, data, definitions


def edges(data):
    by_id = {r["identity"]: r["signature"] for r in data["functions"]}
    return [(by_id[c["caller"]], by_id[c["callee"]]) for c in data["calls"]]


def check_owners(check):
    a, data, definitions = compile_unit(check, "one", OWNER, run=True)
    b, other, _ = compile_unit(check, "two", OWNER)
    require(a.name == b.name and a != b and definitions["complete"] is False, definitions)
    for source, d in ((a, data), (b, other)):
        tag = prefix(source)
        first = tag + "::api::v1::@anonymous::"
        second = tag + "::sibling::@anonymous::"
        off = tag + "::api::v1::offset(int)"
        value = tag + "::facade::stable::value()"
        expected = [(first + "first()", first + "select(int)"), (first + "first()", first + "select(long int)"),
                    ("::api::v1::entry()", off), ("::api::v1::entry()", first + "first()"),
                    (second + "nested::visit()", second + "select(int)"),
                    ("::sibling::entry()", second + "nested::visit()"), ("::main()", "::api::v1::entry()"),
                    ("::main()", "::sibling::entry()"), ("::main()", value)]
        require(not d["unknown"] and not d["truncated"] and edges(d) == expected, (d["unknown"], edges(d)))
        require(len(d["functions"]) == 10 and not d["instances"], d["functions"])
        record, = d["records"]
        require(record["name"] == first + "State" and record["size"] == 4
                and record["identity"] == digest("class-v1:" + record["name"]), record)
    ids = {r["identity"] for r in data["functions"]}
    shared = {r["identity"] for r in data["functions"]
              if r["name"] in ("::api::v1::entry", "::sibling::entry", "::main")}
    require(len(shared) == 3 and ids.intersection(r["identity"] for r in other["functions"]) == shared,
            "unrelated internal entities merged across equal basenames")
    require(data["records"][0]["identity"] != other["records"][0]["identity"], "anonymous classes merged")


def check_positions(check):
    src = check.work / "positions.cpp"
    src.write_text("""namespace first {
#ifdef SHIFT
namespace extra {}
namespace { static int local(int n) { return n + 1; } }
#else
namespace { static int local(int n) { return n; } }
#endif
int run() { return local(42); }
}
""")
    prior = None
    for label, flags in (("before", []), ("after", ["-DSHIFT=1"])):
        path = check.work / (label + ".impact.json")
        obj = check.compile_source(src, name=label, flags=[*flags, f"--impact-facts={path}"])
        d, facts = load(path, src)
        require(not facts["complete"] and not d["unknown"] and edges(d) ==
                [("::first::run()", prefix(src) + "::first::@anonymous::local(int)")], d)
        identities = [r["identity"] for group in GROUPS for r in d[group]]
        line = d["functions"][0]["line"]
        if prior:
            require(prior[0] == identities and prior[1] != line and prior[2] != obj.read_bytes(),
                    "position or body edit changed local identity, or object edit was absent")
        prior = identities, line, obj.read_bytes()


def check_arguments(check):
    _, data, _ = compile_unit(check, "templates", TEMPLATES, run=True)
    signatures = ["::pick(::library::Box<@template::library::" + name + ">)" for name in ("Left", "Right")]
    require([r["signature"] for r in data["functions"]] == signatures +
            ["::from_alias(::library::Box<@alias::library::Alias>)", "::main()"], data["functions"])
    require(edges(data) == [("::main()", sig) for sig in signatures], data["calls"])


def check_limits(check):
    _, d, _ = compile_unit(check, "deep", "namespace {" * 33 + "int omitted();" + "}" * 33)
    require(d["truncated"] and d["work"]["maxDepth"] == 32 and not d["functions"]
            and "observation-budget" in d["unknown"], d)
    _, d, _ = compile_unit(check, "wide", "".join("namespace x%d {}\n" % i for i in range(4097)))
    require(d["truncated"] and d["work"]["bindings"] == 4096 and "observation-budget" in d["unknown"]
            and "unbound-namespace" not in d["unknown"], d)


def check_negative(check):
    # An alias or using-directive must not create a second scope owning this function.
    text = """namespace real { namespace { int f() { return 42; } } }
namespace alias = real;
namespace consumer { using namespace real; int read() { return f(); } }
"""
    path, d, _ = compile_unit(check, "alias", text)
    require(len(d["functions"]) == 2 and edges(d) ==
            [("::consumer::read()", prefix(path) + "::real::@anonymous::f()")], d)
    # A non-absolute primary cannot safely distinguish unrelated relative names.
    src = Path("relative.cpp")
    (check.work / src).write_text("static int f(){return 1;} int g(){return f();}\n")
    report = check.work / "relative.impact.json"
    check.run("relative", [*check.base, f"--impact-facts={report}", "-c", src, "-o", check.work / "relative.o"])
    d, definitions = load(report, src)
    require(not definitions["complete"] and "unscoped-local-identity" in d["unknown"]
            and [f["name"] for f in d["functions"]] == ["::g"] and not d["calls"], d)
    bad = check.work / "bad.cpp"
    bad.write_text("namespace real {} namespace alias = real; namespace alias { int f(); }\n")
    impact = check.work / "bad.impact.json"
    check.reject_semantic(bad, "a namespace alias cannot be extended", flags=[f"--impact-facts={impact}"])
    require(not impact.exists(), "rejected namespace published impact facts")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.headers.mkdir()
    (check.headers / "opened.hpp").write_text(HEADER)
    check_owners(check)
    check_positions(check)
    check_arguments(check)
    check_limits(check)
    check_negative(check)
    print("ordinary Native namespace observations accepted")


if __name__ == "__main__":
    main()
