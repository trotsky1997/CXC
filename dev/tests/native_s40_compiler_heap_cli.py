#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise the compiler's private heap and stock SDK with one Native test object."""
import argparse
import json
from pathlib import Path
import re
import subprocess

from native_s40_check import NativeCheck, ROOT, require


ALLOCATORS = {"malloc", "calloc", "realloc", "free", "aligned_alloc"}
OPERATORS = {"cppgm_builtin_operator_" + name
             for name in ("new", "delete", "new_array", "delete_array")}


def symbols(path, defined=False):
    flags = ["-g", "--defined-only"] if defined else ["-u"]
    result = subprocess.run(["nm", *flags, path], text=True, capture_output=True, check=True)
    return {line.split()[-1] for line in result.stdout.splitlines() if line.strip()}


def direct_oom(check, name, limit):
    # Linux host or binfmt execution only. Running strace outside a container
    # launcher would observe its setup instead of the tested process.
    image = check.work / f"{name}.app"
    trace = check.work / f"{name}.oom.trace"
    argv = ["strace", "-f", "-e", "trace=mmap", "-e", "status=failed", "-o", str(trace),
            "prlimit", f"--data={limit}:{limit}", "--", str(image), "p"]
    result = subprocess.run(argv, cwd=check.work, timeout=150, capture_output=True)
    failures = []
    for line in trace.read_text().splitlines():
        call = re.search(r"\bmmap\([^,]+,\s*(\d+),.*\bMAP_ANONYMOUS\b.*= -1 ENOMEM\b", line)
        if call and 2**28 <= int(call[1]) < 2**28 + 65536:
            failures.append(line)
    (check.work / f"{name}.oom.json").write_text(json.dumps({
        "argv": argv, "rc": result.returncode, "stdout": result.stdout.decode(errors="replace"),
        "stderr": result.stderr.decode(errors="replace"), "failedMappings": failures
    }, indent=2) + "\n")
    require(result.returncode == 42 and not result.stdout and len(failures) >= 2,
            f"{name} expected two failed 256 MiB mappings and preserved owners, "
            f"got {result.returncode}, {len(failures)} mappings and {result.stderr!r}")
    print(name, "ENOMEM", len(failures), "mappings", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--direct-oom-data-limit", type=int, metavar="BYTES",
                        help="Also execute both ELFs directly on Linux under strace and prlimit, "
                             "outside --runner. Choose a data limit allowing startup but refusing "
                             "an additional 256 MiB. Example for native x64 hosts: 100663296.")
    args = parser.parse_args()
    if args.direct_oom_data_limit is not None:
        require(args.direct_oom_data_limit > 0, "expected a positive RLIMIT_DATA in bytes")
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    heap = ROOT / "dev/src/support/memory/compiler_heap.cpp"
    fixture = ROOT / "dev/tests/fixtures/native_compiler_heap/main.cpp"
    obj = check.compile_source(fixture, "handoff", flags=["-DCX_TEST_STANDALONE_HEAP=1"])
    require(ALLOCATORS | OPERATORS <= symbols(obj), "incomplete allocation consumer")
    provider = check.compile_source(heap, "private", symbols=ALLOCATORS)
    require({"cxcrt_allocate", "cxcrt_deallocate"} <= symbols(provider),
            "compiler heap must use the freestanding SDK for backing storage")
    system = check.compile_source(heap, "system", flags=["-D__CX_NATIVE_SYSTEM_ABI__=1"])
    require(not (symbols(system, defined=True) & ALLOCATORS),
            "the private heap must not replace system ABI allocation")

    for name, inputs in (("stock", [obj]), ("compiler", [obj, provider])):
        check.link_and_run(name, inputs)
        proof = json.loads((check.work / f"{name}.proof.json").read_text())["proof"]
        require(proof["runtimeWorkerLease"] and proof["runtimeThreadStateTls"]
                and proof["runtimeMappedAllocation"] and not proof.get("sharedLibraries")
                and not proof.get("sharedImports") and proof["sdkMemoryMembersSelected"] == 1
                and proof["sdkCstdlibMembersSelected"] == int(name == "stock"),
                f"{name} selected an unexpected allocation or worker provider")
        if name == "compiler":
            check.run("compiler-address-limit", [check.work / "compiler.app", "h"], expected=42)
        if args.direct_oom_data_limit is not None:
            direct_oom(check, name, args.direct_oom_data_limit)


if __name__ == "__main__":
    main()
