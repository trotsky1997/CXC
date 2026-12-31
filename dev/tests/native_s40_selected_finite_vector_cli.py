#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected finite Native vector and real contiguous ownership."""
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
    p.add_argument("--strace", default="/usr/bin/strace")
    a = p.parse_args()
    driver = a.compiler.resolve(strict=True)
    sdk = driver.parent.parent
    out = a.directory.resolve()
    out.mkdir(parents=True, exist_ok=False)
    fixture = Path(__file__).resolve().parent / "fixtures/native_selected_finite_vector"
    src = fixture / "main.cpp"
    base = [str(driver), "--backend=native", "--target=linux", "--compile-device=cpu",
            "-std=c++23", "--sysroot=" + str(sdk / "sysroot"),
            "-nostdinc", "-nostdinc++", "-ffreestanding",
            "--sdk-component=freestanding-runtime", "-O0"]
    env = {**os.environ, "LC_ALL": "C", "NO_COLOR": "1", "PATH": str(driver.parent)}
    for key in ("CX_CXX", "CX_SCANNER", "GCC_EXEC_PREFIX", "COMPILER_PATH", "CPATH",
                "C_INCLUDE_PATH", "CPLUS_INCLUDE_PATH", "LIBRARY_PATH", "LD_LIBRARY_PATH"):
        env.pop(key, None)
    actions = {}
    started = time.monotonic_ns()

    def run(label, argv, expected, trace_events="execve,execveat,connect"):
        trace = out / (label + ".trace")
        before = time.monotonic_ns()
        result = subprocess.run([a.strace, "-f", "-qq", "-s", "16384",
                                 "-e", "trace=" + trace_events,
                                 "-o", str(trace), *[os.fspath(x) for x in argv]],
                                cwd=out, env=env, capture_output=True, timeout=120)
        elapsed = time.monotonic_ns() - before
        (out / (label + ".stdout")).write_bytes(result.stdout)
        (out / (label + ".stderr")).write_bytes(result.stderr)
        (out / (label + ".exit")).write_text(str(result.returncode))
        raw = trace.read_text()
        executed = re.findall(r'execve\("([^"]+)"', raw)
        actions[label] = {"rc": result.returncode, "elapsedNs": elapsed,
                          "actualExecves": executed}
        assert executed == [os.fspath(argv[0])], (label, executed)
        assert "execveat(" not in raw and "connect(" not in raw, raw
        assert result.returncode == expected, (label, result.stderr)
        return result, raw

    inspect = [driver, "sdk", "inspect", "--root", sdk, "--target", "linux-x64", "--json"]
    default = json.loads(run("inspect-default", inspect, 0)[0].stdout)
    selected = json.loads(run("inspect-runtime", [*inspect, "--component", "freestanding-runtime"], 0)[0].stdout)
    assert default["selectedComponents"] == ["core"] and "freestanding-vector" not in default["components"]
    assert default["work"]["vectorHeaderFiles"] == default["work"]["vectorHeaderBytes"] == 0
    assert set(selected["selectedComponents"]) == {"core", "freestanding-errno", "freestanding-stdio",
            "freestanding-headers", "freestanding-cstdlib", "freestanding-output", "freestanding-string",
            "freestanding-functional", "freestanding-vector", "freestanding-platform", "freestanding-process",
            "freestanding-memory", "freestanding-stdexcept", "freestanding-worker", "freestanding-system-error",
            "freestanding-fs-paths"}, selected
    report = selected["components"]["freestanding-vector"]
    root = sdk / "sysroot/usr/lib/cxc/freestanding-vector/include"
    expected = {str(root / h) for h in (
        "vector", "cx/vector.hpp", "cx/native_vector.hpp", "cx/native_vector_bool.hpp")}
    installed = expected | {str(root / "random"), str(root / "cx/random_engines.hpp")}
    assert report["kind"] == "native-freestanding-finite-vector-headers", report
    assert report["scope"] == "native-finite-vector-v1" and report["available"] is True
    assert report["includePath"] == str(root) and report["headerFiles"] == len(installed)
    assert report["headerExtentBytes"] == sum(Path(h).stat().st_size for h in installed)
    assert selected["work"]["vectorHeaderFiles"] == len(installed) and selected["work"]["vectorHeaderBytes"] == 0

    obj, app = out / "witness.obj", out / "witness.app"
    typed, deps, facts = out / "typed.json", out / "deps.json", out / "link.json"
    run("selected-ordinary", [*base, "--typed-facts=" + str(typed),
                             "--dependency-facts=" + str(deps), "-c", src, "-o", obj], 0)
    t, d = json.loads(typed.read_text()), json.loads(deps.read_text())
    assert t["accepted"] and t["safety"] == "ordinary-native"
    assert t["work"]["directCalls"] > 0
    assert expected <= set(t["dependencies"]), t["dependencies"]
    assert str(sdk / "sysroot/usr/lib/cxc/freestanding-string/include/cx/native_char_string.hpp") in t["dependencies"]
    assert str(sdk / "sysroot/usr/lib/cxc/freestanding-functional/include/cx/inline_object_slot.hpp") in t["dependencies"]
    assert all(Path(path).is_relative_to(sdk / "sysroot") for path in t["dependencies"]), t["dependencies"]
    assert d["accepted"] and d["complete"] and d["cacheable"]
    assert {x["path"] for x in d["inputs"]} == set(t["dependencies"]) | {str(src)}, d
    assert d["objectBytes"] == obj.stat().st_size and d["safety"] == "ordinary-native"
    run("internal-link", [*base, "--linker=cxclinker", "--link-facts", facts, obj, "-o", app], 0)
    proof = json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    assert proof["sdkCstdlibMembersDecoded"] == 3 and proof["sdkCstdlibMembersSelected"] >= 1, proof
    assert proof["sdkRuntimeMembersDecoded"] == proof["sdkRuntimeMembersSelected"] == 2, proof
    assert proof["sdkOutputMembersDecoded"] == proof["sdkOutputMembersSelected"] == 1, proof
    assert proof["executableBytes"] == app.stat().st_size
    assert obj.read_bytes()[:6] == app.read_bytes()[:6] == b"\x7fELF\x02\x01"
    result, raw = run("actual-target", [app], 42, "execve,execveat,connect,mmap,munmap,write")
    assert result.stdout == b"a|c|b|d\n\x00\xff\x80\x2a\x07" and result.stderr == b"", result
    active = {}
    maps = unmaps = 0
    for line in raw.splitlines():
        m = re.search(r'\bmmap\(NULL, (\d+), .*MAP_ANONYMOUS.*\)\s+= (0x[0-9a-f]+)', line)
        if m:
            size, address = int(m[1]), m[2]
            assert address not in active, line
            active[address] = size
            maps += 1
        m = re.search(r'\bmunmap\((0x[0-9a-f]+), (\d+)\)\s+= 0', line)
        if m:
            address, size = m[1], int(m[2])
            assert active.pop(address) == size, line
            unmaps += 1
    assert maps == unmaps and maps > 0 and not active, (maps, unmaps, active, raw)

    invalid = {}
    for name in ("unsupported_device", "unsupported_bool"):
        bad = fixture / (name + ".cpp")
        bad_obj, diag = out / (name + ".obj"), out / (name + ".diag.json")
        run(name, [*base, "--diagnostic-facts=" + str(diag), "-c", bad, "-o", bad_obj], 1)
        assert not bad_obj.exists()
        actual_diag = json.loads(diag.read_text())
        assert actual_diag["accepted"] is False and actual_diag["source"] == str(bad)
        assert actual_diag["complete"] and any(x["stage"] == "semantic" for x in actual_diag["diagnostics"])
        invalid[name] = actual_diag

    bad_obj, diag = out / "strict.obj", out / "strict.diagnostics.json"
    run("strict-refusal", [*base, "--strict", "--safety-report=" + str(out / "strict.safety.jsonl"),
                           "--diagnostic-facts=" + str(diag), "-c", src, "-o", bad_obj], 1)
    assert not bad_obj.exists()
    strict = json.loads(diag.read_text())
    assert strict["accepted"] is False and any(x["stage"] == "strict" for x in strict["diagnostics"])
    observation = {"scope": "native-selected-finite-vector",
                   "fullNativeStrictSelfBootstrapAccepted": False,
                   "selected": report, "defaultWork": default["work"], "selectedWork": selected["work"],
                   "compileTimeAssertions": 4, "targetValidatedChecks": 28,
                   "typedWork": t["work"], "dependencyWork": {k: d[k] for k in
                       ("inputBytes", "inputIdentities", "probeAttempts")},
                   "objectBytes": obj.stat().st_size, "executableBytes": app.stat().st_size,
                   "link": proof, "mallocMappings": maps, "freeMappings": unmaps,
                   "rawOutputHex": result.stdout.hex(), "strictDiagnostics": strict,
                   "unsupported": invalid, "actualActions": actions,
                   "elapsedNs": time.monotonic_ns() - started}
    (out / "observation.json").write_text(json.dumps(observation, indent=2))
    print(json.dumps(observation))


if __name__ == "__main__":
    main()
