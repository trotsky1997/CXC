#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise CXC's built-in Cpp2 frontend with out slots across exceptions.

The fixtures are compiled directly by CXC. Rejected fixtures are compile-only;
accepted fixtures are compiled and run so restoration is checked at runtime.
"""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile


CASES = (
    ("cpp2_out_normal.h2", True, None, True),
    ("cpp2_out_catch_unready.h2", False, "CX2007", False),
    ("cpp2_out_reassign.h2", True, None, True),
    ("cpp2_out_nested_move.h2", True, None, True),
)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxc", type=Path, required=True)
    parser.add_argument("--fixtures", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True)
    parser.add_argument("--json", type=Path)
    args = parser.parse_args()
    compiler = args.cxc.resolve(strict=True)
    fixture_dir = args.fixtures.resolve(strict=True)
    args.work.mkdir(parents=True, exist_ok=True)
    rows = []

    with tempfile.TemporaryDirectory(dir=args.work, prefix="cpp2-out-exceptions-") as temporary:
        folder = Path(temporary)
        for filename, accepted, diagnostic, run_program in CASES:
            source = fixture_dir / filename
            executable = folder / (source.stem + (".exe" if compiler.suffix.lower() == ".exe" else ""))
            command = [str(compiler), "--strict", str(source), "-o", str(executable)]
            result = subprocess.run(command, cwd=folder, capture_output=True,
                                    text=True, errors="replace", timeout=240)
            ok = result.returncode == 0 if accepted else (
                result.returncode != 0 and f"[{diagnostic}]" in result.stderr
                and "internal compiler error" not in result.stderr.lower())
            runtime_code = None
            if ok and run_program:
                runtime = subprocess.run([str(executable)], cwd=folder, capture_output=True,
                                         text=True, errors="replace", timeout=60)
                runtime_code = runtime.returncode
                ok = runtime.returncode == 0
            rows.append({"fixture": filename, "passed": ok, "diagnostic": diagnostic,
                         "compileExitCode": result.returncode, "runtimeExitCode": runtime_code,
                         "stderr": result.stderr})

    passed = sum(row["passed"] for row in rows)
    report = {"schema": "cxc.cpp2-out-exceptions.tests.v1", "passed": passed,
              "total": len(rows), "cases": rows}
    if args.json:
        args.json.parent.mkdir(parents=True, exist_ok=True)
        args.json.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(f"Cpp2 out exception checks {passed}/{len(rows)}", flush=True)
    return int(passed != len(rows))


if __name__ == "__main__":
    raise SystemExit(main())
