# SPDX-License-Identifier: Apache-2.0
"""Actual CXC native bare/WASI core object target and predefine regression."""
import argparse
from pathlib import Path
import subprocess
import tempfile

TARGETS = ("wasm32-unknown-unknown", "wasm32-wasip1")

COMMON = """
#if !defined(__wasm__) || !defined(__wasm32__) || !defined(__ILP32__)
#error missing wasm32 target macros
#endif
#if defined(__linux__) || defined(__x86_64__) || defined(__SSE2__) || defined(__ELF__)
#error host macro contamination
#endif
#if __SIZEOF_POINTER__ != 4 || __SIZEOF_LONG__ != 4 || __SIZEOF_LONG_DOUBLE__ != 16
#error target integer or floating layout macro mismatch
#endif
#ifdef EXPECT_WASI
#ifndef __wasi__
#error missing WASI target macro
#endif
#else
#ifdef __wasi__
#error bare wasm inherited WASI target macro
#endif
#endif
"""
CPP = """
static_assert(sizeof(void*) == 4);
static_assert(sizeof(long) == 4);
static_assert(sizeof(long double) == 16);
extern "C" unsigned layout_word(unsigned x) { return x + sizeof(void*); }
"""
C = """
_Static_assert(sizeof(void*) == 4, "pointer layout");
_Static_assert(sizeof(long) == 4, "long layout");
_Static_assert(sizeof(long double) == 16, "long double layout");
#ifdef EXPECT_WASI
#if !defined(__wasip1__) || !defined(__wasm_exception_handling__)
#error missing WASI C ABI macros
#endif
#endif
unsigned layout_word(unsigned x) { return x + sizeof(void*); }
"""


def read_u32(data, pos):
    out = 0
    for shift in range(0, 29, 7):
        assert pos < len(data), "truncated section length"
        byte = data[pos]
        pos += 1
        assert shift < 28 or byte < 16, "oversized section length"
        out |= (byte & 127) << shift
        if byte < 128:
            return out, pos
    raise AssertionError("unterminated section length")


def check_object(file):
    data = file.read_bytes()
    assert data.startswith(b"\x00asm\x01\x00\x00\x00"), "not a core wasm object"
    pos = 8
    sections = set()
    linking_version = None
    while pos < len(data):
        section = data[pos]
        size, start = read_u32(data, pos + 1)
        end = start + size
        assert end <= len(data), "truncated payload"
        payload = data[start:end]
        if section == 0:
            name_size, name_start = read_u32(payload, 0)
            name_end = name_start + name_size
            assert name_end <= len(payload), "truncated custom name"
            if payload[name_start:name_end] == b"linking":
                linking_version, _ = read_u32(payload, name_end)
        else:
            sections.add(section)
        pos = end
    assert linking_version == 2, "not a linking-v2 relocatable object"
    assert {1, 3, 10} <= sections, "missing type/function/code section"


def main():
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument("--compiler", required=True, type=Path)
    compiler = args.parse_args().compiler.resolve()
    with tempfile.TemporaryDirectory(prefix="cxc-wasm32-driver-") as location:
        cwd = Path(location)
        def run(*options):
            return subprocess.run([str(compiler), "--backend=native", *options], cwd=cwd,
                                  capture_output=True, text=True, timeout=30, check=False)
        for ext, source, standard in (("cpp", CPP, "c++23"), ("c", C, "c23")):
            name = f"layout.{ext}"
            (cwd / name).write_text(COMMON + source)
            mode = ("-ffreestanding",) if ext == "c" else ()
            for target in TARGETS:
                output = cwd / f"{target}.{ext}.o"
                defines = ("-DEXPECT_WASI=1",) if target == "wasm32-wasip1" else ()
                result = run(f"--target={target}", f"-std={standard}", *mode,
                             "-nostdinc", *defines, "-c", name, "-o", str(output))
                assert result.returncode == 0, (target, ext, result.stderr, result.stdout)
                check_object(output)
                print(f"{target}/{ext}: target macros + layout assertions + linking-v2 object pass")
                # Same source, impossible target-specific expectation. No valid object should be produced.
                wrong = cwd / f"wrong-{target}.{ext}.o"
                wrong_defines = () if defines else ("-DEXPECT_WASI=1",)
                result = run(f"--target={target}", f"-std={standard}", *mode,
                             "-nostdinc", *wrong_defines, "-c", name, "-o", str(wrong))
                assert result.returncode != 0 and not wrong.exists(), (target, ext, result.stdout)
                assert ("WASI target macro" in result.stderr or "WASI target macro" in result.stdout)
                print(f"{target}/{ext}: wrong target expectation rejected")
                if ext == "cpp":
                    unsupported = cwd / f"free-{target}.cpp.o"
                    result = run(f"--target={target}", f"-std={standard}", "-ffreestanding",
                                 "-nostdinc", *defines, "-c", name, "-o", str(unsupported))
                    assert result.returncode != 0 and not unsupported.exists()
                    assert "freestanding environment is supported only for C input" in result.stderr

if __name__ == "__main__":
    main()
