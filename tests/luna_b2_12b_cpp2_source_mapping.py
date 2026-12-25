#!/usr/bin/env python3
"""Compile-only Cpp2 physical source-map and diagnostic-offset fixture."""
import argparse
import re
import subprocess
import tempfile
from pathlib import Path


def run(command, cwd):
    return subprocess.run([str(item) for item in command], cwd=cwd,
                          capture_output=True, text=True, timeout=60)


def read_map(generated, source):
    mapfile = Path(str(generated) + ".cxmap")
    rows = [tuple(map(int, line.split("\t")))
            for line in mapfile.read_text(encoding="utf8").splitlines()]
    assert rows and rows == sorted(rows)
    assert len(rows) == len({physical for physical, _ in rows})
    source_lines = len(source.read_text(encoding="utf8").splitlines())
    generated_lines = len(generated.read_text(encoding="utf8").splitlines())
    assert all(0 < physical <= generated_lines and 0 < original <= source_lines
               for physical, original in rows)
    return dict(rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("cppfront", "compiler", "include", "runtime-include", "directory"):
        parser.add_argument("--" + name, type=Path, required=True)
    args = parser.parse_args()
    args.directory.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=args.directory.resolve(), prefix="luna-12b-") as temp:
        cwd = Path(temp)

        def translate(name, text):
            source = cwd / (name + ".cpp2")
            generated = cwd / (name + ".cpp")
            source.write_text(text, encoding="utf8")
            result = run([args.cppfront.resolve(), source, "-output", generated,
                          "-cx-map"], cwd)
            return result, source, generated

        result, source, generated = translate(
            "mapped", "// physical source line 1\n\n"
            "twice: (value: int) -> int = value * 2;\n\n"
            "main: () -> int = {\n    return missing_value;\n}\n")
        assert result.returncode == 0, result.stderr + result.stdout
        mapping = read_map(generated, source)
        output = generated.read_text(encoding="utf8").splitlines()
        repeated = [line for line, text in enumerate(output, 1) if "twice(" in text]
        assert len(repeated) >= 2 and all(mapping[line] == 3 for line in repeated)
        support = [line for line, text in enumerate(output, 1)
                   if text.strip() == '#include "cpp2util.h"']
        assert support and all(line not in mapping for line in support)
        bad_line = next(line for line, text in enumerate(output, 1)
                        if "return missing_value" in text)
        assert mapping[bad_line] == 6

        check = run([args.compiler.resolve(), "--backend=native", "-std=c++29",
                     "-I", args.runtime_include.resolve(), "-include",
                     "cx/cpp2_native_core.hpp", "-I", args.include.resolve(),
                     "-fsyntax-only", generated], cwd)
        assert check.returncode != 0
        located = re.search(re.escape(str(generated)) + r":(\d+):\d+:", check.stderr)
        assert located and mapping.get(int(located.group(1))) == 6, check.stderr

        result, source, generated = translate(
            "directive", '#line 900 "foreign.cpp"\nanswer: () -> int = 42;\n')
        assert result.returncode == 0, result.stderr + result.stdout
        mapping = read_map(generated, source)
        answer = [line for line, text in enumerate(
            generated.read_text(encoding="utf8").splitlines(), 1) if "answer(" in text]
        assert answer and all(mapping[line] == 2 for line in answer)

        result, _, generated = translate("invalid", "n: namespace requires true = { }\n")
        assert result.returncode != 0
        assert not generated.exists() and not Path(str(generated) + ".cxmap").exists()

    print("PASS Cpp2 physical source-map offsets and compile-only diagnostic fixture")


if __name__ == "__main__":
    main()
