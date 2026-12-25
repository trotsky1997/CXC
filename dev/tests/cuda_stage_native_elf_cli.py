# SPDX-License-Identifier: Apache-2.0
"""Exercise CUDA stage execution and native linking on real Linux hardware."""
import argparse
import json
from pathlib import Path
import platform
import subprocess


def run(args, directory):
    result = subprocess.run(
        [str(arg) for arg in args],
        cwd=directory,
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        timeout=60,
    )
    assert result.returncode == 0, result.stderr + result.stdout
    return result.stdout


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--cxc", required=True, type=Path,
                        help="actual native CXC compiler")
    parser.add_argument("--stage", required=True, type=Path,
                        help="explicit cxc-gpu-stage-cuda binary")
    parser.add_argument("--linker", required=True, type=Path,
                        help="host C++ compiler used to link the ELF object")
    parser.add_argument("--directory", required=True, type=Path)
    options = parser.parse_args()

    assert platform.system() == "Linux" and platform.machine() == "x86_64"
    directory = options.directory.resolve()
    directory.mkdir(parents=True, exist_ok=True)

    source = directory / "cuda_leaf.cpp"
    source.write_text(
        'extern "C" int cxc_cuda_leaf(int a, int b, int c, int d) { '
        'return a + b * c - d; }\n',
        encoding="utf-8",
    )
    lowir = directory / "cuda_leaf.lowir"
    obj = directory / "cuda_leaf.o"
    run([
        options.cxc.resolve(), "emit", "lowir", "--backend=native", "-std=c++29", "-O2",
         "-o", lowir, source,
    ], directory)

    report = json.loads(run([
        options.stage.resolve(), "elf-lowir", "--device", "gpu",
        "--symbol", "cxc_cuda_leaf", "--output", obj, lowir,
    ], directory))
    assert report["ok"] and report["device"] == "gpu", report
    assert report["objectBytes"] > 0, report

    consumer = directory / "consumer.cpp"
    consumer.write_text(
        'extern "C" int cxc_cuda_leaf(int, int, int, int);\n'
        'int main() { return cxc_cuda_leaf(5, 6, 7, 9) == 38 && '
        'cxc_cuda_leaf(-7, -4, 3, 9) == -28 ? 0 : 1; }\n',
        encoding="utf-8",
    )
    executable = directory / "consumer"
    run([
        options.linker.resolve(), "-std=c++23", consumer, obj,
        "-o", executable,
    ], directory)
    run([executable], directory)

    literal_source = directory / "literal.cpp"
    literal_source.write_text(
        'extern "C" const char* cxc_cuda_literal() { return R"tag(ordinary text)tag"; }\n',
        encoding="utf-8",
    )
    literal_report = json.loads(run([
        options.stage.resolve(), "raw-literals", "--device", "gpu",
        literal_source,
    ], directory))
    assert literal_report["ok"] and literal_report["device"] == "gpu", literal_report
    assert len(literal_report["regions"]) == 1 and literal_report["regions"][0]["delimiter"] == "tag", literal_report

    store = directory / "store.txt"
    store.write_text("x86-64 sysv store 32 8\n", encoding="utf-8")
    store_report = json.loads(run([options.stage.resolve(), "leaf-encode", "--device", "gpu", store], directory))
    assert store_report["ok"] and store_report["device"] == "gpu", store_report
    assembly = directory / "store.S"
    encoded = bytes.fromhex(store_report["bytes"])
    assert encoded, store_report
    assembly.write_text(
        ".text\n.globl cxc_cuda_store\n.type cxc_cuda_store,@function\n"
        "cxc_cuda_store:\n  .byte " + ", ".join(hex(byte) for byte in encoded) +
        '\n.section .note.GNU-stack,"",@progbits\n',
        encoding="utf-8",
    )
    store_consumer = directory / "store_consumer.cpp"
    store_consumer.write_text(
        'extern "C" void cxc_cuda_store(int*, int);\n'
        'int main() { int data[] = {1, 2, 3, 4}; cxc_cuda_store(data, 42); '
        'return data[0] == 1 && data[1] == 2 && data[2] == 42 && data[3] == 4 ? 0 : 1; }\n',
        encoding="utf-8",
    )
    store_executable = directory / "store_consumer"
    run([options.linker.resolve(), store_consumer, assembly, "-o", store_executable], directory)
    run([store_executable], directory)

    facts = directory / "strict-flow.txt"
    facts.write_text("3\n10 2 7 70 0 0 0\n20 0 1 7 1 7 1 0\n30 0 0 1 70 1 1\n", encoding="ascii")
    flow = json.loads(run([options.stage.resolve(), "strict-flow", "--device", "gpu", facts], directory))
    assert flow["ok"] and flow["device"] == "gpu", flow
    assert flow["in"] == [[], [7, 70], [70]], flow
    assert flow["out"] == [[7, 70], [70], [70]], flow
    assert flow["diagnostics"] == [
        {"node": 1, "offset": 20, "fact": 7, "invalidAfterTransfer": False},
        {"node": 2, "offset": 30, "fact": 70, "invalidAfterTransfer": True},
    ], flow


if __name__ == "__main__":
    main()
