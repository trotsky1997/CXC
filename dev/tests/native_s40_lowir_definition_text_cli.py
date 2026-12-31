#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Compile the LowIR writer and compare its Native spill storage with hosted canonical text."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

from native_s40_check import NativeCheck, ROOT, require

SRC = ROOT / "dev/src"
FIXTURE = ROOT / "dev/tests/fixtures/native_lowir_definition_text"
HOST_SOURCES = (
    "lowir/text_writer", "lowir/literals", "lowir/assembly_writer", "lowir/local_names",
    "lowir/name_table", "lowir/program", "support/memory/arena", "asm/registers",
    "lex/interchange_float", "preprocess/lexer/char_classes",
)
WRITER_SYMBOLS = (
    "_ZN5lowir13write_programERKNS_7ProgramERSs",
    "_ZN5lowir16DefinitionStream6appendERKNS_7ProgramEj",
    "_ZN5lowir16DefinitionStream7copy_toEP7cx_FILE",
    "_ZN5lowir18write_program_fileERKNS_7ProgramERNS_16DefinitionStreamERKSs",
)


def hosted_control(compiler, work):
    # Build every writer dependency with the maintenance compiler. No host
    # object or header is supplied to either selected Native compilation.
    exe = work / "host-writer"
    cmd = [compiler, "-std=c++23", "-O0", "-fno-strict-aliasing", "-I" + str(SRC),
           str(FIXTURE / "host.cpp"), *(str(SRC / (name + ".cpp")) for name in HOST_SOURCES), "-o", str(exe)]
    subprocess.run(cmd, cwd=work, timeout=180, check=True)
    result = subprocess.run([exe], cwd=work, timeout=60)
    (work / "host-writer.json").write_text(json.dumps({"argv": cmd, "rc": result.returncode}, indent=2) + "\n")
    require(result.returncode == 42, f"host writer returned {result.returncode}")
    parts = [(work / f"part{i}.ir").read_bytes() for i in range(4)]
    require(0 < len(parts[0]) < 1 << 20 <= min(map(len, parts[1:3])) and 0 < len(parts[3]) < 1 << 20,
            "expected small, spill, spill, tail definitions")
    ordinary = b"".join(parts)
    reordered = b"".join(parts[i] for i in (3, 2, 0, 1))
    require(ordinary != reordered, "the reorder must change the result")
    require((work / "ordered.ir").read_bytes() == (work / "streamed.ir").read_bytes() == ordinary,
            "hosted stream changed declaration order")
    require((work / "canonical.ir").read_bytes() == (work / "reordered.ir").read_bytes() == reordered,
            "hosted stream differs from write_program")
    return {"native-small": parts[0], "native-ordered": ordinary, "native-reordered": reordered}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--host-cxx", default="c++")
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--readonly-runner", type=Path, help="Run the target with /tmp read-only and its cwd writable")
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner)
    headers = check.sysroot / "usr/lib/cxc"
    required = [SRC / "lowir/definition_text.h", headers / "freestanding-platform/include/cx/native_platform_linux.hpp",
                headers / "freestanding-stdio/include/cx/stdio.hpp", headers / "freestanding-cstdlib/include/cx/freestanding_cstdlib.hpp"]
    writer = check.compile_source(SRC / "lowir/text_writer.cpp", "text-writer", required, WRITER_SYMBOLS)
    imports = {row.split()[-1] for row in subprocess.check_output(["nm", "-u", writer], text=True).splitlines()}
    require({"mkdtemp", "fdopen", "_ZN2cx6native12open_captureEPKcm", "_ZN2cx6native13close_captureERi",
             "_ZN2cx6native19remove_capture_fileEPKcm", "_ZN2cx6native24remove_capture_directoryEPKcm"} <= imports
            and "tmpfile" not in imports, "unexpected Native spill dependencies")
    expected = hosted_control(args.host_cxx, check.work)
    storage = check.compile_source(FIXTURE / "main.cpp", "definition-text", required)
    check.link_and_run("spill", [storage])
    report = {}
    for name, wanted in expected.items():
        data = (check.work / (name + ".ir")).read_bytes()
        require(data == wanted, f"Native stream differs from canonical text in {name}")
        report[name] = {"bytes": len(data), "sha256": hashlib.sha256(data).hexdigest()}
    require(not (check.work / "bad-index.ir").read_bytes(), "invalid append index copied bytes")
    if args.readonly_runner:
        blocked = NativeCheck(args.compiler, check.work / "blocked", args.readonly_runner)
        blocked.run("anonymous-unavailable", [check.work / "spill.app", "--blocked-spill"], expected=42)
        for path in ("failed-spill.ir", "retry-spill.ir"):
            require(not (blocked.work / path).read_bytes(), f"failed spill wrote bytes to {path}")
    report["readonlySpillChecked"] = bool(args.readonly_runner)
    (check.work / "equivalence.json").write_text(json.dumps(report, indent=2) + "\n")
    print("LowIR Native writer compile and definition storage equivalence PASS")


if __name__ == "__main__":
    main()
