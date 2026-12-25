#!/usr/bin/env python3
"""Source-ready ordinary lexer/driver contract fixture for Luna batch 2 03A."""
import argparse
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--compiler", required=True, type=Path)
    compiler = str(parser.parse_args().compiler.resolve())
    with TemporaryDirectory(prefix="luna-b2-03a-") as directory:
        root = Path(directory)
        (root / "good.cpp").write_text(
            '// ignored comment\n'
            'extern "C" int luna_value(int count) {\n'
            '  const char* label = "token";\n'
            '  return count + 7;\n'
            '}\n'
        )
        (root / "bad.cpp").write_text(
            'extern "C" int broken() { const char* label = "unterminated; }\n'
        )
        common = [compiler, "--backend=native", "--compile-device=cpu"]

        preprocessed = subprocess.run(
            common + ["-E", "-P", "good.cpp"],
            cwd=root, capture_output=True, text=True, timeout=30,
        )
        assert preprocessed.returncode == 0, preprocessed.stderr
        assert "luna_value" in preprocessed.stdout
        assert "ignored comment" not in preprocessed.stdout
        assert '"token"' in preprocessed.stdout

        positive = subprocess.run(
            common + ["-fsyntax-only", "good.cpp"],
            cwd=root, capture_output=True, text=True, timeout=30,
        )
        assert positive.returncode == 0, positive.stderr

        negative = subprocess.run(
            common + ["-fsyntax-only", "bad.cpp"],
            cwd=root, capture_output=True, text=True, timeout=30,
        )
        assert negative.returncode != 0
        assert negative.stderr
        print("LUNA_B2_03A_LEXER_DRIVER_SOURCE_READY")


if __name__ == "__main__":
    main()
