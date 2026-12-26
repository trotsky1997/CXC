#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Explicit installed finite Native header surface, no host include fallback."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import time


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler", required=True, type=Path)
    p.add_argument("--directory", required=True, type=Path)
    p.add_argument("--strace", default="strace")
    resume = p.add_mutually_exclusive_group()
    resume.add_argument("--resume-controls", action="store_true",
                        help="audit retained selected positive actions; execute only remaining corrected controls")
    resume.add_argument("--resume-strict", action="store_true",
                        help="audit retained positives and actual corrected negatives; execute only missing Strict control")
    a = p.parse_args()
    driver = a.compiler.resolve(strict=True)
    sdk = driver.parent.parent
    out = a.directory.resolve()
    resumed = a.resume_controls or a.resume_strict
    if resumed:
        assert out.is_dir() and not (out / "observation.json").exists(), out
        missing = ("strict-refusal",) if a.resume_strict else (
            "unselected-core-header", "unsupported-sort", "strict-refusal")
        assert not any((out / (label + ".exit")).exists() for label in missing), out
    else:
        out.mkdir(parents=True, exist_ok=False)
    fixture = Path(__file__).resolve().parent / "fixtures/native_selected_freestanding_headers"
    src = fixture / "main.cpp"
    unavailable = fixture / "unavailable.cpp"
    selection = "freestanding-headers"
    include = sdk / "sysroot/usr/lib/cxc/freestanding-headers/include"
    header_paths = ("algorithm", "type_traits", "utility", "iterator",
                    "cx/algorithm_primitives.hpp", "cx/type_traits_core.hpp",
                    "cx/utility_core.hpp", "cx/iterator_core.hpp")
    selected_headers = {str(include / rel) for rel in header_paths}
    component = "--sdk-component=" + selection
    base = [str(driver), "--backend=native", "--target=linux", "--compile-device=cpu",
            "-std=c++23", "--sysroot=" + str(sdk / "sysroot"),
            "-nostdinc", "-nostdinc++", "-ffreestanding", "-O0"]
    env = {**os.environ, "LC_ALL": "C", "NO_COLOR": "1", "PATH": str(driver.parent)}
    # strace is resolved before PATH is constrained; no host compiler
    # nor ambient header/linker search is allowed through the environment.
    tracer = str(Path(a.strace).resolve(strict=True))
    for key in ("CX_CXX", "CX_SCANNER", "GCC_EXEC_PREFIX", "COMPILER_PATH", "CPATH",
                "C_INCLUDE_PATH", "CPLUS_INCLUDE_PATH", "LIBRARY_PATH", "LD_LIBRARY_PATH"):
        env.pop(key, None)
    actions = {}
    started = time.monotonic_ns()

    def run(label, argv, expected):
        trace = out / (label + ".trace")
        retained = resumed and label in {
            "inspect-default", "inspect-selected", "selected-ordinary",
            "internal-link", "actual-target", "unselected-header"}
        retained = retained or (a.resume_strict and label in {"unselected-core-header", "unsupported-sort"})
        if retained:
            result = subprocess.CompletedProcess(argv,
                int((out / (label + ".exit")).read_text()),
                (out / (label + ".stdout")).read_text(),
                (out / (label + ".stderr")).read_text())
            elapsed = None
        else:
            before = time.monotonic_ns()
            result = subprocess.run([tracer, "-f", "-qq", "-s", "16384",
                                     "-e", "trace=execve,execveat,connect",
                                     "-o", str(trace), *map(str, argv)],
                                    cwd=out, env=env, capture_output=True,
                                    text=True, timeout=120)
            elapsed = time.monotonic_ns() - before
            for ext, content in [(".stdout", result.stdout), (".stderr", result.stderr),
                                  (".exit", str(result.returncode))]:
                (out / (label + ext)).write_text(content)
        raw = trace.read_text()
        executed = re.findall(r'execve\("([^"]+)"', raw)
        actions[label] = {"rc": result.returncode, "elapsedNs": elapsed,
                          "actualExecves": executed, "retained": retained}
        assert executed == [str(argv[0])], (label, executed)
        assert "execveat(" not in raw and "connect(" not in raw, raw
        assert result.returncode == expected, (label, result.stderr)
        return result

    inspect = [driver, "sdk", "inspect", "--root", sdk, "--target", "linux-x64", "--json"]
    default = json.loads(run("inspect-default", inspect, 0).stdout)
    selected = json.loads(run("inspect-selected", [*inspect, "--component", selection], 0).stdout)
    assert default["selectedComponents"] == ["core"] and selection not in default["components"], default
    assert default["work"]["freestandingHeaderFiles"] == default["work"]["freestandingHeaderBytes"] == 0
    assert selected["selectedComponents"] == ["core", selection], selected
    report = selected["components"][selection]
    assert report["kind"] == "directory" and report["available"] is True, report
    assert report["path"] == str(include) and report["headerFiles"] == 8, report
    assert selected["work"]["freestandingHeaderFiles"] == 8
    assert selected["work"]["freestandingHeaderBytes"] == 0
    assert report["headerExtentBytes"] == sum((include / rel).stat().st_size for rel in header_paths)

    obj, app = out / "witness.obj", out / "witness.app"
    typed, deps, facts = out / "typed.json", out / "deps.json", out / "link.json"
    run("selected-ordinary", [*base, component, "--typed-facts=" + str(typed),
                            "--dependency-facts=" + str(deps), "-c", src, "-o", obj], 0)
    t, d = json.loads(typed.read_text()), json.loads(deps.read_text())
    assert t["accepted"] and t["safety"] == "ordinary-native"
    entities = [row for row in t["entities"] if row.get("instantiated")]
    assert t["work"]["templateInstances"] == len(entities)
    assert {"find", "find_if", "all_of", "none_of", "copy", "fill", "transform", "reverse",
            "lower_bound", "binary_search", "remove", "move", "forward"} <= {x["name"] for x in entities}, entities
    assert set(t["dependencies"]) == selected_headers, t["dependencies"]
    assert d["accepted"] and d["complete"] and d["cacheable"]
    assert {x["path"] for x in d["inputs"]} == selected_headers | {str(src)}, d
    assert d["objectBytes"] == obj.stat().st_size and d["safety"] == "ordinary-native"
    run("internal-link", [*base, component, "--linker=cxclinker", "--link-facts", facts, obj, "-o", app], 0)
    proof = json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    assert proof["archiveInputs"] == 1 and proof["executableBytes"] == app.stat().st_size
    assert obj.read_bytes()[:6] == app.read_bytes()[:6] == b"\x7fELF\x02\x01"
    run("actual-target", [app], 42)

    if resumed:
        # Original unselected test supplied -ffreestanding without any
        # selected C++ component. The driver correctly rejected options
        # before source processing. Retain that distinct actual raw result
        # but do not mistake it for an absent-header diagnostic.
        prior = run("unselected-header", [*base,
                   "--diagnostic-facts=" + str(out / "unselected-header.diag.json"),
                   "-c", src, "-o", out / "unselected-header.obj"], 1)
        assert "a freestanding environment is supported only for C input" in prior.stderr, prior
        assert not (out / "unselected-header.obj").exists()
        assert not (out / "unselected-header.diag.json").exists()

    def rejected(label, source, options, selected_profile=True):
        path, diag = out / (label + ".obj"), out / (label + ".diag.json")
        profile = base if selected_profile else [flag for flag in base if flag != "-ffreestanding"]
        run(label, [*profile, *options, "--diagnostic-facts=" + str(diag),
                    "-c", source, "-o", path], 1)
        assert not path.exists()
        actual = json.loads(diag.read_text())
        assert actual["accepted"] is False and actual["source"] == str(source)
        return actual

    unselected = rejected("unselected-core-header", src, [], selected_profile=False)
    assert any(x["stage"] == "preprocess" and x["message"] == "include file not found"
               and x["location"]["line"] == 2 for x in unselected["diagnostics"]), unselected
    absent = rejected("unsupported-sort", unavailable, [component])
    # CXC reports the actual written qualified-name prefix token (std),
    # not a synthetic message containing the missing member spelling.
    points = [(i, line.index("std::sort") + 1)
              for i, line in enumerate(unavailable.read_text().splitlines(), 1)
              if "std::sort(" in line]
    assert len(points) == 1
    line, column = points[0]
    point = {"file": str(unavailable), "line": line, "column": column,
             "columnUnit": "byte", "system": False}
    assert absent["complete"] and absent["diagnosticCount"] == 1 and absent["omittedDiagnostics"] == 0, absent
    error = absent["diagnostics"][0]
    assert error["severity"] == "error" and error["stage"] == "semantic", error
    assert error["message"] == "undeclared name" and error["location"] == point, error
    assert error["range"] == {"source": "written-token", "start": point,
                              "end": {**point, "column": column + len("std") - 1},
                              "endInclusive": True}, error
    strict = rejected("strict-refusal", src, [component, "--strict",
                        "--safety-report=" + str(out / "strict.safety.jsonl")])
    assert any(x["stage"] == "strict" for x in strict["diagnostics"]), strict

    result = {"scope": "explicit-native-freestanding-headers-finite",
              "fullNativeStrictSelfBootstrapAccepted": False,
              "selected": report, "defaultWork": default["work"],
              "selectedWork": selected["work"], "typedWork": t["work"],
              "dependencyWork": {k: d[k] for k in ("inputBytes", "inputIdentities", "probeAttempts")},
              "compileTimeAssertions": 17, "targetValidatedChecks": 12,
              "targetValidatedUnaryCalls": 5, "objectBytes": obj.stat().st_size,
              "executableBytes": app.stat().st_size, "link": proof,
              "unselectedDiagnostic": unselected, "unsupportedDiagnostic": absent,
              "strictDiagnostics": strict, "actualActions": actions,
              "observationMode": "retained-controls-resumed-strict" if a.resume_strict else (
                  "retained-positive-resumed-controls" if a.resume_controls else "actual-execution"),
              "elapsedNs": None if resumed else time.monotonic_ns() - started,
              "resumedElapsedNs": time.monotonic_ns() - started if resumed else None}
    (out / "observation.json").write_text(json.dumps(result, indent=2))
    print(json.dumps(result))


if __name__ == "__main__":
    main()
