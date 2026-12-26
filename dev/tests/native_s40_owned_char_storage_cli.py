#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual Native heap-owned byte storage and shared CXC diagnostic encoder."""
import argparse
import base64
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
import time


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler", required=True, type=Path)
    p.add_argument("--directory", required=True, type=Path)
    p.add_argument("--strace", default="/usr/bin/strace")
    resume = p.add_mutually_exclusive_group()
    resume.add_argument("--resume-after-compile", action="store_true",
                        help="audit retained actual SDK query and compile; execute only remaining actions")
    resume.add_argument("--resume-report-only", action="store_true",
                        help="audit retained query/compile/link/target/Strict; execute only actual report")
    p.add_argument("--owner-only", action="store_true",
                   help="fresh affected owner/installed dependency gate only; do not repeat prior driver report")
    p.add_argument("--report-work", type=Path, default=Path("/tmp"),
                   help="Linux-internal parent for the private actual non-UTF8 source path")
    a = p.parse_args()
    if a.owner_only and (a.resume_after_compile or a.resume_report_only):
        p.error("--owner-only requires a fresh affected gate")
    driver = a.compiler.resolve(strict=True)
    sdk = driver.parent.parent
    out = a.directory.resolve()
    resumed = a.resume_after_compile or a.resume_report_only
    if resumed:
        assert out.is_dir() and not (out / "observation.json").exists(), out
        pending = ("driver-binary-report",) if a.resume_report_only else (
            "internal-link", "actual-target", "strict-refusal", "driver-binary-report")
        assert not any((out / (label + ".exit")).exists() for label in pending), out
    else:
        out.mkdir(parents=True, exist_ok=False)
    src = Path(__file__).resolve().parent / "fixtures/native_owned_char_storage/main.cpp"
    own = Path(__file__).resolve().parents[2] / "sdk/runtime/include/cx"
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
        retained = resumed and label in {"sdk-inspect", "ordinary-compile"}
        retained = retained or (a.resume_report_only and label in
                                {"internal-link", "actual-target", "strict-refusal"})
        if retained:
            result = subprocess.CompletedProcess(argv,
                int((out / (label + ".exit")).read_text()),
                (out / (label + ".stdout")).read_bytes(),
                (out / (label + ".stderr")).read_bytes())
            elapsed = None
        else:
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
                          "actualExecves": executed, "retained": retained}
        assert executed == [os.fspath(argv[0])], (label, executed)
        assert "execveat(" not in raw and "connect(" not in raw, raw
        assert result.returncode == expected, (label, result.stderr)
        return result, raw

    inspect = json.loads(run("sdk-inspect", [driver, "sdk", "inspect", "--root", sdk,
                       "--target", "linux-x64", "--json", "--component", "freestanding-runtime"], 0)[0].stdout)
    assert inspect["selectedComponents"] == ["core", "freestanding-errno", "freestanding-stdio",
            "freestanding-headers", "freestanding-cstdlib", "freestanding-output",
            "freestanding-string"], inspect
    output_component = inspect["components"]["freestanding-output"]
    assert output_component["available"] is True, output_component

    obj, app = out / "witness.obj", out / "witness.app"
    typed, deps, facts = out / "typed.json", out / "deps.json", out / "link.json"
    run("ordinary-compile", [*base, "--typed-facts=" + str(typed),
                             "--dependency-facts=" + str(deps), "-c", src, "-o", obj], 0)
    t, d = json.loads(typed.read_text()), json.loads(deps.read_text())
    assert t["accepted"] and t["safety"] == "ordinary-native"
    instances = [x for x in t["entities"] if x.get("instantiated")]
    assert t["work"]["templateInstances"] == len(instances)
    assert "emit_base64_bytes" in {x["name"] for x in instances}, instances
    # Relative owned source headers and the actual shared selected
    # utility/traits identities are distinct; no source duplicate.
    expected = {own / h for h in ("owned_char_storage.hpp", "base64_bytes_core.hpp",
                                   "char_traits_core.hpp")}
    expected |= {sdk / "sysroot/usr/include" / h for h in
                 ("cstddef", "stddef.h", "limits.h", "cstring", "string.h")}
    lib = sdk / "sysroot/usr/lib/cxc"
    expected |= {lib / "freestanding-cstdlib/include" / h for h in
                 ("cstdlib", "cx/freestanding_cstdlib.hpp")}
    expected.add(lib / "freestanding-headers/include/cx/type_traits_core.hpp")
    expected.add(lib / "freestanding-headers/include/cx/utility_core.hpp")
    expected.add(lib / "freestanding-output/include/cx/native_output.hpp")
    expected |= {lib / "freestanding-stdio/include" / h for h in
                 ("cstdio", "cx/stdio.hpp", "cx/stdio_text.hpp", "cx/stdio_position.hpp",
                  "cx/mbstate.hpp", "cx/error_text.hpp", "cx/error_string_buffer.hpp")}
    actual = {Path(path).resolve() for path in t["dependencies"]}
    assert actual == {path.resolve() for path in expected} and len(actual) == 20, actual
    assert d["accepted"] and d["complete"] and d["cacheable"]
    assert {Path(x["path"]).resolve() for x in d["inputs"]} == actual | {src.resolve()}, d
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
    assert result.stdout == b"foo\x00\xff\x80\nZm9vAP+A" and result.stderr == b"", result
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
    assert maps == unmaps and maps >= 14 and not active, (maps, unmaps, active, raw)

    bad_obj, diag = out / "strict.obj", out / "strict.diagnostics.json"
    run("strict-refusal", [*base, "--strict", "--safety-report=" + str(out / "strict.safety.jsonl"),
                           "--diagnostic-facts=" + str(diag), "-c", src, "-o", bad_obj], 1)
    assert not bad_obj.exists()
    strict = json.loads(diag.read_text())
    assert strict["accepted"] is False and any(x["stage"] == "strict" for x in strict["diagnostics"])

    report = None
    driver_source_hex = None
    if not a.owner_only:
        # Actual affected production dev/cxc.cpp compile-report path. A
        # real Linux filename with a non-UTF-8 byte triggers binary
        # diagnostic capture; the product must encode its exact bytes.
        # The evidence directory may be a Windows-backed bind mount and
        # cannot create arbitrary Linux byte filenames. Use an exclusive
        # Linux-internal task temporary; retain the actual source bytes,
        # path byte identity and raw diagnostic outside it.
        source_bytes = b"int main(){ return undeclared_name; }\n"
        (out / "binary-report-source.cpp").write_bytes(source_bytes)
        with tempfile.TemporaryDirectory(prefix="native-binary-report-",
                                        dir=a.report_work.resolve(strict=True)) as report_work:
            bad_source = os.fsencode(report_work) + b"/invalid-\xff.cpp"
            with open(bad_source, "wb") as file:
                file.write(source_bytes)
            (out / "binary-report-path.hex").write_text(bad_source.hex())
            no_object = out / "invalid-report.obj"
            report_result, _ = run("driver-binary-report",
                                    [*base, "--json", "-c", bad_source, "-o", no_object], 1)
            report = json.loads(report_result.stdout)
            assert report["schema"] == "cxc.compile.v1" and report["ok"] is False and not no_object.exists()
            assert report["stderrEncoding"] == "base64", report
            actual_error = base64.b64decode(report["stderr"], validate=True)
            assert report["stderrBytes"] == len(actual_error) and bad_source in actual_error, report
            (out / "driver-binary-report-decoded.bin").write_bytes(actual_error)
        driver_source_hex = bad_source.hex()

    observation = {"scope": "native-owned-char-storage-production-base64",
                   "fullNativeStrictSelfBootstrapAccepted": False,
                   "compileTimeAssertions": 1, "targetValidatedChecks": 26,
                   "typedWork": t["work"], "dependencyWork": {k: d[k] for k in
                       ("inputBytes", "inputIdentities", "probeAttempts")},
                   "objectBytes": obj.stat().st_size, "executableBytes": app.stat().st_size,
                   "link": proof, "mallocMappings": maps, "freeMappings": unmaps,
                   "rawOutputBytes": len(result.stdout), "rawOutputHex": result.stdout.hex(),
                   "strictDiagnostics": strict, "driverReport": report,
                   "actualActions": actions,
                   "driverBinarySourcePathHex": driver_source_hex,
                   "driverReportMode": "unchanged-prior-actual-report-not-repeated" if a.owner_only else "actual-report",
                   "observationMode": "affected-owner-only" if a.owner_only else (
                       "retained-report-only" if a.resume_report_only else (
                       "retained-compile-resumed" if a.resume_after_compile else "actual-execution")),
                   "elapsedNs": None if resumed else time.monotonic_ns() - started,
                   "resumedElapsedNs": time.monotonic_ns() - started if resumed else None}
    (out / "observation.json").write_text(json.dumps(observation, indent=2))
    print(json.dumps(observation))


if __name__ == "__main__":
    main()
