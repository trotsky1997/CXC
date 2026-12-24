# SPDX-License-Identifier: Apache-2.0
"""Exercise scalar list initialization through the real CXC REPL."""
import argparse
import json
import subprocess
from pathlib import Path


def run(repl, script):
    process = subprocess.run([str(repl), "--jsonl", "--script", "-"], input=script,
                             text=True, capture_output=True, timeout=20)
    records = [json.loads(row) for row in process.stdout.splitlines() if row]
    return process, records


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--repl", type=Path, required=True)
    repl = parser.parse_args().repl.resolve()
    process, rows = run(repl, """
int add(int x) { constexpr int k{4}; int sum{x + k}; return sum; }
int value{add(9)};
const int next = {(value + 1)};
int zero{};
value + next + zero
""")
    assert process.returncode == 0 and all(row["ok"] for row in rows), (process.stderr, rows)
    assert rows[-1]["value"] == 27, rows
    process, rows = run(repl, "int invalid{3.5};\n")
    assert process.returncode != 0 and any(not row["ok"] for row in rows), (process.stderr, rows)


if __name__ == "__main__":
    main()
