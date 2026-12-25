# SPDX-License-Identifier: Apache-2.0
"""Actual native driver plan and unavailable-companion boundaries.

This test deliberately copies the compiler alone to a private path: no
interpreter substitute is created and no execution success is expected.
"""
import argparse
import json
import shutil
import subprocess
import tempfile
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    opts = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="cxc-interpreter-boundary-") as tmp:
        root = Path(tmp)
        binary_dir = root / "bin"
        binary_dir.mkdir()
        compiler = binary_dir / opts.compiler.name
        shutil.copy2(opts.compiler.resolve(), compiler)
        work = root / "work"
        work.mkdir()

        def run(*args):
            result = subprocess.run([str(compiler), *args], cwd=work,
                                    capture_output=True, text=True, timeout=30)
            assert result.stdout, result.stderr
            doc = json.loads(result.stdout)
            return result, doc

        def failure(*args, text):
            result, doc = run(*args)
            assert result.returncode != 0, doc
            assert doc["format"] == "cxc.interpret.v1" and doc["ok"] is False, doc
            assert doc["mode"] == "interpret" and doc["error"]["code"] == "invocation", doc
            assert text in doc["error"]["message"].lower(), doc
            assert "value" not in doc and doc["error"]["location"] is None, doc

        result, caps = run("interpret", "--version", "--json")
        assert result.returncode == 0 and caps["format"] == "cxc.interpret.capabilities/1"
        assert caps["componentPresent"] is False and caps["machineCode"] is False
        assert not caps["namedModules"] and not caps["fullCppSemantics"]

        budgets = ["--max-steps","17","--max-depth","3","--max-memory","8192",
                   "--max-objects","9","--max-output","0","--max-input","0"]
        # Missing inputs and absent sidecar are deliberate: a plan must not
        # lower, read, execute, or validate these source paths.
        result, plan = run("interpret", "--json", "--print-plan", *budgets,
                           "-I", "search.cpp", "a.cpp", "b.cpp")
        assert result.returncode == 0 and plan["format"] == "cxc.interpret.plan.v1"
        assert plan["sourceCount"] == 2 and plan["language"] == "c++"
        assert plan["machineCode"] is False and plan["interpreterArgv"][1:13] == budgets
        assert plan["interpreterArgv"][-2:] == ["<temporary>/program-0.lowir","<temporary>/program-1.lowir"]
        commands = plan["frontendCommands"]
        assert [command["source"] for command in commands] == ["a.cpp","b.cpp"]
        for index, command in enumerate(commands):
            argv = command["argv"]
            assert argv[argv.index("-I")+1] == "search.cpp"
            assert commands[1-index]["source"] not in argv
            assert argv[-3:] == ["--emit-lowir","-o",command["lowir"]]
        assert plan["frontendArgv"] == commands[0]["argv"]

        for inputs, text in [
            (["a.cpp","b.c"], "mixed"),
            (["a.cpp","a.cpp"], "duplicate"),
            (["a.cpp","-o","never.o"], "override"),
            (["a.cpp","@args.rsp"], "response"),
            (["--compile-device=gpu","a.cpp"], "cpu"),
            (["--max-memory","not-a-number","a.cpp"], "budget"),
        ]:
            failure("interpret", "--json", "--print-plan", *inputs, text=text)
        (work/"answer.cpp").write_text("int main() { return 42; }\n")
        failure("interpret", "--json", "answer.cpp", text="not installed beside")
        assert {item.name for item in work.iterdir()} == {"answer.cpp"}
    print("PASS actual CXC interpreter plan and absent-companion boundaries")


if __name__ == "__main__":
    main()
