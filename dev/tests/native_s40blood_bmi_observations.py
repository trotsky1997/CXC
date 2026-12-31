#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Replay the single-provider CX module-edit archive offline. Never grant reuse."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct

PROVIDER, MAIN, OTHER = UNITS = ("sample.cppm", "main.cpp", "utility.cpp")
N2_LOOKAHEAD = "9364dfc71d21e82a9f8ef6e084a53808f0af3d8d5a34b1a3c76e3563ff61b7d3"
SOURCE = b'''export module sample;
extern "C++" { namespace api { constexpr int hidden() { return VALUE; } } }
export extern "C++" { namespace api { constexpr int answer() { return hidden(); } } }
'''
STEPS = {
    "base": (41, 11, UNITS), "warm": (41, 11, ()), "unrelated": (41, 12, (OTHER,)),
    "private": (42, 12, (PROVIDER, MAIN)), "broken": (None, 12, (PROVIDER,)),
    "recovered": (42, 12, ()), "clean-unrelated": (41, 12, UNITS),
    "clean-private": (42, 12, UNITS), "clean-broken": (None, 12, (PROVIDER,)),
}


def check(condition, context):
    if not condition:
        raise ValueError(context)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def read(path):
    check(path.is_file() and path.resolve() == path, f"not a physical archive member: {path}")
    return path.read_bytes()


def document(path):
    return json.loads(read(path))


def word(number):
    return struct.pack("<I", number)


def field(text):
    data = text.encode()
    return word(len(data)) + data


def signature(source, path, legacy):
    # ordinary_module_graph.inc, restricted to this exact one-file token stream.
    # No includes, macros, comments, splices or pragmas. Offsets are byte offsets.
    check(source in (SOURCE.replace(b"VALUE", b"41"), SOURCE.replace(b"VALUE", b"42")), "unknown source")
    image = field(sha(source)) + field(path)
    tokens, locations, rows = b"", b"", []
    for m in re.finditer(rb'"C\+\+"|[a-z]+|[0-9]+|[();{}]', source):
        spelling = m[0].decode()
        kind = 2 if spelling.isdigit() or spelling == '"C++"' else int(
            spelling in ("module", "sample", "api", "hidden", "answer"))
        flags = 128 if spelling == '"C++"' else 0
        # The archived N2 cursor reported the following left brace on both
        # string literals. Never try alternate positions until a digest matches.
        offset = source.index(b"{", m.end()) if legacy and flags else m.start()
        locations += word(offset) + word(len(tokens))
        tokens += bytes([kind, flags]) + field(spelling)
        rows.append(f"{offset} {kind} {flags} {len(spelling)} {spelling}")
    check(len(rows) == 43, "unexpected sample token count")
    digest = sha(image + locations + field(path) + field(sha(tokens)))
    return {"tokenSha256": sha(tokens), "locationMapSha256": sha(locations),
            "unitDigest": digest, "sourceSha256": sha(source)}, rows


def verify_image(image, source, digest):
    # Re-encode every byte, including the physical export location. For this
    # fixture there is exactly one unit with zero imports and one export.
    record = {"name": "api::answer", "kind": "function", "type": "function of () returning int",
              "file": source, "line": 3, "column": 39}
    encoded = b"".join(field(record[key]) for key in ("name", "kind", "type", "file"))
    encoded += word(record["line"]) + word(record["column"])
    body = b"CXOBMI01" + word(1) + word(29) + word(1) + word(1)
    body += field("sample") + field(source) + field(digest) + word(0) + word(1) + encoded
    check(image == body + hashlib.sha256(body).digest(), "CXOBMI01 body or checksum mismatch")
    return [record], sha(encoded)


def trace(step, task, command, root, expected):
    event = document(step / (task + ".json"))
    check(event["argv"] == command and event["cwd"] == str(root) and not event["timedOut"] and
          event["exitCode"] == event["tracedExitCode"] == expected and not event["unexpectedProcesses"],
          f"{task} event mismatch")
    for suffix in ("trace", "stderr", "stdout"):
        raw = read(step / f"{task}.{suffix}")
        check(sha(raw) == event[suffix + "Sha256"], f"{task}.{suffix} changed")
    log = read(step / (task + ".trace")).decode()
    start = re.match(r'(\d+)\s+execve\(("[^"]+"), (\[.*?\]), .* = 0\n', log)
    check(start and json.loads(start[2]) == command[0] and json.loads(start[3]) == command and
          re.search(rf"^{start[1]}\s+\+\+\+ exited with {expected} \+\+\+$", log, re.M),
          f"{task} invocation or exit mismatch")
    return event, log


def snapshot(folder):
    data = document(folder / "snapshot")
    check(data["receipts"] == {f.name: sha(read(f)) for f in folder.glob("*.json")}, "receipt drift")
    return data


def module_roles(units, reports, exports, image, calls, impact):
    # Scan -> staged compile -> published BMI -> importer's dependency facts.
    provider, importer = reports
    staged = provider["bmi"]
    check(provider["kind"] == "provider" and provider["module"] == "sample" and not provider["imports"]
          and provider["exports"] == exports and provider["exportedNames"] == 1
          and provider["bmiBytes"] == len(image) and staged == str(Path(provider["object"]).with_suffix(".bmi")),
          "provider facts")
    edge = {"name": "sample", "reexport": False, "bmi": staged, "bmiBytes": len(image), "exportedNames": 1}
    check(importer["kind"] == "importer" and importer["module"] == importer["bmi"] == ""
          and importer["exports"] == [] and importer["imports"] == [edge], "importer facts")
    logical = {"logical-name": "sample"}
    for i, unit in enumerate(units[:2]):
        rule, = unit["moduleScan"]["rules"]
        check(rule.get("provides", []) == ([] if i else [dict(logical, **{"is-interface": True})]) and
              rule.get("requires", []) == ([logical] if i else []) and
              rule["x-cxc-imports"] == ([dict(logical, reexport=False)] if i else []), "P1689 topology")
        if unit["state"] == "compiled":
            argv = calls[i]
            expected = (["--module-import=sample=" + staged] if i else
                        ["--module-provider=sample", "--module-bmi=" + staged])
            check("--module-ordinary" in argv and
                  [a for a in argv if a.startswith(("--module-provider=", "--module-bmi=",
                                                     "--module-import="))] == expected, "compile binding")
            row = impact["checkPlan"][i]
            check(row["scope"] == "translation-unit" and row["reason"] == "separate-frontend-or-module",
                  "module scope")
            if i:
                check(row["moduleInputs"] == [{"name": "sample", "reexport": False, "sha256": sha(image)}],
                      "impact input")
            else:
                check(row["providedModule"] == "sample", "impact provider")


def observe(step, root, settings, recorded, token_trace):
    value, other, compiled = STEPS[step.name]
    private = str(value).encode() if value else b"missing()"
    source = SOURCE.replace(b"VALUE", private)
    check(read(step / PROVIDER) == source and
          read(step / MAIN) == b"import sample;\nint main() { return api::answer(); }\n" and
          read(step / OTHER) == f"int independent() {{ return {other}; }}\n".encode(), "source drift")
    build, log = trace(step, "build", settings["command"], root, 0 if value else 1)
    calls = [json.loads(line[1]) for line in re.finditer(
        r'^\d+\s+execve\("[^"]+", (\[.*?\]), .* = 0$', log, re.M)]
    cc = [a for a in calls if a[0] == settings["cxc"] and "-c" in a]
    scans = [a for a in calls if a[0] == settings["cxc"] and "-fdeps-format=cxc-p1689r5" in a]
    links = [a for a in calls if a[0] == settings["cxc"] and "--link-facts" in a]
    check([a[a.index("-c")+1] for a in cc] == [str(root / n) for n in compiled] and
          len(cc) == build["nativeCompiles"] and list(compiled) == recorded["compiled"] and
          len(scans) == recorded["scans"] == (2 if PROVIDER in compiled else 0) and
          len(links) == build["nativeLinks"] == recorded["links"] == int(bool(value and compiled)),
          "observed work mismatch")
    doc = document(step / "build.stdout")
    if not value:
        diag, = doc["diagnosticFacts"]["diagnostics"]
        where = diag["location"]
        before = snapshot(step / "before")
        check(doc["status"] == "failed" and not doc.get("outputs") and not (step / "run.json").exists()
              and where["file"] == str(root / PROVIDER) and (where["line"], where["column"]) == (2, 64)
              and diag["stage"] == "semantic" and diag["severity"] == "error" and diag == recorded["diagnostic"]
              and diag["message"] == "undeclared function name" and before == snapshot(step / "after")
              and bool(before["generations"]) == (step.name == "broken"), "failure or rollback drift")
        return {"diagnostic": diag, "snapshotsEqual": True}

    def artifact(path):
        generation, leaf = Path(path).relative_to(root / ".cx/native-dag").parts
        check(re.fullmatch("[0-9a-f]{24}", generation) and leaf != "..", "invalid generation")
        return read(step.parent / "project/.cx/native-dag" / generation / leaf)

    impact = doc["impact"]
    check(doc["compiler"]["driverSha256"] == settings["cxcSha256"] and doc["nativePackageMode"] == "ordinary-native"
          and doc["status"] == ("linked" if links else "reused") and impact == recorded["impact"]
          and impact["compiledUnits"] == ["tu/module-edit/" + n for n in compiled], "compiler or impact drift")
    provider = str(root / PROVIDER)
    parts, rows = signature(source, provider, settings["cxcSha256"] == N2_LOOKAHEAD)
    if step.name in ("base", "private"):
        index = 2 if step.name == "base" else 3
        token_trace.extend(f"{index} {row}\n" for row in rows)
    units = doc["units"]
    check(len(units) == 3, "expected exactly three translation units")
    image = artifact(units[0]["bmi"])
    exports, export_hash = verify_image(image, provider, parts["unitDigest"])
    reports, objects = [], {}
    for i, (name, unit) in enumerate(zip(UNITS, units)):
        obj = artifact(unit["object"])
        published = Path(unit["object"])
        staged = published.parent.with_name(".pending-" + published.parent.name) / published.name
        check(unit["source"] == str(root / name) and unit["stagedObject"] == str(staged)
              and unit["state"] == ("compiled" if name in compiled else "reused")
              and published.name == f"package-0-{i}.o" and len(obj) == unit["objectBytes"]
              and obj.startswith(b"\x7fELF\x02\x01") and sha(obj) == unit["objectSha256"], "object drift")
        objects[name] = sha(obj)
        if name in compiled:
            argv = cc[compiled.index(name)]
            check(argv[argv.index("-o") + 1] == str(staged), "compile output drift")
        deps = artifact(unit["dependencyReport"])
        check(sha(deps) == unit["dependencySha256"], "dependency report changed")
        dep = json.loads(deps)
        expected = {unit["source"]: read(step / name)}
        if name == MAIN:
            expected.update({provider: source, reports[0]["bmi"]: image})
        check(dep["accepted"] and dep["complete"] and dep["source"] == unit["source"]
              and dep["object"] == str(staged) and len(dep["inputs"]) == len(expected)
              and {v["path"]: (v["bytes"], v["sha256"]) for v in dep["inputs"]} ==
              {k: (len(v), sha(v)) for k, v in expected.items()}, "source or imported BMI mismatch")
        if name != OTHER:
            report = json.loads(artifact(unit["moduleReport"]))
            check(report["schema"] == "cxc.native-ordinary-module.v1" and report["accepted"] is True and
                  report["validatedBmi"] is True and report["source"] == unit["source"] and
                  report["target"] == "linux-x64" and report["cxxEdition"] == 29 and
                  report["object"] == str(staged) and report["objectBytes"] == len(obj), "module report drift")
            reports.append(report)
    check(Path(units[0]["bmi"]) == Path(units[0]["object"]).with_suffix(".bmi"), "BMI publication path")
    module_roles(units, reports, exports, image, cc, impact)
    app = doc["outputs"]["module-edit"]
    if links:
        link, = links
        check([a for a in link if a.endswith(".o")] ==
              [u["stagedObject" if u["state"] == "compiled" else "object"] for u in units] and
              link[link.index("-o")+1] == str(Path(app).parent.with_name(
                  ".pending-" + Path(app).parent.name) / "module-edit.pending"), "link operands")
    trace(step, "run", [app], root, value)
    product = artifact(app)
    check(product.startswith(b"\x7fELF\x02\x01") and sha(product) == recorded["output"] and
          objects == recorded["objects"] and exports == recorded["exports"] and sha(image) == recorded["bmi"]
          and value == recorded["exit"], "recorded summary mismatch")
    return {**parts, "bmiSha256": sha(image), "exportRecordSha256": export_hash, "exports": exports,
            "nonExportedLineSha256": sha(source.splitlines()[1]), "exportedLineSha256": sha(source.splitlines()[2]),
            "providerObject": objects[PROVIDER], "importerObject": objects[MAIN], "utilityObject": objects[OTHER],
            "executable": sha(product), "exit": value}


def fixed_providers(folder, archive, provider, results):
    # Optional, independent C0 provider captures. No new importer was run.
    folder = folder.resolve()
    meta = document(folder / "comparison.json")
    check(meta["bootstrap"] == N2_LOOKAHEAD and meta["candidate"] != N2_LOOKAHEAD,
          "unexpected comparison drivers")
    captured, rows = {}, []
    for i, label in enumerate(("base", "private"), 2):
        step = folder / label
        old = results[label]
        source = read(step / PROVIDER)
        check(source == read(archive / label / PROVIDER), "changed provider input")
        parts, tokens = signature(source, provider, False)
        rows.extend(f"{i} {token}\n" for token in tokens)
        image, obj = read(step / "provider.bmi"), read(step / "provider.o")
        exports, _ = verify_image(image, provider, parts["unitDigest"])
        info = document(step / "provider.module.json")
        check(info["accepted"] and info["validatedBmi"] and info["kind"] == "provider"
              and info["module"] == "sample" and info["source"] == provider
              and info["bmiBytes"] == len(image) and info["objectBytes"] == len(obj)
              and info["exports"] == exports == old["exports"] and sha(obj) == old["providerObject"]
              and parts["tokenSha256"] == old["tokenSha256"]
              and parts["locationMapSha256"] != old["locationMapSha256"] and sha(image) != old["bmiSha256"],
              "coordinate-only provider comparison")
        captured[label] = dict(parts, bmiSha256=sha(image), providerObject=sha(obj))
    raw = document(folder / "tokens-run.json")
    check(raw["rc"] == 0 and raw["stdout"] == "".join(rows) and raw["argv"][-3:] ==
          [provider, "base/sample.cppm", "private/sample.cppm"], "corrected ParseToken mismatch")
    return {"driverSha256": meta["candidate"], "providers": captured, "capturedTokensChecked": 86}


def replay(archive, capture=None, fixed=None):
    archive = archive.resolve()
    settings = document(archive / "settings.json")
    summary = document(archive / "module-edit.json")
    root = Path(document(archive / "base/build.json")["cwd"])
    check(root.is_absolute() and ".." not in root.parts and root.name == "project" and
          summary["schema"] == "cx.s40blood-module-edit.v1" and summary["accepted"] is True
          and settings["impact"] is True and "--impact" in settings["command"] and
          set(summary["steps"]) == set(STEPS), "expected CX nine-step impact archive")
    results, token_trace = {}, []
    for label in STEPS:
        try:
            results[label] = observe(archive / label, root, settings, summary["steps"][label], token_trace)
        except (ValueError, KeyError, IndexError, OSError, TypeError) as exc:
            raise ValueError(f"{label}: {exc}") from exc
    if capture:
        raw = document(capture.resolve())
        check(raw["rc"] == 0 and raw["argv"][-3:] == [str(root / PROVIDER), "base/sample.cppm",
              "private/sample.cppm"] and raw["stdout"] == "".join(token_trace), "captured ParseToken mismatch")
    for old, new in (("base", "warm"), ("private", "recovered"), ("unrelated", "clean-unrelated"),
                     ("private", "clean-private"), ("broken", "clean-broken")):
        check(results[old] == results[new], f"{new} differs from {old}")
    check(snapshot(archive / "private/after") == snapshot(archive / "broken/before") ==
          snapshot(archive / "recovered/before"), "lost warm generation after failure")

    def delta(left, right, expected):
        changed = sorted(k for k, v in results[left].items() if results[right][k] != v)
        check(set(changed) == set(expected), f"unexpected changes in {right}: {changed}")
        return changed

    result = {"schema": "cxc.s40blood-bmi-observations.v1", "reusable": False,
            "driverSha256": settings["cxcSha256"], "source": str(root / PROVIDER),
            "coordinateMode": "archived-lookahead" if settings["cxcSha256"] == N2_LOOKAHEAD else "source",
            "capturedTokensChecked": 86 if capture else 0,
            "identity": {"name": "sample", "target": "linux-x64", "edition": 29, "exceptions": True},
            "imports": {PROVIDER: [], MAIN: [{"module": "sample", "reexport": False}]},
            "utilityEditChanges": delta("base", "unrelated", ("utilityObject", "executable")),
            "privateEditChanges": delta("unrelated", "private", (
                "sourceSha256", "nonExportedLineSha256", "tokenSha256", "unitDigest", "bmiSha256",
                "importerObject", "executable", "exit")), "steps": results}
    if fixed:
        check(settings["cxcSha256"] == N2_LOOKAHEAD, "comparison requires the archived N2")
        result["correctedProviders"] = fixed_providers(fixed, archive, str(root / PROVIDER), results)
    return result


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--evidence", type=Path, required=True, help="CX module-edit --impact archive")
    cli.add_argument("--token-trace", type=Path, help="optional paired ParseToken capture (run.json)")
    cli.add_argument("--fixed-providers", type=Path, help="optional corrected C0 provider captures")
    args = cli.parse_args()
    try:
        print(json.dumps(replay(args.evidence, args.token_trace, args.fixed_providers), indent=2, sort_keys=True))
    except (ValueError, KeyError, IndexError, OSError, TypeError) as error:
        cli.error(str(error))
