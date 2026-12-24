# SPDX-License-Identifier: Apache-2.0
"""Exercise narrow raw strings through the actual REPL command."""
import argparse
import json
from pathlib import Path
import subprocess


def run(executable, *arguments, source=None):
    process = subprocess.run([str(executable), "--jsonl", *arguments],
                             input=source, text=True, encoding="utf-8",
                             capture_output=True, timeout=20, check=False)
    return process, [json.loads(line) for line in process.stdout.splitlines() if line]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--repl", type=Path, required=True)
    executable = parser.parse_args().repl

    process, records = run(executable, "--eval", 'R"tag(line 1;\n"\\line 2)tag"')
    assert process.returncode == 0 and records[-1]["value"] == 'line 1;\n"\\line 2', (process.stderr, records)

    process, records = run(executable, "--eval", 'R"(one)" " two"')
    assert process.returncode == 0 and records[-1]["value"] == "one two", (process.stderr, records)

    script = 'std::string s = R"tag(first;\n/* not a comment */ }\nlast)tag";\ns;\n'
    process, records = run(executable, "--script", "-", source=script)
    assert process.returncode == 0 and all(row["ok"] for row in records), (process.stderr, records)
    assert records[-1]["value"] == "first;\n/* not a comment */ }\nlast", records

    process, records = run(executable, "--eval", 'R"tag(unfinished)wrong"')
    assert process.returncode != 0 and any(not row["ok"] for row in records), (process.stderr, records)


if __name__ == "__main__":
    main()
