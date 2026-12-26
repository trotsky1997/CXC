#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual Native char traits and shared text hashing prerequisite."""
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
    a = p.parse_args()
    source_root = Path(__file__).resolve().parents[2]
    include = source_root / "sdk/runtime/include"
    header = include / "cx/char_traits_core.hpp"
    prerequisites = [header, include / "cx/text_hash_core.hpp", include / "cx/type_traits_core.hpp"]
    src = Path(__file__).resolve().parent / "fixtures/native_text_character_core/main.cpp"
    driver = a.compiler.resolve(strict=True)
    sdk = driver.parent.parent
    out = a.directory.resolve()
    out.mkdir(parents=True, exist_ok=False)
    obj, app = out / "witness.obj", out / "witness.app"
    typed, deps = out / "typed.json", out / "deps.json"
    safety, diag = out / "strict.safety.jsonl", out / "strict.diagnostics.json"
    facts = out / "link.json"
    env = {**os.environ, "LC_ALL": "C", "NO_COLOR": "1"}
    base = [str(driver), "--backend=native", "--target=linux", "--compile-device=cpu",
            "-std=c++23", "--sysroot=" + str(sdk / "sysroot"),
            "-nostdinc", "-nostdinc++", "-ffreestanding", "--sdk-component=freestanding-headers",
            "-O0", "-I", str(include)]
    observations = {}
    started = time.monotonic_ns()

    def run(label, argv, expected):
        trace = out / (label + ".trace")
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
    instances = [row for row in t["entities"] if row.get("instantiated")]
    assert t["work"]["templateInstances"] == len(instances)
    assert "text_key_fold" in {row["name"] for row in instances}, instances
    assert all(str(sdk / "sysroot/usr/include" / name) in t["dependencies"]
               for name in ("cstring", "string.h", "cstddef", "stddef.h")), t["dependencies"]
    assert {str(h) for h in prerequisites} <= set(t["dependencies"]), t["dependencies"]
    assert d["accepted"] and d["cacheable"] and d["complete"], d
    assert {str(h) for h in prerequisites} <= {x["path"] for x in d["inputs"]}, d
    assert d["objectBytes"] == obj.stat().st_size and d["safety"] == "ordinary-native", d
    run("internal-link", [*base, "--linker=cxclinker", "--link-facts", facts, obj, "-o", app], 0)
    proof = json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"], proof
    assert proof["sdkRuntimeMembersDecoded"] == proof["sdkRuntimeMembersSelected"] == 2, proof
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
    summary = {"scope": "native-ordinary-char-traits-shared-text-hash",
               "fullNativeStrictSelfBootstrapAccepted": False,
               "source": str(src), "header": str(header),
               "objectBytes": obj.stat().st_size, "executableBytes": app.stat().st_size,
               "typedWork": t["work"], "dependencyWork": {k: d[k] for k in
                   ("inputBytes", "inputIdentities", "probeAttempts")},
               "link": proof, "strictDiagnostics": report,
               "compileTimeAssertions": 6, "targetValidatedChecks": 16,
               "targetValidatedExhaustiveTextBytes": 256,
               "sdkRuntimeMembersSelected": proof["sdkRuntimeMembersSelected"],
               "actualActions": observations, "elapsedNs": time.monotonic_ns() - started}
    (out / "observation.json").write_text(json.dumps(summary, indent=2))
    print(json.dumps(summary))


if __name__ == "__main__":
    main()
