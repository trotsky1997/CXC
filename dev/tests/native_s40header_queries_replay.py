#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Cross-check the two archived query runs without invoking a compiler or accepting a cache entry."""

import argparse
import hashlib
import json
import struct
from pathlib import Path, PurePosixPath

from native_s40_check import require
from native_s40header_queries_cli import CLIENT, PROVIDER, evidence, report


def digest(data):
    return hashlib.sha256(data).hexdigest()


def bmi_image(data, interfaces):
    # Independently reproduce the existing CXOBMI01 payload from observed units
    # and ordinary module receipts. The query file is not part of this encoding.
    def word(n):
        return struct.pack("<I", n)

    def field(s):
        raw = s.encode("utf-8")
        return word(len(raw)) + raw

    buf = bytearray(b"CXOBMI01")
    buf += word(1) + word(data["cxxEdition"]) + word(data["exceptions"]) + word(len(interfaces))
    for unit, interface in zip(data["units"], interfaces, strict=False):
        require(unit["module"] == interface["module"] and unit["source"] == interface["source"], unit)
        buf += field(unit["module"]) + field(unit["source"]) + field(unit["tokenDigest"])
        buf += word(len(unit["imports"]))
        for edge in unit["imports"]:
            buf += field(edge["module"]) + bytes([edge["reexport"]])
        buf += word(len(interface["exports"]))
        for entry in interface["exports"]:
            for key in ("name", "kind", "type", "file"):
                buf += field(entry[key])
            buf += word(entry["line"]) + word(entry["column"])
    return bytes(buf) + hashlib.sha256(buf).digest()


def verify(work):
    def raw(name):
        path = work / name
        require(not path.is_symlink() and path.is_file() and path.stat().st_size <= 32 << 20, path)
        return path.read_bytes()

    def load(name):
        return json.loads(raw(name + ".json"))

    base = PurePosixPath(load("use41.deps")["source"]).parent
    require(
        base.is_absolute()
        and raw("use.cpp") == CLIENT.encode()
        and raw("sample.cppm") == PROVIDER.replace("VALUE", "42").encode(),
        "wrong final sources",
    )

    def action(stem, source, dependencies, *, query):
        call = load(stem)
        argv = call["argv"]
        obj = stem + ".o"
        require(
            call["rc"] == 0
            and "--module-ordinary" in argv
            and argv[-4:] == ["-c", str(base / source), "-o", str(base / obj)],
            stem,
        )
        require(
            [s for s in argv if s.startswith("--module-query-facts=")]
            == ([f"--module-query-facts={base}/{stem}.query.json"] if query else []),
            stem,
        )
        deps = load(stem + ".deps")
        diag = load(stem + ".diag")
        receipt = load(stem + (".imports" if stem.startswith("use") else ".module"))
        require(
            receipt["schema"] == "cxc.native-ordinary-module.v1"
            and receipt["validatedBmi"] is True
            and deps["complete"] is True
            and diag["complete"] is True
            and diag["diagnosticCount"] == 0,
            stem,
        )
        for artifact in (deps, diag, receipt):
            require(artifact["accepted"] is True and artifact["source"] == str(base / source), stem)
        for artifact in (deps, receipt):
            require(artifact["object"] == str(base / obj) and artifact["objectBytes"] == len(raw(obj)), stem)
        expected = {str(base / name): (len(blob), digest(blob)) for name, blob in dependencies.items()}
        require(
            len(deps["inputs"]) == len(expected)
            and {r["path"]: (r["bytes"], r["sha256"]) for r in deps["inputs"]} == expected,
            stem,
        )
        return receipt

    rows = []
    for n in (41, 42):
        stem, middle, use, linked = (f"{key}{n}" for key in ("sample", "facade", "use", "linked"))
        # The fixture changes the same path in place. Reconstruct the earlier
        # bytes from the test's literal, then check all three input receipts.
        source = PROVIDER.replace("VALUE", str(n)).encode()
        direct = action(stem, "sample.cppm", {"sample.cppm": source}, query=True)
        facade = action(
            middle,
            "facade.cppm",
            {"sample.cppm": source, "facade.cppm": raw("facade.cppm"), stem + ".bmi": raw(stem + ".bmi")},
            query=False,
        )
        action(
            use,
            "use.cpp",
            {
                "sample.cppm": source,
                "facade.cppm": raw("facade.cppm"),
                "use.cpp": raw("use.cpp"),
                middle + ".bmi": raw(middle + ".bmi"),
            },
            query=True,
        )
        before = report(work / (stem + ".query.json"), ["sample"])
        data = report(work / (use + ".query.json"), ["sample", "facade", ""])
        require(before["units"][0] == data["units"][0] and before["exceptions"] == data["exceptions"], stem)
        require(
            raw(stem + ".bmi") == bmi_image(before, [direct])
            and raw(middle + ".bmi") == bmi_image(data, [direct, facade]),
            "ordinary BMI differs from query and exports",
        )
        evidence(data, base / "sample.cppm", base / "use.cpp", n)
        compile_link = load(linked + "-link")
        proof, run = load(linked + ".proof")["proof"], load(linked + "-run")
        image = raw(linked + ".app")
        require(
            compile_link["rc"] == 0
            and compile_link["argv"][-5:]
            == [str(base / (k + ".o")) for k in (stem, middle, use)] + ["-o", str(base / (linked + ".app"))],
            linked,
        )
        require(
            proof["linker"] == "cxclinker"
            and proof["target"] == "linux-x86_64"
            and all(proof[key] is True for key in ("accepted", "validatedInputs", "validatedImage"))
            and proof["executableBytes"] == len(image)
            and run["rc"] == n
            and run["argv"][-1] == str(base / (linked + ".app"))
            and run["stdout"] == "",
            linked,
        )
        rows.append(
            {
                "exit": n,
                "lookups": len(data["lookups"]),
                "misses": sum(not q["found"] for q in data["lookups"]),
                "calls": len(data["calls"]),
                "input": digest(source),
                "query": digest(raw(use + ".query.json")),
                "tokenDigest": data["units"][0]["tokenDigest"],
                "image": digest(image),
                **{
                    role + suffix: digest(raw(label + ext))
                    for role, label in (("sample", stem), ("facade", middle), ("client", use))
                    for suffix, ext in (("Object", ".o"), ("Interface", ".bmi"))
                    if role != "client" or suffix == "Object"
                },
            }
        )
    old, new = rows
    for role in ("sample", "facade"):
        require(
            old[role + "Object"] == new[role + "Object"] and old[role + "Interface"] != new[role + "Interface"],
            role,
        )
        require(load(role + "41.module")["exports"] == load(role + "42.module")["exports"], role)
    require(all(old[k] != new[k] for k in ("clientObject", "input", "tokenDigest", "image")), rows)
    action("plain", "sample.cppm", {"sample.cppm": PROVIDER.replace("VALUE", "41").encode()}, query=False)
    require(raw("plain.bmi") == raw("sample41.bmi") and raw("plain.o") == raw("sample41.o"), "disabled differs")
    many = report(work / "many.query.json", ["many"], truncated=True)
    require(many["work"]["lookupLimit"] and many["work"]["lookups"] > len(many["lookups"]) == 16384, "wrong limit")
    refusals = {
        "stale": "source differs from its typed interface",
        "strong": "strong definition",
        "alias-provider": "aliases a source",
        "alias-bmi": "aliases an imported BMI",
        "ordinary-only": "requires a single --module-ordinary",
        "twice": "one explicit output file",
    }
    for label, reason in refusals.items():
        record = load(label)
        require(record["rc"] == 1 and reason in record["stderr"] and not (work / (label + ".o")).exists(), label)
    for name in ("unexpected.query.json", "strong.bmi", "strong.module.json", "stale.imports.json"):
        require(not (work / name).exists(), name)
    return {
        "schema": "cxc.ordinary-query-regression.v1",
        "reusable": False,
        "runs": rows,
        "refusals": list(refusals),
        "limit": {"requested": many["work"]["lookups"], "retained": len(many["lookups"])},
    }


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--directory", type=Path, required=True)
    args = parser.parse_args()
    print(json.dumps(verify(args.directory), indent=2))
