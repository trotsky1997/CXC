#!/usr/bin/env python3
"""Source-ready, compile-only boundary fixture for Luna batch 2 / 06B."""

from pathlib import Path
import argparse
import shutil
import subprocess
import sys
import tempfile


POSITIVE = """#include <cstdint>
constexpr std::uint32_t evidence_value() { return 42u; }
static_assert(evidence_value() == 42u);
int luna_positive() { return static_cast<int>(evidence_value()); }
"""

NEGATIVE = """#include <cstdint>
int luna_negative() {
  std::uint32_t value = 7u
  return static_cast<int>(value);
}
"""


def compile_only(compiler: Path, source: Path, output: Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [str(compiler), "-c", str(source), "-o", str(output)],
        text=True,
        capture_output=True,
        check=False,
    )


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--compiler", type=Path, default=Path("dev/cppgm"))
    args = parser.parse_args()
    compiler = args.compiler.resolve()
    if not compiler.is_file() or not shutil.which(str(compiler)):
        print(f"PENDING: real native compiler is unavailable: {compiler}")
        return 2

    with tempfile.TemporaryDirectory(prefix="luna-b2-06b-") as directory:
        root = Path(directory)
        positive = root / "positive.cpp"
        negative = root / "negative.cpp"
        object_file = root / "positive.o"
        positive.write_text(POSITIVE)
        negative.write_text(NEGATIVE)

        accepted = compile_only(compiler, positive, object_file)
        assert accepted.returncode == 0, accepted.stderr
        assert object_file.is_file() and object_file.stat().st_size > 0

        rejected = compile_only(compiler, negative, root / "negative.o")
        assert rejected.returncode != 0, "negative control was accepted"

    print("compile-only positive object exists; negative control rejected")
    return 0


if __name__ == "__main__":
    sys.exit(main())
