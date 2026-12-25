# SPDX-License-Identifier: Apache-2.0
"""Actual native emitter canonical/legacy route and output ownership tests."""
import argparse
import json
import subprocess
import tempfile
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    compiler = str(parser.parse_args().compiler.resolve())
    with tempfile.TemporaryDirectory(prefix="cxc-emit-") as directory:
        cwd = Path(directory)
        (cwd / "good.cpp").write_text("int twice(int n) { return n*2; }\n"
                                    "int main() { return twice(21); }\n", encoding="utf8")
        (cwd / "bad.cpp").write_text("int f( {\n", encoding="utf8")

        def run(*args):
            return subprocess.run([compiler, *args], cwd=cwd, capture_output=True,
                                  timeout=30, check=False)

        for kind in ("ast", "types", "semantics", "editor-facts", "lowir"):
            new = run("emit", kind, "--backend=native", "good.cpp", "-o", "new.out")
            old = run("--emit-" + kind, "--backend=native", "good.cpp", "-o", "old.out")
            if kind in ("ast", "types", "semantics"):
                assert new.returncode == 0 and (cwd / "new.out").stat().st_size
                assert old.returncode != 0 and not (cwd / "old.out").exists()
                assert run("emit", kind, "bad.cpp", "-o", "bad.new").returncode != 0
                continue
            assert new.returncode == old.returncode == 0, (kind, new, old)
            actual = (cwd / "new.out").read_bytes()
            expected = (cwd / "old.out").read_bytes()
            assert actual and actual == expected, kind
            assert new.stdout == old.stdout, kind
            new = run("emit", kind, "bad.cpp", "-o", "bad.new")
            old = run("--emit-" + kind, "bad.cpp", "-o", "bad.old")
            assert new.returncode == old.returncode != 0, (kind, new, old)

        plain = run("emit", "editor-facts", "good.cpp")
        legacy = run("--emit-editor-facts", "good.cpp")
        assert plain.returncode == legacy.returncode == 0
        assert json.loads(plain.stdout) == json.loads(legacy.stdout)
        assert json.loads(plain.stdout)["format"] == "cxc.editor-facts.v1"
        explicit = run("emit", "editor-facts", "good.cpp", "-o", "-")
        assert explicit.returncode == 0 and explicit.stdout == plain.stdout

        new = run("emit", "editor-facts", "good.cpp", "--json")
        old = run("--emit-editor-facts", "good.cpp", "--json")
        assert new.returncode == old.returncode == 0
        envelope = json.loads(new.stdout)
        assert envelope == json.loads(old.stdout)
        assert envelope["schema"] == "cxc.compile.v1"
        assert json.loads(envelope["stdout"])["format"] == "cxc.editor-facts.v1"

        # Native cppgm used to strip emit-shaped tokens regardless of role.
        named = run("emit", "ast", "good.cpp", "-o", "--emit-types")
        assert named.returncode == 0, named.stderr
        assert (cwd / "--emit-types").read_bytes()
        ordinary = run("--backend=native", "-c", "good.cpp", "-o", "--emit-ast")
        assert ordinary.returncode == 0, ordinary.stderr
        assert (cwd / "--emit-ast").read_bytes().startswith(b"\x7fELF")
        plan = run("emit", "ast", "--print-plan", "good.cpp",
                   "-Xlinker", "--emit-lowir", "-o", "--emit-semantics", "--json")
        assert plan.returncode == 0, plan.stderr
        argv = json.loads(plan.stdout)["argv"]
        assert argv[-4:] == ["-Xlinker", "--emit-lowir", "-o", "--emit-semantics"]
        terminal = run("emit", "ast", "--print-plan", "good.cpp", "--", "--emit-types")
        assert terminal.returncode == 0 and b'"--emit-types"' in terminal.stdout

        for args in [(), ("unknown",), ("ast", "good.cpp", "-c"),
                     ("ast", "good.cpp", "--emit-types"),
                     ("ast", "good.cpp", "--interpret")]:
            result = run("emit", *args)
            assert result.returncode != 0 and result.stderr, (args, result)
        invalid = run("emit", "unknown", "--json")
        doc = json.loads(invalid.stdout)
        assert invalid.returncode != 0 and doc["schema"] == "cxc.compile.v1" and not doc["ok"]

        for args in [("emit", "--help"), ("help", "emit"), ("emit", "lowir", "--help")]:
            result = run(*args)
            assert result.returncode == 0 and b"editor-facts" in result.stdout
            assert b"Usage: cxc emit" in result.stdout


if __name__ == "__main__":
    main()
