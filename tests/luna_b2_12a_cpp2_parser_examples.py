#!/usr/bin/env python3
"""Source-ready syntax contract for the existing C++ parser driver path."""

import argparse
import pathlib
import subprocess
import tempfile


POSITIVE = """\
template<class T> struct Box { T value; };
int choose(int input) {
  if (int value = input; value > 0)
    return value;
  return 0;
}
"""

NEGATIVE = """\
int malformed(int input) {
  if (input > 0) return input
  return 0;
}
"""


def check(compiler: pathlib.Path) -> None:
    compiler = compiler.resolve(strict=True)
    with tempfile.TemporaryDirectory(prefix="luna-b2-12a-") as directory:
        root = pathlib.Path(directory)
        good = root / "positive.cpp"
        bad = root / "negative.cpp"
        good.write_text(POSITIVE)
        bad.write_text(NEGATIVE)

        positive = subprocess.run(
            [str(compiler), "-fsyntax-only", str(good)],
            text=True,
            capture_output=True,
            check=False,
        )
        assert positive.returncode == 0, positive.stderr

        negative = subprocess.run(
            [str(compiler), "-fsyntax-only", str(bad)],
            text=True,
            capture_output=True,
            check=False,
        )
        assert negative.returncode != 0
        assert negative.stderr


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--compiler", type=pathlib.Path, required=True)
    check(parser.parse_args().compiler)


if __name__ == "__main__":
    main()
