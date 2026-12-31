#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check pre-optimization LowIR definitions alongside a bounded ordinary frontend walk."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess

from native_s40_check import NativeCheck, ROOT, require


MAPPER = ROOT / "dev/src/driver/native_cpp2_source_map.cpp"
HEADER = MAPPER.with_suffix(".h")
CLIENT = ROOT / "dev/tests/fixtures/native_lowered_facts/mapping.cpp"
CASES = {"caller": 41, "body": 44, "signature": 41, "macro": 45, "position": 41, "optimized": 41}
PIVOT = "const size_t at=first+(last-first)/2;\n        const auto& span=segments_[at];"


def read(path):
    return json.loads(path.read_bytes())


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def replace_one(source, old, new):
    require(source.count(old) == 1, "edit anchor moved: " + old)
    return source.replace(old, new)


def record(check):
    work = check.work
    check.base += ["-nostdinc", "-nostdinc++"]

    def build(name, source, *flags, impact=True):
        path = work / (name + ".impact.json")
        options = [*flags, f"--impact-facts={path}"] if impact else list(flags)
        obj = check.compile_source(source, name, required=[HEADER], flags=options)
        require(path.exists() == impact, name)
        return obj

    # Compile the real implementation with and without observation, then change only
    # segment()'s binary search pivot in a private copy.
    mapper = work / "mapper.cpp"
    mapper.write_bytes(MAPPER.read_bytes())
    build("off", mapper, impact=False)
    original = build("map", mapper)
    (work / "map.source").write_bytes(mapper.read_bytes())
    mapper.write_text(replace_one(MAPPER.read_text(), PIVOT, PIVOT.replace("last-first", "last-first-1")))
    (work / "pivot.source").write_bytes(mapper.read_bytes())
    pivot = build("pivot", mapper)
    source = work / "mapping.cpp"
    text = CLIENT.read_text()
    revisions = {
        "body": replace_one(text, "step_one(int n) { return n + 1;", "step_one(int n) { return n + 2;"),
        # Keep C linkage stable while changing the lowered parameter width.
        "signature": replace_one(text, "widen(long n)", "widen(int n)"),
        "position": "// two extra physical lines\n\n" + text,
    }
    for name, expected in CASES.items():
        source.write_text(revisions.get(name, text))
        (work / (name + ".source")).write_bytes(source.read_bytes())
        flags = ["-DPICK=step_three"] if name == "macro" else []
        if name == "optimized":
            check.base[check.base.index("-O0")] = "-O2"
            build("optimized-off", source, impact=False)
        obj = build(name, source, *flags)
        check.link_and_run(name, [original, obj], expected=expected)
        if name == "optimized":
            check.base[check.base.index("-O2")] = "-O0"
        if name == "caller":
            check.link_and_run("pivot", [pivot, obj], expected=expected)
            check.run("caller-ir", [*check.base, "-S", "-emit-lowir", source, "-o", work / "caller.lowir"])

    source.write_text(text)
    check.run("rejected", [*check.base, "-DPICK=missing_step", f"--impact-facts={work / 'rejected.impact.json'}",
                           f"--dependency-facts={work / 'rejected.deps.json'}",
                           f"--diagnostic-facts={work / 'rejected.diag.json'}",
                           "-c", source, "-o", work / "rejected.o"], expected=1)

    # More definitions than the report allows. The compiler must still emit an object.
    over = work / "over.cpp"
    over.write_text("".join(f"int lowered_{i}() {{ return {i}; }}\n" for i in range(12289)))
    check.compile_source(over, flags=[f"--impact-facts={work / 'over.impact.json'}"])


def record_names(check):
    # An external call target can exceed the name budget even with one local definition.
    check.base += ["-nostdinc", "-nostdinc++"]
    for size in (1024, 1025):
        name = f"callee_{size}"
        symbol = "x" * size
        source = check.work / (name + ".cpp")
        source.write_text(f'extern "C" int {symbol}();\nint main() {{ return {symbol}(); }}\n')
        report = check.work / (name + ".impact.json")
        check.compile_source(source, flags=[f"--impact-facts={report}"])


def lowered(report, *, reason="observed"):
    require(report["schema"] == "cxc.native-impact-facts.v1" and report["accepted"] and
            report["safety"] == "ordinary-native" and report["target"] == "linux-x64", "impact scope")
    block = report["loweredDefinitions"]
    require(block["schema"] == "cxc.native-lowered-definitions.v1" and
            block["scope"] == "pre-optimization-lowir" and block["reusable"] is False and
            block["reason"] == reason and block["complete"] is (reason == "observed"),
            "invalid lowered definition contract")
    rows = block["functions"]
    if reason != "observed":
        require(rows == [], "partial graph escaped")
        return {}
    require(0 < len(rows) <= 12288, len(rows))
    names = [r["name"] for r in rows]
    require(names == sorted(set(names)) and sum(len(r["callees"]) for r in rows) <= 32768, "function order/budget")
    for row in rows:
        calls = row["callees"]
        require(calls == sorted(set(calls)) and all(re.fullmatch(r"[ -~]{1,1024}", s) for s in [row["name"], *calls])
                and type(row["indirectCalls"]) is int and row["indirectCalls"] >= 0 and
                all(re.fullmatch("[0-9a-f]{64}", row[k]) for k in ("interfaceSha256", "definitionSha256")), row)
    return {r["name"]: r for r in rows}


def defined(work, name):
    # The object table corroborates the observed public names independently of LowIR.
    text = subprocess.check_output(["readelf", "--wide", "--symbols", work / (name + ".o")], text=True)
    result = set()
    for line in text.splitlines():
        fields = line.split()
        if len(fields) == 8 and fields[3] == "FUNC" and fields[6] != "UND":
            result.add(fields[7])
    return result


def changes(before, after, key):
    require(before.keys() == after.keys(), "function set changed")
    return sorted(name for name in before if before[name][key] != after[name][key])


def verify_lowir(work, client, names):
    # Recompute the seven C boundaries and definitions from a separate -S -emit-lowir
    # action without impact observation. Only this fixture's plain signatures are parsed.
    text = (work / "caller.lowir").read_bytes()
    for name in names:
        match = re.search(rb"^function @" + name.encode() + rb"(\([^\n]*\) -> [^\n]*) \{\n.*?^\}\n",
                          text, re.M | re.S)
        require(match, "no emitted LowIR for " + name)
        indices = iter(range(2))
        boundary = re.sub(rb"%\w+ : ", lambda _: b"%" + str(next(indices)).encode() + b" : ", match[1])
        # Unnamed arguments of indirect signatures use ordinals in observations.
        definition = match[0].replace(b"as (%arg0 : i32)", b"as (%0 : i32)")
        require(hashlib.sha256(boundary).hexdigest() == client[name]["interfaceSha256"] and
                hashlib.sha256(definition).hexdigest() == client[name]["definitionSha256"], name)
        if name == "twice":
            require(definition.count(b"call i32 @step_one(") == 2, "lost repeated direct call")
        if name == "through":
            require(definition.count(b"call i32 %") == 1, "missing indirect call")


def verify(work):
    require((work / "map.source").read_bytes() == MAPPER.read_bytes() and
            (work / "caller.source").read_bytes() == CLIENT.read_bytes(), "input drift")
    for off, on in (("off", "map"), ("optimized-off", "optimized")):
        require((work / (off + ".o")).read_bytes() == (work / (on + ".o")).read_bytes() and
                read(work / (off + ".diag.json")) == read(work / (on + ".diag.json")) and
                not (work / (off + ".impact.json")).exists(), f"observation changed {on} output")
    failure = read(work / "rejected.diag.json")
    require(read(work / "rejected.json")["rc"] == 1 and failure["complete"] and not failure["accepted"] and
            failure["diagnostics"][0]["stage"] == "semantic" and
            failure["diagnostics"][0]["message"] == "undeclared function name" and
            not any((work / ("rejected." + s)).exists() for s in ("o", "impact.json", "deps.json")), failure)
    reports = {}
    rows = {}
    for name in ("map", "pivot", *CASES, "over"):
        report = read(work / (name + ".impact.json"))
        deps = read(work / (name + ".deps.json"))
        require(deps["accepted"] and deps["complete"] and deps["source"] == report["source"] and
                deps["objectBytes"] == (work / (name + ".o")).stat().st_size, name)
        source = work / (name + ".source") if name != "over" else work / "over.cpp"
        inputs = {r["path"]: r["sha256"] for r in deps["inputs"]}
        require(inputs[report["source"]] == digest(source), name)
        if name != "over":
            require(inputs[str(HEADER)] == digest(HEADER) and report["work"]["walkNodes"] == 16384, name)
        front = report["definitionFacts"]
        require(report["work"]["truncated"] and not front["complete"] and
                "observation-budget" in front["fallbackReasons"], "expected bounded frontend")
        rows[name] = lowered(report, reason="observation-budget" if name == "over" else "observed")
        reports[name] = {"work": report["work"], "functions": len(rows[name]),
                         "edges": sum(len(r["callees"]) for r in rows[name].values()),
                         "objectSha256": digest(work / (name + ".o"))}
        if name in CASES or name == "pivot":
            rc = read(work / (name + "-run.json"))["rc"]
            require(rc == CASES.get(name, 41) and read(work / (name + ".proof.json"))["proof"]["accepted"], name)
            reports[name]["result"] = rc
    require(len(defined(work, "over")) >= 12289, "over-budget artifact lost definitions")
    names = work / "names"
    exact = lowered(read(names / "callee_1024.impact.json"))
    require(list(exact) == ["main"] and exact["main"]["callees"] == ["x" * 1024], "long call name")
    lowered(read(names / "callee_1025.impact.json"), reason="unavailable-lowering")
    for size in (1024, 1025):
        name = f"callee_{size}"
        require("main" in defined(names, name), name)
        reports[name] = {"objectSha256": digest(names / (name + ".o")),
                         "reason": read(names / (name + ".impact.json"))["loweredDefinitions"]["reason"]}
    product = rows["map"]
    symbols = defined(work, "map")

    def method(name):
        matches = [s for s in symbols if f"NativeCpp2SourceMap{len(name)}{name}E" in s]
        require(len(matches) == 1 and matches[0] in product, (name, matches))
        return matches[0]

    segment = method("segment")
    point = method("point")
    require(all(segment in product[method(name)]["callees"] for name in ("point", "copied_range")),
            "production direct callers")
    require(changes(product, rows["pivot"], "interfaceSha256") == [] and
            changes(product, rows["pivot"], "definitionSha256") == [segment], "production body separation")
    client = rows["caller"]
    required = {"step_one", "step_three", "widen", "twice", "through", "count_down", "main"}
    verify_lowir(work, client, required)
    require(required <= defined(work, "caller") and required <= client.keys() and point not in client and
            {point, "twice", "count_down", "through", "widen"} <= set(client["main"]["callees"]),
            "cross-TU call missing")
    require(client["twice"]["callees"] == ["step_one"] and client["count_down"]["callees"] == ["count_down"]
            and client["through"]["indirectCalls"] == 1 and client["through"]["callees"] == [] and
            rows["macro"]["twice"]["callees"] == ["step_three"], "direct/indirect call mismatch")
    require(all(rows["optimized"][name] == client[name] for name in required) and
            reports["optimized"]["objectSha256"] != reports["caller"]["objectSha256"],
            "expected identical pre-optimization user functions across different optimizer outputs")
    for name in ("body", "signature", "macro", "position"):
        interfaces = changes(client, rows[name], "interfaceSha256")
        definitions = changes(client, rows[name], "definitionSha256")
        require(interfaces == (["widen"] if name == "signature" else []), (name, interfaces))
        if name == "signature":
            require({"widen"} <= set(definitions) <= {"widen", "main"}, definitions)
        else:
            require(definitions == {"body": ["step_one"], "macro": ["twice"], "position": []}[name],
                    (name, definitions))
        reports[name].update(interfaces=interfaces, definitions=definitions)
    require(rows["position"] == client and reports["position"]["objectSha256"] == reports["caller"]["objectSha256"],
            "physical coordinates affected lowered definitions")
    reports["pivot"]["definitions"] = [segment]
    return reports


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--compiler")
    parser.add_argument("--runner")
    parser.add_argument("--verify-only", action="store_true")
    args = parser.parse_args()
    work = args.directory.resolve()
    if not args.verify_only:
        if not args.compiler:
            parser.error("--compiler required for collection")
        record(NativeCheck(args.compiler, work, args.runner, edition=29))
        record_names(NativeCheck(args.compiler, work / "names", args.runner, edition=29))
    reports = verify(work)
    result = work / "summary.json"
    if args.verify_only:
        require(read(result) == reports, "changed output summary")
    else:
        result.write_text(json.dumps(reports, indent=2) + "\n")
    print("verified production LowIR, direct and indirect calls, edits and overflow")


if __name__ == "__main__":
    main()
