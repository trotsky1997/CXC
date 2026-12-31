#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise Native typed definition and lookup observations across real TU edits."""
import argparse
import hashlib
import json
from pathlib import Path
import re

from native_s40_check import NativeCheck, require


def keyed(rows, key="identity"):
    index = {row[key]: row for row in rows}
    require(len(index) == len(rows), "duplicate " + key)
    return index


def semantic(facts):
    # entityId joins into this invocation's typed entities only.
    return {**facts, "definitions": [{k: v for k, v in row.items() if k != "entityId"}
                                     for row in facts["definitions"]]}


def validate(report, expected_reason):
    data = report["definitionFacts"]
    require(report["accepted"] and report["schema"] == "cxc.native-typed-facts.v1" and
            data["schema"] == "cxc.native-definition-facts.v1" and
            data["scope"] == "ordinary-scalar-functions-v1", "unexpected report")
    if expected_reason:
        require(data["complete"] is False and data["fallbackReasons"] == [expected_reason] and
                all(data[key] == [] for key in ("definitions", "overloadSets", "calls")), data)
        return data
    require(data["complete"] is True and data["fallbackReasons"] == [], data)
    declarations = {r["entityId"] for r in report["declarations"]}
    entities = keyed(report["entities"], "id")
    definitions = keyed(data["definitions"])
    calls = keyed(data["calls"])
    families = keyed(data["overloadSets"], "name")
    selected = sorted(x["entityId"] for x in report["expressions"] if x["directCall"])
    require(len(selected) == report["work"]["directCalls"] == len(calls) and
            selected == sorted(definitions[x["callee"]]["entityId"] for x in calls.values()), calls)
    for key, row in definitions.items():
        local = entities[row["entityId"]]
        require(row["entityId"] in declarations and local["kind"] == "function" and local["defined"] and
                key.startswith(row["name"] + "(") and row["name"].split("::")[-1] == local["name"] and
                key in families[local["name"]]["members"], row)
        for field in ("interfaceSha256", "implementationSha256"):
            require(re.fullmatch("[0-9a-f]{64}", row[field]), row)
    for name, row in families.items():
        members = sorted(k for k, r in definitions.items() if r["name"].split("::")[-1] == name)
        digest = hashlib.sha256(b"overloads-v1")
        for member in members:
            digest.update(b"64:" + definitions[member]["interfaceSha256"].encode("ascii"))
        require(row["members"] == members and row["sha256"] == digest.hexdigest(), row)
    for key, row in calls.items():
        require(row["caller"] in definitions and key.startswith(row["caller"] + "#return") and
                row["callee"] in row["candidates"] and
                set(row["candidates"]) <= set(families[row["overloadSet"]]["members"]) and
                row["argumentCount"] == len(row["argumentTypes"]), row)
    return data


BASE = """namespace ledger {
int adjust(int value) { return value + 1; }
int apply(int value) { return adjust(value); }
}
int main() { return ledger::apply(40); }
"""


def snapshots(check):
    source = check.work / "edit.cpp"

    def edit(name, text, *, reason=None, run=None):
        source.write_text(text)
        (check.work / (name + ".cpp")).write_bytes(source.read_bytes())
        output = check.work / (name + ".typed.json")
        obj = check.compile_source(source, name=name, flags=[f"--typed-facts={output}"])
        deps = json.loads((check.work / (name + ".deps.json")).read_text())
        require(len(deps["inputs"]) == 1 and
                deps["inputs"][0]["sha256"] == hashlib.sha256(source.read_bytes()).hexdigest(), deps)
        report = json.loads(output.read_text())
        require(report["source"] == str(source), "mistaken source")
        data = validate(report, reason)
        if run is not None:
            check.link_and_run(name, [obj], expected=run)
        return data

    return edit


def check_bindings(check, edit):
    first = edit("first", "int pick(int x,int){return x;} int main(){return pick(41,42);}", run=41)
    second = edit("second", "int pick(int,int x){return x;} int main(){return pick(41,42);}", run=42)
    selected = "::pick(int,int)"
    require(first["calls"] == second["calls"] and first["overloadSets"] == second["overloadSets"] and
            keyed(first["definitions"])[selected]["implementationSha256"] !=
            keyed(second["definitions"])[selected]["implementationSha256"], second)
    # A forward declaration and the definition have one semantic identity.
    # Capture each local edge once, including back edges, without recursively
    # hashing the implementation of a runtime callee into its caller.
    cycle = edit("cycle", """int a(int);
int b(int m) {return m ? a(m-1) : 41;}
int a(int n) {return n ? b(n-1) : 42;}
int main() {return a(4);}
""", run=42)
    edges = {x["identity"]: x["callee"] for x in cycle["calls"]}
    require(len(cycle["definitions"]) == 3 and edges == {
        "::a(int)#return.then": "::b(int)", "::b(int)#return.then": "::a(int)",
        "::main()#return": "::a(int)"}, cycle)

    # A failed lookup cannot turn the previous graph into a fresh positive.
    source = check.work / "edit.cpp"
    source.write_text("int main() {return missing_candidate(42);}")
    diag = check.work / "missing.diag.json"
    obj = check.work / "cycle.o"
    facts = check.work / "cycle.typed.json"
    previous = (obj.read_bytes(), facts.read_bytes())
    check.run("missing", [*check.base, f"--typed-facts={facts}", f"--diagnostic-facts={diag}",
                          "-c", source, "-o", obj], expected=1)
    failure = json.loads(diag.read_text())
    require(not failure["accepted"] and failure["complete"] and failure["diagnostics"] and
            failure["diagnostics"][0]["stage"] == "semantic" and
            "undeclared" in failure["diagnostics"][0]["message"] and
            previous == (obj.read_bytes(), facts.read_bytes()), failure)
    print("missing semantic refusal preserved typed report and object")


def check_calls(edit):
    # Compare the source operand types before conversion to the two formal
    # parameter types, even when the overload and call path are unchanged.
    declaration = "int weigh(int x,long y){return 3*x+y;} "
    xy = edit("xy", declaration + "int main(){return weigh(10,12L);}", run=42)
    yx = edit("yx", declaration + "int main(){return weigh(12L,10);}", run=46)
    left = keyed(xy["calls"])["::main()#return"]
    right = keyed(yx["calls"])["::main()#return"]
    require(left["argumentTypes"] == ["int", "long int"] and
            right["argumentTypes"] == ["long int", "int"] and
            left["callee"] == right["callee"] == "::weigh(int,long int)" and
            left["candidates"] == right["candidates"] and
            xy["overloadSets"] == yx["overloadSets"], (left, right))

    # *&f was still resolved to a direct call. A runtime-selected pointer
    # has no such binding. Neither permits a guessed lookup dependency.
    edit("designation", "int f(int n){return n;} int main(){return (*&f)(42);}",
         reason="unsupported-callee-form")
    edit("indirect", """int f(int n){return n;} int g(int n){return n+1;}
int choose(int flag){return (flag?&f:&g)(42);} int main(){return choose(1);}
""", reason="indirect-call", run=42)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    edit = snapshots(check)
    original = edit("original", BASE, run=41)
    body = edit("body", BASE.replace("+ 1", "+ 2"), run=42)
    adjust, apply = "::ledger::adjust(int)", "::ledger::apply(int)"
    direct = apply + "#return"
    before, after = keyed(original["definitions"]), keyed(body["definitions"])
    require(set(before) == {adjust, apply, "::main()"} == set(after), before)
    require(before[adjust]["implementationSha256"] != after[adjust]["implementationSha256"] and
            before[adjust]["interfaceSha256"] == after[adjust]["interfaceSha256"] and
            all(before[k] == after[k] for k in before if k != adjust) and
            original["calls"] == body["calls"] and original["overloadSets"] == body["overloadSets"], body)

    moved = edit("moved", "\n// The line, spacing, parameter spelling and radix all change.\n" +
                 BASE.replace("value", "amount").replace("amount + 1", "(amount + 0x1)"))
    require(semantic(original) == semantic(moved), moved)
    added = edit("inserted", "int unrelated() { return 7; }\n" + BASE)
    require(keyed(added["definitions"])[adjust]["entityId"] != before[adjust]["entityId"] and
            all(d in semantic(added)["definitions"] for d in semantic(original)["definitions"]) and
            added["calls"] == original["calls"], added)

    ret = edit("return-type", BASE.replace("int adjust", "long adjust"))
    result = keyed(ret["definitions"])[adjust]
    require(result["interfaceSha256"] != before[adjust]["interfaceSha256"], result)
    exception = edit("noexcept", BASE.replace("adjust(int value)", "adjust(int value) noexcept"))
    require(keyed(exception["definitions"])[adjust]["interfaceSha256"] !=
            before[adjust]["interfaceSha256"], exception)

    widened = BASE.replace("adjust(int value)", "adjust(long value)")
    signature = edit("signature", widened, run=41)
    wide = "::ledger::adjust(long int)"
    edge = keyed(signature["calls"])[direct]
    require(adjust not in keyed(signature["definitions"]) and edge["callee"] == wide and
            edge["argumentTypes"] == ["int"] and edge["candidates"] == [wide], edge)
    overload = "int adjust(int x) { return x + 2; }\n"
    resolved = edit("overload", widened.replace("int apply", overload + "int apply"), run=42)
    winner = keyed(resolved["calls"])[direct]
    require(winner["callee"] == adjust and winner["argumentTypes"] == ["int"] and
            winner["candidates"] == [adjust, wide] and
            keyed(resolved["overloadSets"], "name")["adjust"]["sha256"] !=
            keyed(signature["overloadSets"], "name")["adjust"]["sha256"], winner)
    later = edit("declared-later", widened.replace("\n}", "\n" + overload + "}"), run=41)
    require(later["overloadSets"] == resolved["overloadSets"] and
            keyed(later["calls"])[direct] == edge, later)
    separate = edit("other-namespace", "namespace outside { int adjust(int a){return a;} }\n" + BASE)
    require(keyed(separate["calls"])[direct] == keyed(original["calls"])[direct] and
            keyed(separate["overloadSets"], "name")["adjust"]["members"] ==
            [adjust, "::outside::adjust(int)"], separate)
    nested = edit("nested", """int f(int v) {return v + 1;}
int sum(int a, int b) {return a+b;}
int main() {return sum(f(10),f(30));}
""", run=42)
    keys = keyed(nested["calls"])
    require(set(keys) == {"::main()#return", "::main()#return.arg0", "::main()#return.arg1"} and
            keys["::main()#return"]["argumentTypes"] == ["int", "int"] and
            keys["::main()#return.arg0"]["callee"] == keys["::main()#return.arg1"]["callee"] == "::f(int)", keys)

    edit("unknown-body", BASE.replace("return value + 1;", "int n=value; return n+1;"),
         reason="unsupported-body", run=41)
    edit("reachable", BASE.replace("int adjust", "constexpr int adjust"), reason="reachable-body")
    edit("default", "int f(int n=42){ return n; } int main(){ return f(); }",
         reason="default-argument")
    edit("template", "template<class T> T id(T t){return t;} int main(){return id(42);}",
         reason="template-or-constraint")
    edit("budget", "".join(f"int f{i}(){{return {i};}}\n" for i in range(257)),
         reason="observation-budget")
    check_bindings(check, edit)
    check_calls(edit)


if __name__ == "__main__":
    main()
