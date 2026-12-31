#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Real ordinary Native header probes, command macros, call bindings and failed edits."""
import argparse
from dataclasses import dataclass
import hashlib
import json
from pathlib import Path
import shutil

from native_s40_check import NativeCheck, ROOT, require


SOURCE = """#include <b1_choice.hpp>
#if __has_include(<b1_presence.hpp>)
#define OFFSET 10
#else
#define OFFSET 0
#endif
#ifndef TOKEN
#define TOKEN HEADER_TOKEN
#endif
#ifndef TARGET
#define TARGET choose
#endif
int choose(int) { return 41; }
int choose(long) { return 42; }
int alternate(int) { return 43; }
int dispatch() { return TARGET(TOKEN) + OFFSET; }
int main() { return dispatch(); }
"""
MOVED = "// Shift physical positions.\n\n" + SOURCE.replace("int dispatch()", "    int dispatch()")
FALLBACK = "#define HEADER_TOKEN 40\n"
SHADOW = "#define HEADER_TOKEN 40L\n"
PROBE = "#error the presence probe must not include this file\n"
EARLY = "early/b1_choice.hpp"
LATE = "late/b1_choice.hpp"
OPTIONAL = "early/b1_presence.hpp"
OUTPUTS = ("product.o", "impact.json", "deps.json")


@dataclass(frozen=True)
class Edit:
    name: str
    result: int | None
    source: str = SOURCE
    early: str | None = None
    late: str | None = FALLBACK
    optional: str | None = None
    macros: tuple = ()
    reverse: bool = False
    edition: int = 29

    def inputs(self):
        return {path: text for path, text in
                (("edit.cpp", self.source), (EARLY, self.early), (LATE, self.late), (OPTIONAL, self.optional))
                if text is not None}


EDITS = (
    Edit("base", 41),
    Edit("same-name", 41, early=FALLBACK),
    Edit("shadow", 42, early=SHADOW),
    Edit("reverse", 41, early=SHADOW, reverse=True),
    Edit("remove", 41),
    Edit("define", 42, macros=("-DTOKEN=40L",)),
    Edit("cancel", 41, macros=("-DTOKEN=40L", "-UTOKEN")),
    Edit("redefine", 42, macros=("-UTOKEN", "-DTOKEN=40L")),
    Edit("callee", 43, macros=("-DTARGET=alternate",)),
    Edit("edition", 41, edition=23),
    Edit("present", 51, optional=PROBE),
    Edit("probe-edit", 51, optional=PROBE + "// ignored\n"),
    Edit("volatile", 41, source=SOURCE + "static_assert(sizeof(__TIME__) == 9);\n"),
    Edit("position", 41, source=MOVED),
    Edit("missing-call", None, source=MOVED, macros=("-DTARGET=missing_candidate",)),
    Edit("missing-header", None, source=MOVED, late=None),
    Edit("repair", 41),
)


def read(path):
    return json.loads(path.read_bytes())


def sha(data):
    return hashlib.sha256(data).hexdigest()


def write(path, value):
    path.write_text(json.dumps(value, ensure_ascii=False, indent=2) + "\n")


def compile_args(root, edit):
    paths = ("late", "early") if edit.reverse else ("early", "late")
    return [*(f"-I{root / name}" for name in paths), *edit.macros,
            f"--dependency-facts={root / 'deps.json'}", f"--impact-facts={root / 'impact.json'}",
            f"--diagnostic-facts={root / 'diag.json'}", "-c", str(root / "edit.cpp"), "-o", str(root / "product.o")]


def record(check):
    root = check.work
    (root / "early").mkdir()
    (root / "late").mkdir()
    # This fixture needs exactly two user search paths, independent of checkout contents.
    check.base.remove(f"-I{ROOT / 'dev/src'}")
    check.base.extend(("-nostdinc", "-nostdinc++"))
    write(root / "driver.json", {"compiler": str(check.compiler), "cwd": str(root),
                                 "sha256": sha(check.compiler.read_bytes())})
    for edit in EDITS:
        snapshot = root / edit.name
        snapshot.mkdir()
        inputs = edit.inputs()
        for relative in (EARLY, LATE, OPTIONAL):
            if relative not in inputs:
                (root / relative).unlink(missing_ok=True)
        identities = []
        for relative, text in inputs.items():
            path = root / relative
            data = text.encode()
            if not path.exists() or path.read_bytes() != data:
                path.write_bytes(data)
            stat = path.stat()
            identities.append({"path": str(path), "device": stat.st_dev, "inode": stat.st_ino,
                               "bytes": stat.st_size, "sha256": sha(path.read_bytes())})
            (snapshot / relative).parent.mkdir(exist_ok=True)
            shutil.copyfile(path, snapshot / relative)
        write(snapshot / "inputs.json", identities)
        check.base[check.base.index(f"-std=c++{check.edition}")] = f"-std=c++{edit.edition}"
        check.edition = edit.edition
        check.run(edit.name + "-compile", [*check.base, *compile_args(root, edit)],
                  expected=int(edit.result is None))
        for name in (*OUTPUTS, "diag.json"):
            shutil.copyfile(root / name, snapshot / name)
        if edit.result is not None:
            check.link_and_run(edit.name, [root / "product.o"], expected=edit.result)
    require(sha(check.compiler.read_bytes()) == read(root / "driver.json")["sha256"], "driver changed")


def verify_search(root, snapshot, edit, files, deps, obj, sysroot):
    # Stop at the first existing candidate. Unsearched paths may themselves exist.
    choice = LATE if edit.reverse or not edit.early else EARLY
    selected = ["edit.cpp", choice]
    expected = [] if edit.early or edit.reverse else [(EARLY, False)]
    expected.append((choice, True))
    if edit.optional:
        selected.append(OPTIONAL)
        expected.append((OPTIONAL, True))
    else:
        paths = [OPTIONAL, "late/b1_presence.hpp"]
        expected.extend((p, False) for p in (reversed(paths) if edit.reverse else paths))
    probes = deps["includeProbes"]
    require(len(probes) == len({p["path"] for p in probes}) <= deps["probeAttempts"], probes)
    require(probes[:len(expected)] == [{"path": str(root / p), "opened": found} for p, found in expected],
            (edit.name, probes))
    for row in probes[len(expected):]:
        path = Path(row["path"])
        require(not edit.optional and path.is_relative_to(sysroot) and path.name == "b1_presence.hpp" and
                row["opened"] is False, row)
    require(deps["schema"] == "cxc.native-tu-dependencies.v1" and deps["complete"] and
            deps["object"] == str(root / "product.o") and deps["objectBytes"] == len(obj) and
            obj.startswith(b"\x7fELF\x02\x01") and
            deps["inputs"] == [files[p] for p in selected] and
            deps["inputIdentities"] == len(selected) and deps["inputBytes"] == sum(files[p]["bytes"] for p in selected)
            and deps["volatileTime"] is (edit.name == "volatile") and deps["cacheable"] is (edit.name != "volatile"),
            (snapshot, deps))
    return choice


def position(source, needle):
    index = source.index(needle)
    return source.count("\n", 0, index) + 1, index - source.rfind("\n", 0, index)


def verify_semantics(edit, report, baseline):
    observed = report["declarationObservations"]
    facts = report["definitionFacts"]
    require(report["schema"] == "cxc.native-impact-facts.v1" and not report["work"]["truncated"] and
            report["work"]["directCalls"] == 2 and observed["reusable"] is False and not observed["truncated"]
            and facts["schema"] == "cxc.native-definition-facts.v1", edit.name)
    if edit.name == "volatile":
        # The unsupported top-level static_assert and the time macro are independent boundaries.
        require(not facts["complete"] and facts["fallbackReasons"] == ["unsupported-declaration"] and
                not any(facts[k] for k in ("definitions", "calls", "overloadSets")), facts)
        return {"fallback": facts["fallbackReasons"]}
    require(facts["complete"] and not facts["fallbackReasons"] and len(facts["calls"]) == 2, facts)
    defs = {d["identity"]: d for d in facts["definitions"]}
    original = baseline["definitionFacts"]
    require(facts["overloadSets"] == original["overloadSets"] and len(defs) == len(facts["definitions"]) == 5,
            edit.name)
    for before in original["definitions"]:
        key = before["identity"]
        current = defs[key]
        require(before["interfaceSha256"] == current["interfaceSha256"] and
                (before["implementationSha256"] != current["implementationSha256"]) ==
                (key == "::dispatch()" and edit.result != 41), (edit.name, current))
    candidates = ["::alternate(int)"] if edit.result == 43 else ["::choose(int)", "::choose(long int)"]
    callee = candidates[int(edit.result == 42)]
    lookup = "alternate" if edit.result == 43 else "choose"
    calls = {c["caller"]: c for c in facts["calls"]}
    call = calls["::dispatch()"]
    require(call["identity"] == "::dispatch()#return.lhs" and call["callee"] == callee and
            call["candidates"] == candidates and call["overloadSet"] == call["lookup"] == lookup and
            call["argumentCount"] == 1 and call["argumentTypes"] == ["long int" if edit.result == 42 else "int"]
            and calls["::main()"]["callee"] == "::dispatch()", (edit.name, calls))
    functions = {f["signature"]: f for f in observed["functions"]}
    require({s: f["identity"] for s, f in functions.items()} ==
            {f["signature"]: f["identity"] for f in baseline["declarationObservations"]["functions"]}, edit.name)
    binding, = [c for c in observed["calls"] if c["caller"] == functions["::dispatch()"]["identity"]]
    declaration = functions["::dispatch()"]
    line, column = position(edit.source, "TARGET(TOKEN)")
    require(binding["callee"] == functions[callee]["identity"] and binding["writtenArguments"] == 1 and
            (declaration["line"], declaration["column"]) == position(edit.source, "int dispatch()") and
            (binding["line"], binding["column"]) == (line, column), (edit.name, binding))
    return {"callee": callee, "callLocation": [line, column],
            "dispatchBodySha256": defs["::dispatch()"]["implementationSha256"]}


def verify(directory):
    driver = read(directory / "driver.json")
    root = Path(driver["cwd"])
    sysroot = Path(driver["compiler"]).parent.parent / "sysroot"
    base = directory / "base"
    baseline = read(base / "impact.json")
    rows = {}
    last_good = None
    for edit in EDITS:
        name = edit.name
        snapshot = directory / name
        files = {str(Path(r["path"]).relative_to(root)): r for r in read(snapshot / "inputs.json")}
        require(set(files) == set(edit.inputs()), name)
        for path, text in edit.inputs().items():
            require((snapshot / path).read_bytes() == text.encode() and files[path]["sha256"] == sha(text.encode())
                    and files[path]["bytes"] == len(text.encode()), (name, path))
        command = read(directory / (name + "-compile.json"))
        argv = command["argv"]
        args = argv[argv.index(driver["compiler"]):]
        require(command["rc"] == int(edit.result is None) and
                args == [driver["compiler"], "--backend=native", "--target=linux", "--compile-device=cpu",
                         f"-std=c++{edit.edition}", f"--sysroot={sysroot}", "--sdk-component=freestanding-runtime",
                         "-ffreestanding", "-O0", "-fno-strict-aliasing", "-nostdinc", "-nostdinc++",
                         *compile_args(root, edit)], command)
        # External observation of this invocation. The compiler does not emit this hash.
        row = {"invocationSha256": sha(json.dumps([driver, args], sort_keys=True).encode()), "rc": command["rc"]}
        rows[name] = row
        diag = read(snapshot / "diag.json")
        require(diag["schema"] == "cxc.native-diagnostic-facts.v1" and diag["source"] == str(root / "edit.cpp")
                and diag["complete"] and not diag["omittedDiagnostics"] and diag["accepted"] is (edit.result is not None)
                and diag["diagnosticCount"] == len(diag["diagnostics"]) == command["rc"], diag)
        if edit.result is None:
            diagnostic, = diag["diagnostics"]
            point = diagnostic["location"]
            expected = (("semantic", "undeclared function name", *position(edit.source, "TARGET(TOKEN)"))
                        if name == "missing-call" else
                        ("preprocess", "include file not found", *position(edit.source, "include <b1_choice")))
            require(diagnostic["severity"] == "error" and point["file"] == diag["source"] and
                    point["columnUnit"] == "byte" and
                    (diagnostic["stage"], diagnostic["message"], point["line"], point["column"]) == expected, diag)
            require(all((snapshot / f).read_bytes() == (last_good / f).read_bytes() for f in OUTPUTS)
                    and not any((directory / (name + s)).exists() for s in ("-link.json", "-run.json", ".app")),
                    f"{name} replaced the previous product or ran it")
            row.update(retainedFrom=last_good.name, diagnostic=diagnostic)
            continue
        last_good = snapshot
        obj = (snapshot / "product.o").read_bytes()
        deps = read(snapshot / "deps.json")
        impact = read(snapshot / "impact.json")
        for report in (deps, impact):
            require(report["accepted"] and report["safety"] == "ordinary-native" and report["target"] == "linux-x64"
                    and report["source"] == diag["source"] and report["cxxEdition"] == edit.edition, name)
        choice = verify_search(root, snapshot, edit, files, deps, obj, sysroot)
        row.update(verify_semantics(edit, impact, baseline))
        image = name + ".app"
        link = read(directory / (name + "-link.json"))
        proof = read(directory / (name + ".proof.json"))["proof"]
        run = read(directory / (name + "-run.json"))
        require(link["rc"] == 0 and link["argv"][-3:] == [str(root / "product.o"), "-o", str(root / image)]
                and proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
                and proof["linker"] == "cxclinker" and proof["sdkSysroot"] == str(sysroot)
                and proof["executableBytes"] == (directory / image).stat().st_size
                and run["argv"][-1] == str(root / image) and not run["stdout"] and run["rc"] == edit.result, name)
        row.update(header=choice, objectSha256=sha(obj), dependenciesSha256=sha((snapshot / "deps.json").read_bytes()),
                   impactSha256=sha((snapshot / "impact.json").read_bytes()), imageSha256=sha((directory / image).read_bytes()),
                   probes=len(deps["includeProbes"]), cacheable=deps["cacheable"], result=run["rc"])
        reference = {41: "base", 42: "shadow", 43: "callee", 51: "present"}[edit.result]
        require(row["objectSha256"] == rows[reference]["objectSha256"], name)
    original = read(base / "deps.json")
    for name in ("define", "cancel", "redefine", "callee", "edition"):
        current = read(directory / name / "deps.json")
        require(all(current[k] == original[k] for k in ("inputs", "includeProbes")) and
                rows[name]["invocationSha256"] != rows["base"]["invocationSha256"], name)
    require(rows["cancel"]["invocationSha256"] != rows["redefine"]["invocationSha256"] and
            rows["present"]["dependenciesSha256"] != rows["probe-edit"]["dependenciesSha256"] and
            len({row["objectSha256"] for row in rows.values() if row["rc"] == 0}) == 4 and
            read(directory / "repair/impact.json") == baseline, "lookup or recovery mismatch")
    return {"driver": driver, "edits": rows}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--compiler")
    parser.add_argument("--runner")
    parser.add_argument("--verify-only", action="store_true")
    args = parser.parse_args()
    if not args.verify_only:
        if not args.compiler:
            parser.error("--compiler is required to collect observations")
        record(NativeCheck(args.compiler, args.directory, args.runner, edition=29))
    result = verify(args.directory)
    summary = args.directory / "lookup.json"
    if args.verify_only:
        require(result == read(summary), "observed summary changed")
    else:
        write(summary, result)
    print(f"verified {len(EDITS)} edits, {sum(e.result is not None for e in EDITS)} linked targets")


if __name__ == "__main__":
    main()
