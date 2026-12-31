#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Ordinary module queries, overloads and hidden constant dependencies on real Linux x64 actions."""

import argparse
import hashlib
import json
import re

from native_s40_check import NativeCheck, require

PROVIDER = """export module sample;
extern "C++" { namespace api { constexpr int hidden() { return VALUE; } } }
export extern "C++" { namespace api {
    constexpr int answer() { return hidden(); }
    constexpr int pick(int x, int y=3) { return x+y; }
    constexpr int pick(unsigned x, int y=4) { return x+y; }
} }
"""
CLIENT = """import facade;
constexpr int folded = api::answer();
constexpr int one = api::pick(5);
constexpr int two = api::pick(6u,1);
namespace local { struct Mark {}; constexpr int via_adl(Mark){return 5;} }
constexpr int five = via_adl(local::Mark{});
int main() { return folded + one + two + five - 20; }
"""


def report(path, modules, *, truncated=False):
    data = json.loads(path.read_bytes())
    require(
        data["schema"] == "cxc.native-ordinary-queries.v1"
        and data["target"] == "linux-x64"
        and data["cxxEdition"] == 29
        and type(data["exceptions"]) is bool,
        path,
    )
    require(data["complete"] is False and data["reusable"] is False and data["truncated"] is truncated, path)
    require([u["module"] for u in data["units"]] == modules, data["units"])
    for i, unit in enumerate(data["units"], 1):
        require(unit["unit"] == i and re.fullmatch("[0-9a-f]{64}", unit["tokenDigest"]), unit)
    rows = data["entities"]
    ids = {r["id"] for r in rows}
    require(ids == set(range(1, len(rows) + 1)), path)
    known = ids | {None}
    for q in data["lookups"]:
        require(q["binding"] in known and set(q["functions"]) <= known, q)
        require(q["found"] or (q["binding"] is None and not q["functions"]), q)
    for q in data["calls"]:
        require(q["root"] in known and q["selected"] in known, q)
    require(truncated or data["work"]["lookups"] == len(data["lookups"]), path)
    return data


def evidence(data, source, client, expected):
    units = data["units"]
    require(
        units[1]["imports"] == [{"module": "sample", "reexport": True}]
        and units[2]["imports"] == [{"module": "facade", "reexport": False}],
        units,
    )
    entities = {e["id"]: e for e in data["entities"]}

    def call(owner, name):
        matches = [
            e
            for e in data["calls"]
            if entities.get(e["root"], {}).get("name") == owner
            and entities.get(e["selected"], {}).get("name") == name
        ]
        require(len(matches) == 1, (owner, name, data["calls"]))
        return matches[0]

    hidden, public = call("answer", "hidden"), call("folded", "answer")
    require(hidden["site"]["file"] == str(source) and public["site"]["file"] == str(client), (hidden, public))
    require(hidden["root"] == public["selected"] and entities[public["selected"]]["exportedBy"] == [1, 2], public)
    private = entities[hidden["selected"]]
    require(private["firstUnit"] == 1 and private["exportedBy"] == [] and private["constexpr"], private)
    proof = {"stable": True, "type": "int", "bits": str(expected)}
    require(hidden["constant"] == public["constant"] == proof, (hidden, public))
    require(entities[public["root"]]["constant"] == {"type": "int", "bits": str(expected)}, public)
    one, two = call("one", "pick"), call("two", "pick")
    require(one["arguments"] == 1 and one["constant"]["bits"] == "8" and len(one["defaults"]) == 1, one)
    omitted = one["defaults"][0]
    require(
        omitted["parameter"] == 1 and omitted["integerBits"] == "3" and omitted["site"]["file"] == str(source),
        omitted,
    )
    require(two["arguments"] == 2 and two["constant"]["bits"] == "7" and two["defaults"] == [], two)
    selected = {one["selected"], two["selected"]}
    found = [q for q in data["lookups"] if q["qualified"] and q["name"] == "pick" and q["unit"] == 3]
    require(len(selected) == 2 and len(found) >= 2 and all(set(q["functions"]) == selected for q in found), found)
    require(len({entities[k]["exportedType"] for k in selected}) == 2, selected)
    # A genuine ordinary lookup miss can precede a successful ADL call.
    require(
        any(
            q["name"] == "via_adl" and not q["qualified"] and not q["found"] and q["unit"] == 3
            for q in data["lookups"]
        ),
        "ordinary miss not recorded",
    )
    require(call("five", "via_adl")["selected"] is not None, "lost ADL selection")


def provider_flags(work, name, stem):
    return [
        "--module-ordinary",
        f"--module-provider={name}",
        f"--module-bmi={work}/{stem}.bmi",
        f"--module-facts={work}/{stem}.module.json",
    ]


def refusal(check, name, source, options, reason):
    work = check.work
    target = work / (name + ".o")
    result = check.run(name, [*check.base, *options, "-c", source, "-o", target], expected=1)
    require(reason in result.stderr and not target.exists(), (name, result.stderr))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True)
    parser.add_argument("--directory", required=True)
    parser.add_argument("--runner")
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    work = check.work
    provider, middle, client = work / "sample.cppm", work / "facade.cppm", work / "use.cpp"
    middle.write_text("export module facade;\nexport import sample;\n")
    client.write_text(CLIENT)
    states = []
    for value in (41, 42):
        sample, facade, use = (key + str(value) for key in ("sample", "facade", "use"))
        provider.write_text(PROVIDER.replace("VALUE", str(value)))
        if states:
            old = work / "use41.query.json"
            prior = old.read_bytes()
            refusal(
                check,
                "stale",
                client,
                [
                    "--module-ordinary",
                    f"--module-import=facade={work}/facade41.bmi",
                    f"--module-import-facts={work}/stale.imports.json",
                    f"--module-query-facts={old}",
                ],
                b"source differs from its typed interface",
            )
            require(
                old.read_bytes() == prior and not (work / "stale.imports.json").exists(), "stale query admitted"
            )
        query = work / (sample + ".query.json")
        bmi = work / (sample + ".bmi")
        pobj = check.compile_source(
            provider, sample, flags=[*provider_flags(work, "sample", sample), f"--module-query-facts={query}"]
        )
        direct = report(query, ["sample"])
        raw = bmi.read_bytes()
        require(raw.startswith(b"CXOBMI01") and hashlib.sha256(raw[:-32]).digest() == raw[-32:], "bad BMI")
        if not states:
            plain = check.compile_source(provider, "plain", flags=provider_flags(work, "sample", "plain"))
            require(
                plain.read_bytes() == pobj.read_bytes() and (work / "plain.bmi").read_bytes() == raw,
                "observation changed the object or the interface",
            )
        mobj = check.compile_source(
            middle,
            facade,
            flags=[*provider_flags(work, "facade", facade), f"--module-import=sample={bmi}"],
            external_inputs=[provider, bmi],
        )
        report_path = work / (use + ".query.json")
        facade_bmi = work / (facade + ".bmi")
        imports = [
            "--module-ordinary",
            f"--module-import=facade={facade_bmi}",
            f"--module-import-facts={work}/{use}.imports.json",
        ]
        obj = check.compile_source(
            client,
            use,
            flags=[*imports, f"--module-query-facts={report_path}"],
            external_inputs=[provider, middle, facade_bmi],
        )
        data = report(report_path, ["sample", "facade", ""])
        require(direct["units"][0] == data["units"][0], "inconsistent provider and importer replay")
        evidence(data, provider, client, value)
        check.link_and_run("linked" + str(value), [pobj, mobj, obj], expected=value)
        exports = json.loads((work / (sample + ".module.json")).read_bytes())["exports"]
        states.append((exports, pobj.read_bytes(), data["units"][0]["tokenDigest"], raw, obj.read_bytes()))
    was, now = states
    require(was[:2] == now[:2] and all(a != b for a, b in zip(was[2:], now[2:])), "hidden dependency missed")
    refusals(check, provider, client, imports, facade_bmi)
    limits(check)


def refusals(check, provider, client, imports, facade_bmi):
    work = check.work
    extra = work / "unexpected.query.json"
    request = f"--module-query-facts={extra}"
    refusal(check, "ordinary-only", client, [request], b"requires a single --module-ordinary")
    refusal(check, "twice", client, [*imports, request, request], b"one explicit output file")
    for key, victim, reason in (
        ("bmi", facade_bmi, b"aliases an imported BMI"),
        ("provider", provider, b"aliases"),
    ):
        original = victim.read_bytes()
        refusal(check, "alias-" + key, client, [*imports, f"--module-query-facts={victim}"], reason)
        require(original == victim.read_bytes(), f"overwrote {victim}")
    strong = work / "strong.cppm"
    strong.write_text('export module strong; export extern "C++" { int real() { return 42; } }\n')
    refusal(check, "strong", strong, [*provider_flags(work, "strong", "strong"), request], b"strong definition")
    require(
        not extra.exists() and not (work / "strong.bmi").exists() and not (work / "strong.module.json").exists(),
        "failed action published a partial set",
    )


def limits(check):
    work = check.work
    source = work / "many.cppm"
    query = work / "many.query.json"
    # Repeated lookups of a single parameter keep the expression depth bounded.
    source.write_text(
        'export module many;\nexport extern "C++" { inline int f(int x) {\n'
        + "if (x) return x;\n" * 8300
        + "return x; } }\n"
    )
    check.compile_source(
        source, "many", flags=[*provider_flags(work, "many", "many"), f"--module-query-facts={query}"]
    )
    data = report(query, ["many"], truncated=True)
    require(data["work"]["lookupLimit"] and data["work"]["lookups"] > len(data["lookups"]) == 16384, data["work"])


if __name__ == "__main__":
    main()
