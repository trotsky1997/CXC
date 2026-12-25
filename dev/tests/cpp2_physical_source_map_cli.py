# SPDX-License-Identifier: Apache-2.0
"""Actual built-in Cpp2 physical map and native diagnostic prerequisite."""
import argparse
import re
import subprocess
import tempfile
from pathlib import Path


def run(command, cwd):
    return subprocess.run([str(x) for x in command], cwd=cwd, capture_output=True,
                          text=True, timeout=60)


def read_map(generated, source):
    mapfile = Path(str(generated) + ".cxmap")
    rows = []
    for line in mapfile.read_text(encoding="utf8").splitlines():
        assert re.fullmatch(r"[1-9][0-9]*\t[1-9][0-9]*", line), line
        rows.append(tuple(map(int,line.split("\t"))))
    assert rows and len(rows) == len({physical for physical, _ in rows})
    assert rows == sorted(rows)
    assert all(physical <= len(generated.read_text().splitlines())
               and original <= len(source.read_text().splitlines())
               for physical, original in rows)
    return dict(rows)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for field in ("cppfront", "compiler", "include", "runtime-include", "directory"):
        p.add_argument("--" + field, type=Path, required=True)
    args = p.parse_args()
    args.directory.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=args.directory.resolve(), prefix="cpp2-physical-map-") as tmp:
        cwd = Path(tmp)
        def translate(name, text):
            src = cwd / (name + ".cpp2")
            out = cwd / (name + ".cpp")
            src.write_text(text, encoding="utf8")
            result = run([args.cppfront.resolve(), src, "-output", out, "-cx-map"], cwd)
            return result, src, out

        translated, src, generated = translate("mapped",
            "// physical source line 1\n\n"
            "twice: (value: int) -> int = value * 2;\n\n"
            "main: () -> int = {\n"
            "    return missing_value;\n"
            "}\n")
        assert translated.returncode == 0, translated.stderr + translated.stdout
        mapping = read_map(generated, src)
        output = generated.read_text().splitlines()
        forward = [i for i,line in enumerate(output,1) if "twice(" in line]
        assert len(forward) >= 2 and all(mapping[i] == 3 for i in forward), (forward, mapping)
        # Synthetic support include must not be attributed to user source.
        support = [i for i,line in enumerate(output,1) if line.strip() == '#include "cpp2util.h"']
        assert support and all(i not in mapping for i in support), (support,mapping)
        bad = [i for i,line in enumerate(output,1) if "return missing_value" in line]
        assert len(bad) == 1 and mapping[bad[0]] == 6, (bad,mapping)
        check = run([args.compiler.resolve(), "--backend=native", "-std=c++29",
                     "-I", args.runtime_include.resolve(), "-include", "cx/cpp2_native_core.hpp",
                     "-I", args.include.resolve(), "-fsyntax-only", generated], cwd)
        assert check.returncode != 0, check.stdout
        pattern = re.escape(str(generated)) + r":(\d+):\d+:"
        located = re.search(pattern, check.stderr)
        assert located and mapping.get(int(located.group(1))) == 6, (check.stderr,mapping)

        # A source-level #line directive can be present in mixed mode, but
        # must not be interpreted as a physical-map original line number.
        result, physical_src, physical_generated = translate("directive",
           '#line 900 "foreign.cpp"\n'
           'answer: () -> int = 42;\n')
        assert result.returncode == 0, result.stdout + result.stderr
        physical_map = read_map(physical_generated, physical_src)
        answer_lines = [i for i,line in enumerate(physical_generated.read_text().splitlines(),1)
                        if "answer(" in line]
        assert answer_lines and all(physical_map[i]==2 for i in answer_lines), physical_map

        # A rejected source must not leave a consumable generated/map pair.
        invalid, _, impossible = translate("bad_syntax","n: namespace requires true = { }\n")
        assert invalid.returncode != 0, invalid.stdout
        assert not impossible.exists() and not Path(str(impossible)+".cxmap").exists()
    print("PASS Cpp2 physical source map, native negative diagnostic and failed translation artifacts")


if __name__ == "__main__":
    main()
