#!/usr/bin/env python3
"""Source-ready contract fixture for native CPU/GPU mode planning.

Requires a real CXC executable. It only queries --print-plan; it does not
build, link, or execute a target program.
"""
import argparse
import json
import subprocess
import tempfile
from pathlib import Path


def run(compiler: Path, *args: str) -> subprocess.CompletedProcess[str]:
    return subprocess.run([str(compiler), *args], capture_output=True, text=True,
                          check=False, timeout=30)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--compiler", required=True, type=Path)
    options = parser.parse_args()
    compiler = options.compiler.resolve()

    with tempfile.TemporaryDirectory(prefix="cxc-luna-25a-") as name:
        source = Path(name) / "sample.cpp"
        source.write_text("int main() { return 0; }\n", encoding="utf-8")

        for descriptor in ("cpu", "gpu", "auto"):
            result = run(compiler, "--backend=native",
                         "--compile-device=" + descriptor, "--print-plan",
                         "--json", str(source), "-c")
            assert result.returncode == 0, result.stderr or result.stdout
            plan = json.loads(result.stdout)
            assert plan["compileDeviceRequested"] == descriptor
            assert "--compile-device=" + descriptor in plan["argv"]
            if descriptor == "cpu":
                assert plan["compileDevicePath"] == "native-cpu"
                assert plan["compileDeviceStages"] == []
            else:
                assert plan["compileDeviceStages"] == [
                    "byte-classification", "native-leaf-object",
                    "native-link-archives", "native-link-symbols",
                    "native-link-relocations",
                ]

        unknown = run(compiler, "--backend=native", "--compile-device=unknown",
                      "--print-plan", "--json", str(source), "-c")
        assert unknown.returncode == 2
        assert "cpu, gpu or auto" in (unknown.stdout + unknown.stderr)


if __name__ == "__main__":
    main()
