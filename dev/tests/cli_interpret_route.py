# SPDX-License-Identifier: Apache-2.0
"""Canonical interpret route, literal argument boundary and legacy protocol."""
import argparse
import json
import subprocess
import tempfile
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    compiler = str(parser.parse_args().compiler.resolve())
    with tempfile.TemporaryDirectory(prefix="cxc-interpret-route-") as directory:
        cwd = Path(directory)
        (cwd / "scalar.cpp").write_text("int add(int a, int b) { return a+b; }\n",
                                        encoding="utf8")
        (cwd / "args.c").write_text(
            "int main(int argc, char** argv) { "
            "return argc == 5 && argv[argc] == 0 && argv[1][0] == '-' "
            "&& argv[2][0] == 0 && argv[3][0] == '-' && argv[4][0] == 'x' ? 42 : -1; }\n",
            encoding="utf8")
        (cwd / "broken.cpp").write_text("not valid C++\n", encoding="utf8")

        def run(*args):
            return subprocess.run([compiler, *args], cwd=cwd, capture_output=True,
                                  text=True, timeout=40, check=False)

        def record(*args, success=True, schema="cxc.interpret.v1"):
            result = run(*args)
            assert (result.returncode == 0) is success, result.stderr or result.stdout
            doc = json.loads(result.stdout)
            assert doc["format"] == schema, doc
            if schema == "cxc.interpret.v1":
                assert doc["ok"] is success, doc
            return doc

        current = record("interpret", "--json", "-std=c++29", "scalar.cpp",
                         "--entry", "add", "--arg=i32:19", "--arg", "i32:23",
                         "--max-steps=1000")
        assert current["value"]==42 and current["type"]=="i32"
        for removed in ("--interpret","--mode=interpret","--execution-mode=interpret"):
            rejected=run(removed,"--json","scalar.cpp")
            assert rejected.returncode==2 and not json.loads(rejected.stdout)["ok"]
        invalid=run("interpret","--json","scalar.cpp","--interpret-entry=add")
        assert invalid.returncode!=0 and not json.loads(invalid.stdout)["ok"]
        literal = ["--json", "", "--", "x y"]
        current = record("interpret", "--json", "-std=c23", "args.c", "--", *literal)
        explicit = record("interpret","--json","-std=c23","args.c","--argv",
                          *["--program-arg="+item for item in literal])
        assert current["value"]==explicit["value"]==42 and current["argv"]==explicit["argv"]==["args.c",*literal]
        overridden = record("interpret", "--json", "args.c", "--program-name", "--",
                            "--argv", "--", *literal)
        assert overridden["value"] == 42 and overridden["argv"] == ["--", *literal]

        plan = record("plan", "interpret", "--json",  "broken.cpp",
                      "--", "--json", "", "--",
                      schema="cxc.interpret.plan.v1")
        assert "broken.cpp" in plan["frontendArgv"] and "--argv" not in plan["frontendArgv"]
        argv = plan["interpreterArgv"]
        assert argv[argv.index("--program-arg")+1] == "--json"
        extracted = [argv[i+1] for i,x in enumerate(argv[:-1]) if x == "--program-arg"]
        assert extracted == ["--json", "", "--"]
        value_plan = record("plan", "interpret", "--json",  "-D", "--",
                            "broken.cpp", schema="cxc.interpret.plan.v1")
        argv = value_plan["frontendArgv"]
        assert argv[argv.index("-D")+1] == "--"
        caps = record("interpret", "--version", "--json", schema="cxc.interpret.capabilities/1")
        assert caps["componentPresent"] is True
        for args in [("scalar.cpp", "--arg", "i32:1", "--"),
                     ("scalar.cpp", "--mode=compile"),
                     ("scalar.cpp", "--entry"), ("scalar.cpp", "-o", "bad.exe"),
                     ("scalar.cpp", "--max-steps=no"), ("scalar.cpp", "-c"),
                     ("scalar.cpp", "--program-name=z"),
                     ("scalar.cpp", "--", *(["x"] * 257))]:
            record("interpret", "--json", *args, success=False)
        assert not (cwd / "bad.exe").exists()
        for args in [("interpret", "--help"), ("help", "interpret")]:
            result = run(*args)
            assert result.returncode == 0 and "Usage: cxc interpret" in result.stdout
        assert {file.name for file in cwd.iterdir()} == {"scalar.cpp", "args.c", "broken.cpp"}


if __name__ == "__main__":
    main()
