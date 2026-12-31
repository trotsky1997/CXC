#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual Native executable witness of SDK-owned iterator prerequisites."""
import argparse
from collections import Counter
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
    p.add_argument("--resume-after-compile", action="store_true",
                   help="audit retained ordinary compile artifacts, then execute only remaining actions")
    a = p.parse_args()
    source_root = Path(__file__).resolve().parents[2]
    include = source_root / "sdk/runtime/include"
    header = include / "cx/algorithm_primitives.hpp"
    prerequisites = [header, include / "cx/utility_core.hpp", include / "cx/type_traits_core.hpp"]
    src = Path(__file__).resolve().parent / "fixtures/native_algorithm_primitives/main.cpp"
    driver = a.compiler.resolve(strict=True)
    sdk = driver.parent.parent
    out = a.directory.resolve()
    if a.resume_after_compile:
        assert out.is_dir() and not (out / "observation.json").exists(), out
        assert not any((out / f"{label}.exit").exists()
                       for label in ("internal-link", "actual-target", "strict-reject")), out
    else:
        out.mkdir(parents=True, exist_ok=False)
    obj, app = out / "witness.obj", out / "witness.app"
    typed, deps = out / "typed.json", out / "deps.json"
    safety, diag = out / "strict.safety.jsonl", out / "strict.diagnostics.json"
    facts = out / "link.json"
    env = {**os.environ, "LC_ALL": "C", "NO_COLOR": "1"}
    base = [str(driver), "--backend=native", "--target=linux", "--compile-device=cpu",
            "-std=c++23", "--sysroot=" + str(sdk / "sysroot"),
            "-nostdinc", "-nostdinc++", "-O0", "-I", str(include)]
    observations = {}
    started = time.monotonic_ns()

    def run(label, argv, expected):
        trace = out / (label + ".trace")
        retained = a.resume_after_compile and label == "ordinary-compile"
        if retained:
            # The actual compiler action completed before the observer failed.
            # Recheck its retained evidence without executing it again.
            result = subprocess.CompletedProcess(argv,
                int((out / (label + ".exit")).read_text()),
                (out / (label + ".stdout")).read_text(),
                (out / (label + ".stderr")).read_text())
            elapsed = None
        else:
            before = time.monotonic_ns()
            result = subprocess.run([a.strace, "-f", "-qq", "-s", "16384",
                                     "-e", "trace=execve,execveat,connect",
                                     "-o", str(trace), *map(str, argv)],
                                    cwd=out, env=env, capture_output=True,
                                    text=True, timeout=120)
            elapsed = time.monotonic_ns() - before
            for ext, text in [(".stdout", result.stdout), (".stderr", result.stderr),
                              (".exit", str(result.returncode))]:
                (out / (label + ext)).write_text(text)
        raw = trace.read_text()
        executed = re.findall(r'execve\("([^"]+)"', raw)
        observations[label] = {"rc": result.returncode, "elapsedNs": elapsed,
                               "actualExecves": executed, "retained": retained}
        assert executed == [str(argv[0])], (label, executed)
        assert "execveat(" not in raw and "connect(" not in raw, raw
        assert result.returncode == expected, (label, result.stderr)
        return result

    run("ordinary-compile", [*base, "--typed-facts=" + str(typed),
                            "--dependency-facts=" + str(deps),
                            "-c", src, "-o", obj], 0)
    t, d = json.loads(typed.read_text()), json.loads(deps.read_text())
    assert t["accepted"] and t["safety"] == "ordinary-native", t
    # Actual typed fact rows represent directly observed instantiated
    # entities, not an estimate derived by counting source templates.
    instances = [row for row in t["entities"] if row.get("instantiated")]
    assert t["work"]["templateInstances"] == len(instances) == 22, t["work"]
    assert all(row["kind"] == "function" and row["defined"]
               and row["primaryEntityId"] is not None for row in instances), instances
    assert Counter(row["name"] for row in instances) == {
        "find": 2, "find_if": 1, "all_of": 1, "none_of": 1,
        "copy": 1, "fill": 1, "transform": 2, "forward_distance": 2,
        "advance_forward": 2, "lower_bound": 2, "swap_elements": 1,
        "reverse": 2, "binary_search": 2, "remove": 2,
    }, instances
    assert {str(h) for h in prerequisites} <= set(t["dependencies"]), t["dependencies"]
    assert d["accepted"] and d["cacheable"] and d["complete"], d
    assert {str(h) for h in prerequisites} <= {x["path"] for x in d["inputs"]}, d
    assert d["objectBytes"] == obj.stat().st_size and d["safety"] == "ordinary-native", d
    run("internal-link", [*base, "--linker=cxclinker", "--link-facts", facts, obj, "-o", app], 0)
    proof = json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"], proof
    assert proof["executableBytes"] == app.stat().st_size and app.stat().st_size > 0
    assert obj.read_bytes()[:6] == app.read_bytes()[:6] == b"\x7fELF\x02\x01"
    run("actual-target", [app], 42)

    # Same real source, no weaker fixture. The current Strict producer cannot
    # infer dynamic iterator range/callback ownership from this API contract.
    strict_obj = out / "strict.obj"
    run("strict-reject", [*base, "--strict", "--safety-report=" + str(safety),
                         "--diagnostic-facts=" + str(diag), "-c", src,
                         "-o", strict_obj], 1)
    assert not strict_obj.exists()
    report = json.loads(diag.read_text())
    assert report["accepted"] is False and any(x["stage"] == "strict" for x in report["diagnostics"]), report
    summary = {"scope": "native-ordinary-iterator-primitives",
               "fullNativeStrictSelfBootstrapAccepted": False,
               "source": str(src), "header": str(header),
               "objectBytes": obj.stat().st_size, "executableBytes": app.stat().st_size,
               "typedWork": t["work"], "dependencyWork": {k: d[k] for k in
                   ("inputBytes", "inputIdentities", "probeAttempts")},
               "link": proof, "strictDiagnostics": report,
               "targetValidatedChecks": 42,
               "targetValidatedBinarySearchForwardIncrements": 22,
               "targetValidatedBinarySearchComparisons": 8,
               "targetValidatedRemoveMoves": 2,
               "targetValidatedRemoveComparisons": 6,
               "targetValidatedPredicateCalls": 26,
               "targetValidatedTransformCalls": 12,
               "targetValidatedOutputCursorIncrements": 6,
               "targetValidatedForwardIncrements": 31,
               "targetValidatedLowerBoundComparisons": 8,
               "targetValidatedMoveOperations": 3,
               "targetValidatedReverseCursorIncrements": 2,
               "targetValidatedReverseCursorDecrements": 4,
               "targetValidatedReverseCursorDereferences": 4,
               "actualActions": observations,
               "observationMode": "retained-compile-resumed" if a.resume_after_compile else "actual-execution",
               "elapsedNs": None if a.resume_after_compile else time.monotonic_ns() - started,
               "resumedElapsedNs": time.monotonic_ns() - started if a.resume_after_compile else None}
    (out / "observation.json").write_text(json.dumps(summary, indent=2))
    print(json.dumps(summary))


if __name__ == "__main__":
    main()
