#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check opt-in include observations against real ordinary Native builds and syntax-only analysis."""
import argparse
import hashlib
import json
import os
from pathlib import Path

from native_s40_check import NativeCheck, require


def load(path):
    return json.loads(path.read_bytes())


def put(path, text):
    path.parent.mkdir(exist_ok=True, parents=True)
    path.write_text(text)
    return path


def project(d):
    put(d/"once.hpp", "#pragma once\nconstexpr int base = 2;\n")
    put(d/"guard.hpp", '#ifndef GUARD_HPP\n#define GUARD_HPP\n#include "once.hpp"\n#endif\n')
    put(d/"a/relay.hpp", '#include "leaf.inc"\n')
    put(d/"a/leaf.inc", "constexpr int left = 17;\n")
    put(d/"b/leaf.inc", "constexpr int right = 18;\n")
    os.link(d/"a/relay.hpp", d/"b/relay.hpp")
    os.link(d/"once.hpp", d/"alias.hpp")
    put(d/"body.inc", "constexpr int VAR = NUMBER;\n")
    put(d/"first/chain.hpp", """#if !__has_include_next(<chain.hpp>)
#error expected second chain.hpp
#endif
#include_next <chain.hpp>
""")
    put(d/"second/chain.hpp", "constexpr int bonus = 2;\n")
    put(d/"exists.inc", "#error existence probes never enter this file\n")
    return put(d/"case.cpp", """#include "guard.hpp"
#include "alias.hpp"
#include "guard.hpp"
#undef GUARD_HPP
#include "guard.hpp"
#include "a/relay.hpp"
#include "b/relay.hpp"
#line 301 "elsewhere/only-logical.hpp"
#define BODY "body.inc"
#define VAR x
#define NUMBER 1
#include BODY
#undef VAR
#undef NUMBER
#define VAR y
#define NUMBER 2
#include BODY
#include <chain.hpp>
#define EXISTS "exists.inc"
#if !__has_include(EXISTS) || __has_include("missing.inc")
#error wrong probe result
#endif
#if 0
#include "inactive.inc"
#endif
int main() { return left + right + base + bonus + x + y; }
""")


def envelope(trace, src, obj, units=1):
    require(trace["schema"] == "cxc.native-include-trace.v1" and trace["scope"] == "ordinary-preprocessor"
            and trace["reusable"] is False and trace["complete"] is trace["accepted"] is True
            and trace["truncated"] is False and trace["reason"] == "observed"
            and trace["cxxEdition"] == 29 and trace["source"] == str(src)
            and trace["object"] == (str(obj) if obj else None) and trace["unitCount"] == units
            and trace["eventCount"] == len(trace["events"]) <= 131072, src)
    return trace["events"]


def check_events(events, src, deps):
    require(events[0]["event"] == "start" and events[-1]["event"] == "end", src)
    counters = ("sourceTokens", "sourceTokenBytes", "expandedTokens", "expandedBytes", "images",
                "bufferBytes", "probes")
    inputs = {r["path"]: r for r in deps["inputs"]}
    stack, groups, requests = [], [], []
    previous = dict.fromkeys(counters, 0)
    probes = 0
    for e in events:
        kind = e["event"]
        require(e["tu"] == 1 and all(e[k] >= previous[k] for k in counters), e)
        previous = e
        if "sha256" in e and e["sha256"] is not None:
            data = inputs[e["path"]]
            require((e["device"], e["inode"], e["rawBytes"], e["sha256"]) ==
                    (data["device"], data["inode"], data["bytes"], data["sha256"]), e)
        if kind in ("start", "enter") or (kind == "result" and e["status"] == "entered"):
            stack.append(e["frame"])
        require(stack and e["frame"] == stack[-1], e)
        if kind in ("leave", "end"):
            stack.pop()
        if kind == "request":
            require(not requests, e)
            requests.append(e)
        if kind == "candidate":
            probes += 1
            require(requests and e["probes"] == probes, e)
            requests.append(e)
        if kind == "result":
            require(len(requests) >= 2, e)
            req, *candidates = requests
            require(all(c["status"] == "failed" for c in candidates[:-1]), candidates)
            if "path" in e:
                require(candidates[-1]["path"] == e["path"] and candidates[-1]["status"] != "failed", e)
            else:
                require(e["status"] == "absent" and candidates[-1]["status"] == "failed", e)
            groups.append((req, candidates, e))
            requests.clear()
    require(not stack and not requests and probes == deps["probeAttempts"]
            and all(previous[k] > 0 for k in counters), src)
    return groups


def detail(groups):
    def rows(name):
        return [g for g in groups if g[0]["name"] == name]

    require(not rows("inactive.inc"), groups)
    require([r["status"] for _, _, r in rows("guard.hpp")] == ["entered", "guard", "entered"], groups)
    require([r["status"] for _, _, r in rows("once.hpp")] == ["entered", "once"], groups)
    alias, = rows("alias.hpp")
    require(alias[2]["status"] == "once" and alias[1][-1]["status"] == "cached"
            and not alias[1][-1]["pathCached"] and alias[2]["firstPath"].endswith("/once.hpp"), alias)
    require([r["path"].split("/")[-2] for _, _, r in rows("leaf.inc")] == ["a", "b"], groups)
    relay = [rows(s+"/relay.hpp")[0][2] for s in ("a", "b")]
    require(relay[0]["path"] == relay[1]["firstPath"] != relay[1]["path"]
            and relay[0]["inode"] == relay[1]["inode"], relay)

    repeats = rows("body.inc")
    require([q["line"] for q, _, _ in repeats] == [12, 17] and repeats[1][1][-1]["pathCached"] is True
            and all(q["expanded"] and q["column"] == 2 and r["status"] == "entered" for q, _, r in repeats),
            repeats)
    chain = rows("chain.hpp")
    require([(q["next"], q["op"], r["status"]) for q, _, r in chain] ==
            [(False, "include", "entered"), (True, "has-include", "present"), (True, "include", "entered")], chain)
    first = chain[0][1][-1]["index"]
    for q, candidates, r in chain[1:]:
        require(q["searchIndex"] == first and candidates[0]["index"] == first+1
                and len(candidates) == 1 and r["path"].endswith("/second/chain.hpp"), q)
    found, = rows("exists.inc")
    absent, = rows("missing.inc")
    require(absent[1][0]["group"] == "relative" and absent[1][0]["index"] == -1
            and [c["index"] for c in absent[1][1:]] == list(range(len(absent[1])-1))
            and len(absent[1]) >= 3, absent)
    require(found[2]["status"] == "present" and found[0]["expanded"] and absent[2]["status"] == "absent"
            and all(g[0]["line"] == 20 for g in (found, absent)), [found, absent])


def compare(check):
    d = check.work
    src = project(d)
    check.base.extend((f"-I{d/'first'}", f"-I{d/'second'}"))
    headers = list(d.rglob("*.hpp")) + list(d.rglob("*.inc"))
    trace = d/"compile.trace.json"
    before = check.compile_source(src, "before", flags=[f"--impact-facts={d/'before.impact'}"],
                                  external_inputs=headers)
    after = check.compile_source(src, "after", flags=[f"--impact-facts={d/'after.impact'}",
                                 f"--native-include-trace={trace}"], external_inputs=headers)
    require(before.read_bytes() == after.read_bytes(), "object changed")
    for suffix in (".diag.json", ".impact"):
        require((d/("before"+suffix)).read_bytes() == (d/("after"+suffix)).read_bytes(), "changed "+suffix)
    deps = load(d/"after.deps.json")
    require(dict(deps, object=str(before)) == load(d/"before.deps.json"), "dependency report changed")
    events = envelope(load(trace), src, after)
    groups = check_events(events, src, deps)
    detail(groups)
    once = [e["frame"] for e in events if e["event"] == "pragma-once"]
    closed = [e["frame"] for e in events if e["event"] == "leave" and e["closedGuard"]]
    require(once == [r["frame"] for q, _, r in groups if q["name"] == "once.hpp" and r["status"] == "entered"]
            and closed == [r["frame"] for q, _, r in groups if q["name"] == "guard.hpp" and r["status"] == "entered"],
            (once, closed))
    check.link_and_run("case", [after])
    analysis = d/"analysis.json"
    syntax = d/"syntax.trace.json"
    make = d/"syntax.d"
    args = [*check.base, "-fsyntax-only", f"--native-include-trace={syntax}",
            f"--native-analysis-facts={analysis}", "-MD", "-MF", make]
    check.run("inspect", [*args, src])
    data = load(analysis)
    require(data["schema"] == "cxc.native-analysis.v1" and data["reusable"] is False
            and data["diagnostics"] == load(d/"after.diag.json") and bool(make.read_bytes()), src)
    require(events == envelope(load(syntax), src, None), "analysis used a different input stream")

    evidence = data["dependencies"]
    require(evidence["schema"] == "cxc.native-analysis-inputs.v1" and evidence["cacheable"] is False
            and evidence["complete"] and "object" not in evidence and "objectBytes" not in evidence
            and all(deps[k] == evidence[k] for k in ("inputs", "includeProbes", "probeAttempts", "inputBytes",
                                                      "inputIdentities", "source", "cxxEdition")), evidence)
    expected = load(d/"after.impact")
    del expected["loweredDefinitions"]
    require(data["semantic"] == expected, "different pre-lowering observations")
    missing = put(d/"missing.cpp", '#line 23 "logical.cpp"\n#include "not-present.hpp"\n')
    bad = put(d/"bad.cpp", 'int main() { return unbound(); }\n')
    saved = {p: p.read_bytes() for p in (analysis, syntax, make, trace, after)}
    check.run("semantic-refusal", [*args, bad], expected=1)
    check.run("conflict", [*check.base, "-fsyntax-only", f"--native-analysis-facts={syntax}",
                           f"--native-include-trace={syntax}", src], expected=1)
    check.run("same-object", [*check.base, f"--native-include-trace={after}", "-c", src, "-o", after], expected=1)
    for label, extra in (("plain", []), ("tracked", [f"--native-include-trace={trace}"])):
        diag = d/f"{label}.diag.json"
        check.run(label, [*check.base, *extra, f"--diagnostic-facts={diag}", "-c", missing,
                          "-o", after], expected=1)
    require((d/"plain.diag.json").read_bytes() == (d/"tracked.diag.json").read_bytes()
            and load(d/"plain.json")["stderr"] == load(d/"tracked.json")["stderr"]
            and "logical.cpp" in load(d/"tracked.json")["stderr"], "changed missing-header diagnostics")
    require(all(p.read_bytes() == data for p, data in saved.items()), "failure replaced a committed output")


def resources(check):
    d = check.work
    blob = d/"payload.bin"
    blob.write_bytes(bytes([42, 7]))
    src = put(d/"resource.cpp", """#if !__has_embed("payload.bin" limit(1))
#error missing payload
#endif
const unsigned char bytes[] = {
#embed "payload.bin" limit(1)
};
int main() { return bytes[0]; }
""")
    trace = d/"resource.trace.json"
    obj = check.compile_source(src, flags=[f"--native-include-trace={trace}"], external_inputs=[blob])
    events = envelope(load(trace), src, obj)
    groups = check_events(events, src, load(d/"resource.deps.json"))
    require([(q["op"], r["status"]) for q, _, r in groups] ==
            [("has-embed", "present"), ("embed", "embedded")], groups)
    for _, candidates, hit in groups:
        require(candidates[-1]["status"] == "available" and hit["rawBytes"] == 2
                and hit["selectedBytes"] == 1 and hit["offset"] == 0
                and hit["sha256"] == hashlib.sha256(blob.read_bytes()).hexdigest(), hit)
    check.link_and_run("resource", [obj])


def modules(check):
    d = check.work
    header = put(d/"answer.inc", "#define VALUE 42\n")
    interface = put(d/"answer.cppm", 'module;\n#include "answer.inc"\nexport module answer;\n'
                    'export extern "C++" { namespace api { constexpr int value() { return VALUE; } } }\n')
    src = put(d/"use.cpp", "import answer;\nint main() { return api::value(); }\n")
    bmi = d/"answer.bmi"
    first = check.compile_source(interface, flags=["--module-ordinary", "--module-provider=answer",
                                f"--module-bmi={bmi}", f"--module-facts={d/'answer.module.json'}"],
                                external_inputs=[header])
    trace = d/"use.trace.json"
    second = check.compile_source(src, flags=["--module-ordinary", f"--module-import=answer={bmi}",
                                  f"--module-import-facts={d/'use.module.json'}", f"--native-include-trace={trace}"],
                                  external_inputs=[bmi, interface, header])
    events = envelope(load(trace), src, second, units=2)
    starts = {e["tu"]: e["path"] for e in events if e["event"] == "start"}
    require(starts == {1: str(src), 2: str(interface)} and
            sorted(e["tu"] for e in events if e["event"] == "end") == [1, 2], starts)
    require([(e["tu"], e["owner"]) for e in events if e["event"] == "request"] ==
            [(2, str(interface))], "module cursors mixed")
    check.link_and_run("use", [first, second])


def stress(check):
    d = check.work
    header = put(d/"repeat.hpp", "#pragma once\n")
    src = put(d/"limit.cpp", '#include "repeat.hpp"\n'*44000 + "int main() { return 42; }\n")
    trace = d/"limit.trace.json"
    check.compile_source(src, flags=[f"--native-include-trace={trace}"], external_inputs=[header])
    report = load(trace)
    require(report["accepted"] is True and report["complete"] is report["reusable"] is False
            and report["truncated"] is True and report["reason"] == "event-budget"
            and 0 < report["eventCount"] == len(report["events"]) <= 131072
            and trace.stat().st_size <= 32*1024*1024, "budget did not preserve an explicit prefix")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--stress", action="store_true")
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    compare(check)
    resources(check)
    modules(check)
    if args.stress:
        stress(check)
    print("include tracing, analysis and rollback verified")


if __name__ == "__main__":
    main()
