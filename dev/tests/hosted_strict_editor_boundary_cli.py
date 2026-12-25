#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Current hosted Strict/editor-view boundary, not a hosted fact producer test."""
import argparse
import json
from pathlib import Path
import subprocess

SOURCE = "int answer() { return 42; }\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    args = parser.parse_args()
    root = args.directory.resolve()
    root.mkdir(parents=True, exist_ok=True)
    source = root / "ordinary.cpp"
    source.write_text(SOURCE, encoding="utf-8")
    compiler = args.compiler.resolve()
    records = []

    def invoke(name, flags):
        argv = [str(compiler), "-std=c++23", *flags, str(source)]
        result = subprocess.run(argv, cwd=root, capture_output=True, timeout=120)
        (root / (name + ".stdout")).write_bytes(result.stdout)
        (root / (name + ".stderr")).write_bytes(result.stderr)
        records.append({"case": name, "argv": argv, "status": result.returncode})
        (root / "invocations.json").write_text(json.dumps(records, indent=2), encoding="utf-8")
        return result

    plan = invoke("hosted-strict-plan", ["--backend=gcc", "--strict", "-fsyntax-only",
                                         "--print-plan", "--json"])
    assert plan.returncode == 0, plan.stderr
    info = json.loads(plan.stdout)
    assert info["schema"] == "cxc.driver.v1" and info["backend"] == "gcc"
    assert info["safety"] == "strict" and info["safetyFrontend"] == "cxc.safety.v1"
    syntax = invoke("hosted-strict-check", ["--backend=gcc", "--strict", "-fsyntax-only"])
    assert syntax.returncode == 0, syntax.stderr

    native = invoke("native-strict-editor-view", ["--backend=native", "--strict", "--emit-editor-facts"])
    assert native.returncode != 0
    assert b"the strict C++ subset needs the CXC hosted C++ frontend" in native.stderr
    assert not native.stdout.strip(), native.stdout
    hosted = invoke("hosted-strict-old-native-view", ["--backend=gcc", "--strict", "--emit-editor-facts"])
    assert hosted.returncode != 0
    assert b"this compilation requires --backend=native" in hosted.stderr
    assert not hosted.stdout.strip(), hosted.stdout
    print("Current hosted Strict/native editor-view boundary observed; hosted fact producer not implemented")


if __name__ == "__main__":
    main()
