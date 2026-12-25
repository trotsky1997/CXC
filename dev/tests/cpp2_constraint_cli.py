# SPDX-License-Identifier: Apache-2.0
"""Cpp2 constraint translation and native syntax-check prerequisite.

Run with an actual installed/built CXC translator and native compiler.
No compile/link SDK or interpreter execution is claimed.
"""
import argparse
import subprocess
import tempfile
from pathlib import Path


def run(command, cwd):
    return subprocess.run([str(part) for part in command], cwd=cwd,
                          capture_output=True, text=True, timeout=60)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("cppfront", "compiler", "include", "runtime-include", "directory"):
        parser.add_argument("--" + name, required=True, type=Path)
    args = parser.parse_args()
    translator = args.cppfront.resolve()
    compiler = args.compiler.resolve()
    support = args.include.resolve()
    runtime = args.runtime_include.resolve()
    args.directory.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=args.directory.resolve(), prefix="cpp2-constraints-") as tmp:
        cwd = Path(tmp)
        def translate(name, body):
            source = cwd / (name + ".cpp2")
            generated = cwd / (name + ".cpp")
            source.write_text(body, encoding="utf8")
            result = run([translator, source, "-output", generated, "-cx-map"], cwd)
            return result, generated

        invalid, output = translate("namespace_requires", "n: namespace requires true = { }\n")
        assert invalid.returncode != 0, invalid.stdout
        assert "requires" in (invalid.stdout + invalid.stderr)
        assert not output.exists(), output

        def constrained(name, constraint):
            return translate(name, f"accept: <T: type> (value: T) -> T requires ({constraint}) = value;\n"
                                     "main: () -> int = accept<int>(42) - 42;\n")
        def check(generated):
            return run([compiler, "--backend=native", "-std=c++29", "-I", runtime,
                        "-include", "cx/cpp2_native_core.hpp", "-I", support,
                        "-fsyntax-only", generated], cwd)
        for name, constraint, expected in (("allowed", "true", True), ("denied", "false", False)):
            translated, generated = constrained(name, constraint)
            assert translated.returncode == 0, translated.stdout + translated.stderr
            assert generated.is_file() and Path(str(generated)+".cxmap").is_file()
            checked = check(generated)
            assert (checked.returncode == 0) is expected, checked.stdout + checked.stderr
            if not expected:
                assert "constraint" in checked.stderr.lower() or "no matching" in checked.stderr.lower(), checked.stderr
    print("PASS Cpp2 requires translation, source maps and native true/false constraint syntax checks")


if __name__ == "__main__":
    main()
