#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual Native compile and executable witness of owned utility and iterator traits."""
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
    p.add_argument("--replay", action="store_true", help="audit existing raw records only; no execution")
    a = p.parse_args()
    source_root = Path(__file__).resolve().parents[2]
    include = source_root / "sdk/runtime/include"
    headers = [include / "cx" / name for name in ("type_traits_core.hpp", "utility_core.hpp", "iterator_core.hpp")]
    src = Path(__file__).resolve().parent / "fixtures/native_utility_foundation/main.cpp"
    driver = a.compiler.resolve(strict=True)
    sdk = driver.parent.parent
    out = a.directory.resolve()
    if a.replay:
        assert out.is_dir() and not (out / "observation.json").exists(), out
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
        if a.replay:
            # The failed observer had already completed each real action.
            # Its raw outputs/traces/exits survived, but its in-memory
            # action timings did not. Never substitute audit time for them.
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
                               "actualExecves": executed}
        assert executed == [str(argv[0])], (label, executed)
        assert "execveat(" not in raw and "connect(" not in raw, raw
        assert result.returncode == expected, (label, result.stderr)
        return result

    run("ordinary-compile", [*base, "--typed-facts=" + str(typed),
                            "--dependency-facts=" + str(deps),
                            "-c", src, "-o", obj], 0)
    t, d = json.loads(typed.read_text()), json.loads(deps.read_text())
    assert t["accepted"] and t["safety"] == "ordinary-native", t
    assert t["work"]["templateInstances"] >= 4, t["work"]
    assert {str(header) for header in headers} <= set(t["dependencies"]), t["dependencies"]
    assert d["accepted"] and d["cacheable"] and d["complete"], d
    assert {str(header) for header in headers} <= {x["path"] for x in d["inputs"]}, d
    assert d["objectBytes"] == obj.stat().st_size and d["safety"] == "ordinary-native", d
    run("internal-link", [*base, "--linker=cxclinker", "--link-facts", facts, obj, "-o", app], 0)
    proof = json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"], proof
    assert proof["executableBytes"] == app.stat().st_size and app.stat().st_size > 0
    assert obj.read_bytes()[:6] == app.read_bytes()[:6] == b"\x7fELF\x02\x01"
    run("actual-target", [app], 42)

    # Same real source, no weaker fixture. The current Strict producer cannot
    # prove general template instantiation and reference/pointer operations.
    strict_obj = out / "strict.obj"
    run("strict-reject", [*base, "--strict", "--safety-report=" + str(safety),
                         "--diagnostic-facts=" + str(diag), "-c", src,
                         "-o", strict_obj], 1)
    assert not strict_obj.exists()
    report = json.loads(diag.read_text())
    assert report["accepted"] is False and any(x["stage"] == "strict" for x in report["diagnostics"]), report
    invalid = src.with_name("invalid_forward.cpp")
    invalid_obj = out / "invalid-forward.obj"
    invalid_diag = out / "invalid-forward.diagnostics.json"
    run("invalid-forward", [*base, "--diagnostic-facts=" + str(invalid_diag),
                            "-c", invalid, "-o", invalid_obj], 1)
    assert not invalid_obj.exists()
    failure = json.loads(invalid_diag.read_text())
    # CXC retains the real failed written assertion token rather than
    # the optional custom static_assert message. Verify exact source,
    # semantic diagnostic, and inclusive written-token range.
    utility = include / "cx/utility_core.hpp"
    lines = [(i, line.index("static_assert") + 1)
             for i, line in enumerate(utility.read_text().splitlines(), 1)
             if "static_assert(!is_lvalue_reference<T>::value" in line]
    assert len(lines) == 1
    line, column = lines[0]
    assert failure["accepted"] is False and failure["complete"] and failure["diagnosticCount"] == 1, failure
    assert failure["source"] == str(invalid) and failure["omittedDiagnostics"] == 0, failure
    error = failure["diagnostics"][0]
    point = {"file": str(utility), "line": line, "column": column,
             "columnUnit": "byte", "system": False}
    assert error["severity"] == "error" and error["stage"] == "semantic", error
    assert error["message"] == "static assertion failed" and error["location"] == point, error
    assert error["range"] == {"source": "written-token", "start": point,
                              "end": {**point, "column": column + len("static_assert") - 1},
                              "endInclusive": True}, error
    summary = {"scope": "native-ordinary-utility-iterator-foundation",
               "fullNativeStrictSelfBootstrapAccepted": False,
               "source": str(src), "headers": [str(h) for h in headers],
               "objectBytes": obj.stat().st_size, "executableBytes": app.stat().st_size,
               "typedWork": t["work"], "dependencyWork": {k: d[k] for k in
                   ("inputBytes", "inputIdentities", "probeAttempts")},
               "link": proof, "strictDiagnostics": report,
               "compileTimeAssertions": 36,
               "targetValidatedChecks": 9,
               "invalidForwardDiagnostics": failure,
               "actualActions": observations,
               "observationMode": "retained-raw-replay" if a.replay else "actual-execution",
               "elapsedNs": None if a.replay else time.monotonic_ns() - started,
               "replayAuditNs": time.monotonic_ns() - started if a.replay else None}
    (out / "observation.json").write_text(json.dumps(summary, indent=2))
    print(json.dumps(summary))


if __name__ == "__main__":
    main()
