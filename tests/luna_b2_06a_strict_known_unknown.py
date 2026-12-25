#!/usr/bin/env python3
"""Source-ready 06A Strict known/unknown controls; requires a real native CXC."""

import argparse
import subprocess
import tempfile
from pathlib import Path


CASES = {
    "known_safe": ("int main() { int value = 7; return value; }\n", True),
    "known_violation": ("int main() { int value; return value; }\n", False),
    "unknown_pointer": (
        "extern int read_external(const int*);\n"
        "int main() { int value = 7; return read_external(&value); }\n",
        None,
    ),
}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--cxc", required=True, help="real native/public CXC executable")
    args = parser.parse_args()
    cxc = Path(args.cxc)
    if not cxc.is_file():
        raise SystemExit(f"PENDING: native executable unavailable: {cxc}")

    with tempfile.TemporaryDirectory(prefix="luna-b2-06a-") as directory:
        root = Path(directory)
        for name, (source, expected_success) in CASES.items():
            source_path = root / f"{name}.cpp"
            report_path = root / f"{name}.jsonl"
            source_path.write_text(source, encoding="utf-8")
            result = subprocess.run(
                [str(cxc), "-std=c++23", "--strict", "-fsyntax-only",
                 f"-fcx-safety-report={report_path}", str(source_path)],
                capture_output=True, text=True, check=False,
            )
            if expected_success is not None and (result.returncode == 0) != expected_success:
                raise AssertionError(
                    f"{name}: unexpected compile status {result.returncode}\n"
                    f"stdout={result.stdout}\nstderr={result.stderr}"
                )
            print(f"{name}: exit={result.returncode} report={report_path.exists()}")


if __name__ == "__main__":
    main()
