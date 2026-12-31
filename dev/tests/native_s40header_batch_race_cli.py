#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Mutate inputs of a finished group while later rows are still being built."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import time

from native_s40_check import NativeCheck, require


def race(check, mode, change):
    case = check.work / (mode + "-" + change)
    case.mkdir()
    early, late = case / "early", case / "late"
    early.mkdir()
    late.mkdir()
    common = late / "selected.hpp"
    suffix = case / "tail.hpp"
    common.write_text("constexpr int number = 42;\n")
    suffix.write_text("constexpr int extra = 7;\n")
    (case / "a.hpp").write_text("#include <selected.hpp>\nstruct A { int x; };\n")
    (case / "z.hpp").write_text("template<int I> struct B { static constexpr int x = I; };\n")
    files = [case / f"row{i}.cpp" for i in range(12)]
    for i, source in enumerate(files):
        if i < 2:
            source.write_text('#include "a.hpp"\n#include "tail.hpp"\n'
                              f'int read{i}() {{ return number + extra + {i}; }}\n')
        else:
            source.write_text('#include "z.hpp"\n' + "".join(
                f"int f{i}_{j}() {{ return B<{j}>::x; }}\n" for j in range(100)))
    batch = case / "batch"
    target = {"replace": common, "missing": early / common.name,
              "suffix": suffix, "source": files[0]}[change]
    original = common if change == "missing" else target
    stat = original.stat()
    update = case / "update"
    content = original.read_bytes().replace(b"42;", b"43;").replace(b"7;", b"8;").replace(b"+ 0;", b"+ 9;")
    require(content != original.read_bytes() and len(content) == stat.st_size, change)
    update.write_bytes(content)
    os.utime(update, ns=(stat.st_atime_ns, stat.st_mtime_ns))
    cmd = [*check.base, "-I" + str(early), "-I" + str(late), "--native-header-batch=" + str(batch),
           "-c" if mode == "compile" else "-fsyntax-only", *map(str, files)]
    # Two rows in the first lexical group. Even if a transaction placeholder
    # exists before its complete contents, wait for writes from the next group.
    threshold = 3 * (4 if mode == "compile" else 2)
    with (case / "stderr").open("wb") as err, (case / "stdout").open("wb") as out:
        child = subprocess.Popen(cmd, cwd=case, env=check.env, stdout=out, stderr=err)
        start = time.monotonic()
        seen = 0
        try:
            while child.poll() is None and time.monotonic() - start < 40:
                try:
                    seen = sum(file.stat().st_size > 0 for file in batch.glob(".cxc-output-*/payload"))
                except FileNotFoundError:
                    continue
                if seen >= threshold:
                    update.replace(target)
                    break
                time.sleep(0.001)
            code = child.wait(timeout=40)
        finally:
            if child.poll() is None:
                child.kill()
                child.wait()
    err = (case / "stderr").read_text()
    report = dict(argv=cmd, code=code, observed=seen, threshold=threshold,
                  files=sorted(p.name for p in batch.iterdir()), stderr=err)
    (case / "report.json").write_text(json.dumps(report) + "\n")
    require(seen >= threshold and not update.exists(), f"no mutation window for {case.name}")
    require(code == 1 and not report["files"] and "inputs changed" in err, report)
    print(case.name, "rejected", seen, "staged outputs", flush=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, edition=29)
    for mode in ("compile", "analysis"):
        for change in ("replace", "missing", "suffix", "source"):
            race(check, mode, change)
    print("S40HEADER_BATCH_RACE_PASS")


if __name__ == "__main__":
    main()
