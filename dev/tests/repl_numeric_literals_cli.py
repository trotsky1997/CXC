# SPDX-License-Identifier: Apache-2.0
"""Exercise binary literals and digit separators through the real CXC REPL."""

import argparse
import json
from pathlib import Path
import subprocess


def invoke(executable, arguments, source=None):
    result = subprocess.run([str(executable), "--jsonl", *arguments],
                            input=source, capture_output=True, text=True, encoding="utf-8", timeout=20)
    records = [json.loads(line) for line in result.stdout.splitlines() if line]
    return result, records


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repl", type=Path, required=True)
    executable = parser.parse_args().repl.resolve()

    result, records = invoke(executable, ["--eval", "0b10'10 + 0x2'0"])
    assert result.returncode == 0 and records[-1]["value"] == 42, (result.stderr, records)

    script = """const int thousand = 1'000;
const int mixed = 0b10'10 + 0x2'0;
double fraction = 1.2'5e0'1;
std::string message = "apostrophe ' stays quoted";
fraction;
thousand + mixed;
"""
    result, records = invoke(executable, ["--script", "-"], script)
    assert result.returncode == 0 and all(row["ok"] for row in records), (result.stderr, records)
    values = [row["value"] for row in records if isinstance(row.get("value"), (int, float))]
    assert values[-2:] == [12.5, 1042], values

    result, records = invoke(executable, ["--eval", "0b10'2"])
    assert result.returncode != 0 and any(not row["ok"] for row in records), (result.stderr, records)


if __name__ == "__main__":
    main()
