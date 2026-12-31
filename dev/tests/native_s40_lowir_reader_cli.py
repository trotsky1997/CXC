#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Round trip a complete production LowIR reader and writer through the Native linker."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

from native_s40_check import NativeCheck, ROOT, require
from native_s40_lowir_writer_cli import PROVIDERS, SRC

VECTOR = ROOT / "sdk/runtime/include/cx/native_vector.hpp"
FIXTURE = ROOT / "dev/tests/fixtures/native_lowir_reader/main.cpp"
SOURCES = (*PROVIDERS, "support/unicode/utf8", "lowir/argument_facts", "lowir/assembly_functions",
           "lowir/assembly_globals", "lowir/assembly_validation", "lowir/body_construction", "lowir/builder",
           "lowir/debug_validation", "lowir/text_lexer", "lowir/text_parser", "lowir/text_parser_assembly",
           "lowir/text_parser_body", "lowir/text_parser_debug", "lowir/text_parser_debug_scopes",
           "lowir/text_reader", "lowir/validator")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--host-cxx", default="c++", help="Linux x86-64 maintenance compiler")
    parser.add_argument("--host-runner", type=Path)
    parser.add_argument("--source-vector", action="store_true", help="Use current vector header before installation")
    args = parser.parse_args()
    headers = {"cx/native_vector.hpp": VECTOR} if args.source_vector else None
    check = NativeCheck(args.compiler, args.directory, args.runner, headers)
    vector = check.order_header("cx/native_vector.hpp")
    objects = []
    sources = [SRC / (name + ".cpp") for name in SOURCES]
    for source in sources:
        required = [check.decimal_header()] if source.stem == "literals" else []
        if source.stem in ("builder", "text_parser_body", "validator", "text_reader"):
            required.append(vector)
        objects.append(check.compile_source(source, required=required))
    main_obj = check.compile_source(FIXTURE, required=[vector])
    check.link_and_run("reader", [main_obj, *objects])
    hosted = check.work / "hosted"
    hosted.mkdir()
    exe = hosted / "reference"
    cmd = [args.host_cxx, "-std=c++23", "-O0", "-fno-strict-aliasing", "-I" + str(SRC),
           str(FIXTURE), *map(str, sources), "-o", str(exe)]
    subprocess.run(cmd, cwd=hosted, check=True, timeout=240)
    runner = [str(args.host_runner.resolve(strict=True))] if args.host_runner else []
    result = subprocess.run([*runner, exe], cwd=hosted, capture_output=True, timeout=60)
    require(result.returncode == 42 and not result.stdout and not result.stderr, f"reference failed: {result}")
    report = {"sourceVector": args.source_vector, "productionSources": len(sources), "hostCommand": cmd,
              "hostReturn": result.returncode}
    for path in ("caller.ir", "callee.ir", "canonical.ir", "argument-error.txt", "assembly-error.txt"):
        actual = (check.work / path).read_bytes()
        require(actual and actual == (hosted / path).read_bytes(), f"hosted bytes differ for {path}")
        report[path] = {"bytes": len(actual), "sha256": hashlib.sha256(actual).hexdigest()}
    (check.work / "comparison.json").write_text(json.dumps(report, indent=2) + "\n")
    print(f"Native LowIR reader, validator and writer agree with hosted control ({len(sources)} production objects)")


if __name__ == "__main__":
    main()
