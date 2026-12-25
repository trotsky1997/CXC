# SPDX-License-Identifier: Apache-2.0
"""Positive hosted Strict report prerequisite; compile-only, no execution."""
import argparse
import json
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    args = parser.parse_args()
    compiler = args.compiler.resolve()
    with TemporaryDirectory(prefix="cxc-hosted-strict-") as tmp:
        root = Path(tmp)
        def run(*flags):
            command = [str(compiler), *flags]
            p = subprocess.run(command, cwd=root, capture_output=True, text=True, timeout=60)
            print(json.dumps(dict(argv=command, exit=p.returncode,
                                  stdout=p.stdout, stderr=p.stderr)), flush=True)
            return p
        version = run("--backend=gcc", "--version", "--json")
        assert version.returncode == 0, "hosted driver unavailable"
        v = json.loads(version.stdout)
        assert v["backend"] == "gcc" and v["gnuDriver"] and v["available"] is True, v
        assert v["safetyFrontend"] == "cxc.safety.v1", v
        source = "int main() { int value = 7; return value; }\n"
        (root / "known_safe.cpp").write_text(source)
        result = run("--backend=gcc", "-std=c++23", "--strict", "-fsyntax-only",
                     "--safety-report=known_safe.jsonl", "known_safe.cpp")
        assert result.returncode == 0, result.stderr
        report = (root / "known_safe.jsonl").read_text()
        print("actual report:", report, flush=True)
        events = [json.loads(line) for line in report.splitlines()]
        assert events[0]["kind"] == "policy" and events[0]["version"] == 1, events
        assert events[0]["mode"] == 1 and events[0]["portable"] is False, events
        assert events[-1]["kind"] == "summary" and events[-1]["functions"] >= 1, events
        assert events[-1]["errors"] == 0 and events[-1]["unsafe"] == 0, events
        assert not any(e["kind"] == "diagnostic" for e in events), events
        assert {p.name for p in root.iterdir()} == {"known_safe.cpp", "known_safe.jsonl"}
        assert (root / "known_safe.cpp").read_text() == source
        print("HOSTED_STRICT_KNOWN_SAFE_CLI_PASS")


if __name__ == "__main__":
    main()
