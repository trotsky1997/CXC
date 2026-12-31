#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise presumed main-file observations on bounded ordinary Native impact reports."""
import argparse
import json
from pathlib import Path

from native_s40_check import NativeCheck, require


def observe(check, label, text, header=None):
    source = check.work / (label + ".cpp")
    source.write_text(text)
    path = check.work / (label + ".impact.json")
    obj = check.compile_source(source, external_inputs=[header] if header else [],
                               flags=[f"--impact-facts={path}"])
    report = json.loads(path.read_text())
    require(report["schema"] == "cxc.native-impact-facts.v1" and report["accepted"] is True
            and report["scope"] == "ordinary-tu-v1" and report["source"] == str(source)
            and report["safety"] == "ordinary-native" and report["target"] == "linux-x64"
            and report["cxxEdition"] == 29, label)
    rows, work = report["entities"], report["work"]
    require(0 < work["walkNodes"] <= 16384 and 0 <= work["directCalls"] <= 512
            and work["entityRows"] == len(rows) <= 256, work)
    for number, row in enumerate(rows, start=1):
        require(type(row["id"]) is int and row["id"] == number and row["kind"] == "function", row)
    data = report["definitionFacts"]
    require(data["schema"] == "cxc.native-definition-facts.v1"
            and data["scope"] == "ordinary-scalar-functions-v1", label)
    return report, obj


def sample(report, *, rows, nodes):
    data = report["definitionFacts"]
    require(report["work"]["truncated"] is True and data["complete"] is False
            and data["fallbackReasons"] == ["observation-budget"]
            and all(data[k] == [] for k in ("definitions", "overloadSets", "calls")), data)
    result = report["primarySample"]
    roots = result["rootCount"]
    require(result["schema"] == "cxc.native-primary-sample.v1"
            and result["scope"] == "presumed-main-file" and result["complete"] is False
            and result["reusable"] is False and result["nodeLimit"] is nodes
            and result["rowLimit"] is rows and result["skippedRoots"] == max(0, roots - 16384)
            and 0 <= result["primaryRoots"] <= min(roots, 16384), result)
    return result


def sites(report, sample, key, field):
    # The same numeric ID in another report may denote a different function.
    entities = {row["id"]: row["name"] for row in report["entities"]}
    positions = {}
    for row in sample[key]:
        position = row["line"], row["column"]
        target = row[field]
        require(all(type(c) is int and c > 0 for c in position) and position not in positions, row)
        if target is None:
            require(field == "selectedEntity", row)
            positions[position] = None
        else:
            require(type(target) is int and target in entities and entities[target], row)
            positions[position] = entities[target]
    return positions


def check_header(check):
    header = check.work / "crowded.hpp"
    header.write_text("int early() { return 1; }\n"
                      + "".join(f"int extra{i}() {{ return {i}; }}\n" for i in range(260))
                      + "int remote();\n")
    provider = check.work / "provider.cpp"
    provider.write_text("int remote() { return 39; }\n")
    external = check.compile_source(provider)
    local = "int local_value() { return 2; }"
    main = "int main() { return local_value() + early() + remote(); }"
    prefix = '#include "crowded.hpp"\n' + local + "\n"
    report, obj = observe(check, "crowded", prefix + main + "\n", header)
    result = sample(report, rows=True, nodes=False)
    names = [r["name"] for r in report["entities"]]
    require(len(names) == 256 and names[:2] == ["local_value", "main"] and "remote" not in names
            and result["skippedRoots"] == 0 and result["primaryRoots"] == 2, result)
    functions = sites(report, result, "functionSites", "entity")
    calls = sites(report, result, "callSites", "selectedEntity")
    require(functions == {(2, 5): "local_value", (3, 5): "main"}, functions)
    require(report["work"]["directCalls"] == 3 and calls == {
        (3, main.index("local_value(") + 1): "local_value",
        (3, main.index("early(") + 1): "early",
        (3, main.index("remote(") + 1): None}, calls)
    check.link_and_run("crowded", [obj, external], expected=42)

    # Change the presumed line, then the presumed file. A physical row on
    # another logical file must disappear, including calls in its body.
    text = (prefix + "#line 701\n" + main + '\n#line 901 "generated.cpp"\n'
            + "int generated() { return local_value(); }\n")
    mapped, _ = observe(check, "mapped", text, header)
    remap = sample(mapped, rows=True, nodes=False)
    require(remap["primaryRoots"] == 2 and mapped["work"]["directCalls"] == 4
            and sites(mapped, remap, "functionSites", "entity") == {(2, 5): "local_value", (701, 5): "main"}
            and sites(mapped, remap, "callSites", "selectedEntity") ==
            {(701, col): name for (_, col), name in calls.items()}, remap)


def check_roots(check):
    padding = 16412
    source = ("int first() { return 41; }\n" + ";\n" * padding
              + "int main() { return first() + 1; }\n")
    report, obj = observe(check, "roots", source)
    result = sample(report, rows=False, nodes=True)
    require(result["skippedRoots"] > 0 and result["primaryRoots"] == 16384
            and [r["name"] for r in report["entities"]] == ["main"]
            and sites(report, result, "functionSites", "entity") == {(padding + 2, 5): "main"}, result)
    # The skipped definition still participates in analysis and emission.
    check.link_and_run("roots", [obj], expected=42)


def check_calls(check):
    source = "int value() { return 42; }\nint main() {\n" + "  value();\n" * 512 + "  return value();\n}\n"
    report, _ = observe(check, "many_calls", source)
    result = sample(report, rows=True, nodes=False)
    calls = sites(report, result, "callSites", "selectedEntity")
    require(report["work"]["directCalls"] == 512
            and calls == {(line, 3): "value" for line in range(3, 515)}, result)


def check_identity(check):
    helper = "int helper(int n) { return n + 1; }\n"
    header = check.work / "tiny.hpp"
    header.write_text(helper)
    main = "int main() { return helper(41); }\n"
    included, _ = observe(check, "included", '#include "tiny.hpp"\n' + main, header)
    direct, _ = observe(check, "direct", helper + "\n" + main)

    def semantic(report):
        data = report["definitionFacts"]
        require(report["work"]["truncated"] is False and "primarySample" not in report
                and data["complete"] is True and data["fallbackReasons"] == []
                and {d["identity"] for d in data["definitions"]} == {"::helper(int)", "::main()"}
                and [(c["caller"], c["callee"]) for c in data["calls"]] ==
                [("::main()", "::helper(int)")], data)
        names = {r["id"]: "::" + r["name"] for r in report["entities"] if r["defined"]}
        require(all(names[d["entityId"]] == d["name"] for d in data["definitions"]), data)
        return {**data, "definitions": [{k: v for k, v in d.items() if k != "entityId"}
                                        for d in data["definitions"]]}

    require(included["entities"] != direct["entities"] and semantic(included) == semantic(direct),
            "different local ID order must preserve definition, overload and call identities")
    # An unsupported body also falls back, without any exhausted budget.
    other, _ = observe(check, "unsupported", "int f() { int n = 42; return n; }\n")
    require(other["work"]["truncated"] is False and "primarySample" not in other
            and other["definitionFacts"]["fallbackReasons"] == ["unsupported-body"], other)


def check_rejection(check):
    source = check.work / "rejected.cpp"
    source.write_text('#include "crowded.hpp"\nint main() { return no_such_function(); }\n')
    out = source.with_suffix(".impact.json")
    diag = source.with_suffix(".diag.json")
    obj = source.with_suffix(".o")
    check.run("rejected", [*check.base, f"--impact-facts={out}", f"--diagnostic-facts={diag}",
                           "-c", source, "-o", obj], expected=1)
    facts = json.loads(diag.read_text())
    require(facts["source"] == str(source) and facts["complete"] and not facts["accepted"]
            and facts["diagnostics"][0]["stage"] == "semantic"
            and "undeclared" in facts["diagnostics"][0]["message"]
            and not obj.exists() and not out.exists(), facts)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    check_header(check)
    check_roots(check)
    check_calls(check)
    check_identity(check)
    check_rejection(check)
    print("primary observations, complete identities and semantic refusal verified")


if __name__ == "__main__":
    main()
