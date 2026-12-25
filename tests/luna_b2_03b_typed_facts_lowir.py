"""Source-ready native contract probe for CXC typed compile facts.

Requires a real native CXC executable; this test never substitutes a mock.
"""
import argparse
import json
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--compiler", required=True, type=Path)
    compiler = parser.parse_args().compiler.resolve()
    with TemporaryDirectory() as directory:
        root = Path(directory)
        good = root / "good.cpp"
        bad = root / "bad.cpp"
        facts = root / "good.facts.json"
        good.write_text("int answer() { return 42; }\n", encoding="utf-8")
        bad.write_text("int broken() { return missing_name; }\n", encoding="utf-8")

        command = [str(compiler), "--backend=native", "--compile-device=cpu",
                   "-fsyntax-only", "--compile-facts", str(facts), str(good)]
        positive = subprocess.run(command, cwd=root, capture_output=True,
                                  timeout=30)
        assert positive.returncode == 0, positive.stderr
        observed = json.loads(facts.read_text(encoding="utf-8"))
        assert observed["factsSchema"] == "cxc.lowir-facts.v1", observed
        assert any(row.get("name") == "answer"
                   for row in observed.get("functions", [])), observed

        negative = subprocess.run(
            [str(compiler), "--backend=native", "--compile-device=cpu",
             "-fsyntax-only", "--compile-facts", str(root / "bad.facts.json"),
             str(bad)], cwd=root, capture_output=True, timeout=30)
        assert negative.returncode != 0, negative
        assert not (root / "bad.facts.json").exists(), negative
        print("LUNA_B2_03B_TYPED_FACTS_LOWERIR_PENDING_NATIVE_PASS")


if __name__ == "__main__":
    main()
