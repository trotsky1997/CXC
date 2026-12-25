# SPDX-License-Identifier: Apache-2.0
"""Compile ordinary C++ through CXC LowIR and link the Win64 stage object."""
import argparse
import json
from pathlib import Path
import subprocess


def run(args, directory):
    result = subprocess.run([str(arg) for arg in args], cwd=directory, text=True,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60)
    assert result.returncode == 0, result.stderr + result.stdout
    return result.stdout


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--cxc", required=True, type=Path)
    parser.add_argument("--stage", required=True, type=Path)
    parser.add_argument("--linker", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    options = parser.parse_args()
    directory = options.directory.resolve()
    directory.mkdir(parents=True, exist_ok=True)
    source = directory / "arithmetic.cpp"
    source.write_bytes(b'extern "C" int cxc_win64_arith(int a, int b, int c, int d) { return a + b*c - d; }\n')
    emitted = directory / "arithmetic.lowir"
    object_file = directory / "arithmetic.obj"
    run([options.cxc.resolve(), "emit", "lowir", "--backend=native", "-std=c++29", "-O2",
          "-o", emitted, source], directory)
    report = json.loads(run([options.stage.resolve(), "coff-lowir", "--device", "cpu",
                             "--symbol", "cxc_win64_arith", "--output", object_file, emitted], directory))
    assert report["ok"] and report["device"] == "cpu", report

    consumer = directory / "consumer.cpp"
    consumer.write_bytes(
        b'extern "C" int cxc_win64_arith(int, int, int, int);\n'
        b'int main() { return cxc_win64_arith(5, 6, 7, 9) == 38 && '
        b'cxc_win64_arith(-7, -4, 3, 9) == -28 ? 0 : 1; }\n'
    )
    executable = directory / "consumer.exe"
    run([options.linker.resolve(), "-std=c++23", consumer, object_file, "-o", executable], directory)
    run([executable], directory)


if __name__ == "__main__":
    main()
