# SPDX-License-Identifier: Apache-2.0
"""Actual CXC CLI route and argument-value ownership regression."""
import argparse
import json
import subprocess
import tempfile
from pathlib import Path


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler", required=True, type=Path)
    opts = p.parse_args()
    compiler = str(opts.compiler.resolve())
    with tempfile.TemporaryDirectory(prefix="cxc-plan-") as tmp:
        cwd = Path(tmp)
        (cwd / "good.cpp").write_text("int main() { return 0; }\n", encoding="utf8")

        def run(*args):
            return subprocess.run([compiler, *args], cwd=cwd, capture_output=True,
                                  text=True, timeout=30, check=False)

        def plan(*args):
            result = run("plan", "--backend=native", *args, "--json")
            assert result.returncode == 0, result.stderr or result.stdout
            doc = json.loads(result.stdout)
            assert doc["schema"] == "cxc.driver.v1"
            return doc

        args = ("-c", "good.cpp", "-o", "never.o")
        canonical = plan(*args)
        legacy = run("--print-plan", "--backend=native", *args, "--json")
        assert legacy.returncode == 2 and not json.loads(legacy.stdout)["ok"]
        assert not (cwd / "never.o").exists()

        for spelling in ("--plan","--print-config","--print-plan"):
            rejected = run(spelling,"--backend=native","-c","good.cpp","-o","untouched","--json")
            assert rejected.returncode == 2 and not json.loads(rejected.stdout)["ok"]
            assert not (cwd/"untouched").exists()
        assert run("plan","repl","--json").returncode == 2
        assert "Usage: cxc plan" in run("help","plan").stdout
        assert "Usage: cxc plan" in run("plan","--help").stdout

        # Value tokens that look like top-level flags stay opaque.
        forwarded = plan("good.cpp", "-Xlinker", "--json", "-lfirst", "-lsecond",
                         "-o", "--json")["argv"]
        expected_tail = ["good.cpp", "-Xlinker", "--json", "-lfirst",
                         "-lsecond", "-o", "--json"]
        assert forwarded[-len(expected_tail):] == expected_tail, forwarded
        assert not (cwd / "--json").exists()
        compiled = run("--backend=native", "-c", "good.cpp", "-o", "--json")
        assert compiled.returncode == 0, compiled.stderr or compiled.stdout
        assert (cwd / "--json").is_file()
        assert not compiled.stdout.startswith('{"schema":"cxc.compile.v1"')

        for options in [("-o",), ("-Xlinker",), ("--backend=bogus",)]:
            rejected = run("plan", *options)
            assert rejected.returncode != 0, rejected.stdout
            assert rejected.stderr, rejected
        rejected = run("plan", "-o")
        assert "missing value for -o" in rejected.stderr

        # This must stay a query even when the underlying action is interpret.
        # A malformed actual source would fail interpretation or compilation.
        (cwd / "broken.cpp").write_text("not valid C++\n", encoding="utf8")
        result = run("plan", "interpret", "--backend=native", "broken.cpp", "--json")
        assert result.returncode == 0, result.stderr or result.stdout
        interp = json.loads(result.stdout)
        assert interp["format"] == "cxc.interpret.plan.v1"
        assert "broken.cpp" in interp["frontendArgv"]
        assert not (cwd / "broken.o").exists()
        assert plan("--safety=legacy", "good.cpp")["safety"] == "legacy"
        assert run("plan", "--safety=invalid", "good.cpp").returncode != 0

        # The route keyword is only reserved as the first token.
        named = plan("-x", "c++", "./plan", "-o", "never.o")
        assert "./plan" in named["argv"]
        assert not (cwd / "never.o").exists()

if __name__ == "__main__":
    main()
