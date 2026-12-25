# SPDX-License-Identifier: Apache-2.0
"""Run the native quickstart and argument-boundary guide in both languages.

The optional hosted SDK link/run example is intentionally not exercised here.
Pass an installed CXC driver with its compatible interpreter sidecar.
"""
import argparse
import json
import re
import shlex
import subprocess
import tempfile
from pathlib import Path


MANUAL = Path(__file__).resolve().parents[2] / "manual"


def blocks(page, language):
    return re.findall(r"^```" + language + r"\n(.*?)\n```$", page.read_text(),
                      re.MULTILINE | re.DOTALL)


def documented_commands(page, prefix):
    matches = [b for b in blocks(page, "bash") if b.startswith(prefix)]
    assert len(matches) == 1, (page, prefix)
    commands = [shlex.split(line) for line in matches[0].splitlines() if line]
    assert all(cmd[0] == "cxc" for cmd in commands), commands
    return commands


def verify_language(compiler, directory):
    quick = directory / "quickstart.mdx"
    guide = directory / "compiler-guide.mdx"
    snippets = blocks(quick, "cpp")
    assert len(snippets) == 2, (quick, snippets)
    with tempfile.TemporaryDirectory(prefix="cxc-manual-") as temp:
        cwd = Path(temp)
        (cwd / "answer.cpp").write_text(snippets[0] + "\n")
        (cwd / "scalar.cpp").write_text(snippets[1] + "\n")
        (cwd / "args.c").write_text(
            'int main(int argc, char** argv) { '
            'return argc == 5 && argv[argc] == 0 && argv[1][0] == \'-\' '
            '&& argv[2][0] == 0 && argv[3][0] == \'-\' '
            '&& argv[4][0] == \'x\' ? 42 : -1; }\n')

        def run(command):
            result = subprocess.run([compiler, *command[1:]], cwd=cwd,
                                    capture_output=True, text=True, timeout=30)
            assert result.returncode == 0, (command, result.stdout, result.stderr)
            return result.stdout

        version, plan, compile_ = documented_commands(quick, "cxc --version")
        assert version == ["cxc", "--version", "--json"]
        assert json.loads(run(version))["driver"] == "cxc"
        document = json.loads(run(plan))
        assert document["schema"] == "cxc.driver.v1"
        assert document["backend"] == "native"
        assert not (cwd / "answer.o").exists()
        run(compile_)
        assert (cwd / "answer.o").stat().st_size > 0

        lowir, facts = documented_commands(quick, "cxc emit lowir")
        run(lowir)
        assert (cwd / "answer.ir").stat().st_size > 0
        run(facts)
        assert json.loads((cwd / "facts.json").read_text())["format"] == "cxc.editor-facts.v1"

        scalar, = documented_commands(quick, "cxc interpret")
        result = json.loads(run(scalar))
        assert result["format"] == "cxc.interpret.v1" and result["ok"]
        assert result["type"] == "i32" and result["value"] == 42

        boundary, = documented_commands(guide, "cxc interpret")
        result = json.loads(run(boundary))
        assert result["format"] == "cxc.interpret.v1" and result["ok"]
        assert result["argv"] == ["args.c", "--json", "", "--", "x y"]
        assert result["value"] == 42


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    compiler = str(parser.parse_args().compiler.resolve())
    for directory in (MANUAL, MANUAL / "zh"):
        verify_language(compiler, directory)
        print(f"PASS: {directory.relative_to(MANUAL.parent)} native manual examples")


if __name__ == "__main__":
    main()
