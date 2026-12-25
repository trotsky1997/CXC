# SPDX-License-Identifier: Apache-2.0
"""Canonical compile/link facts are actual native sidecar producers, not emit actions."""
import argparse
import json
import platform
import subprocess
import tempfile
from pathlib import Path


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler", required=True, type=Path)
    p.add_argument("--cc", required=True, type=Path)
    args = p.parse_args()
    cxc, cc = (str(path.resolve()) for path in (args.compiler, args.cc))
    with tempfile.TemporaryDirectory(prefix="cxc-facts-alias-") as directory:
        cwd = Path(directory)
        source = cwd / "source.cpp"
        original = "int main() { int n = 42; return n; }\n"
        source.write_text(original, encoding="utf8")
        def run(*argv, success=True):
            flags = ["--backend=native", "--compile-device=cpu"]
            command = [cxc, *argv[:2], *flags, *argv[2:]] if argv[:1]==("emit",) else [cxc, "plan", *flags, *argv[1:]] if argv[:1]==("plan",) else [cxc,"interpret",*flags,*argv[1:]] if argv[:1]==("interpret",) else [cxc, *flags, *argv]
            result = subprocess.run(command,
                                    cwd=cwd, capture_output=True, text=True, timeout=60)
            assert (result.returncode == 0) is success, (argv, result)
            return result
        def facts(file):
            return json.loads((cwd / file).read_text(encoding="utf8"))

        old = run("-fsyntax-only", "--emit-compile-facts=old.json", "source.cpp", "--json", success=False)
        new = run("-fsyntax-only", "--compile-facts", "new.json", "source.cpp", "--json")
        assert json.loads(old.stdout)["schema"] == json.loads(new.stdout)["schema"] == "cxc.compile.v1"
        assert not json.loads(old.stdout)["ok"] and not (cwd/"old.json").exists()
        for path in ["new.json"]:
            report = facts(path)
            assert report["factsSchema"] == "cxc.lowir-facts.v1" and report["requested"] == "cpu"
            assert any(row["name"] == "main" for row in report["functions"])
        run("-c", "--compile-facts=object.json", "source.cpp", "-o", "source.o")
        assert (cwd / "source.o").read_bytes().startswith(b"\x7fELF")
        assert facts("object.json")["factsSchema"] == "cxc.lowir-facts.v1"
        run("-S", "--compile-facts", "assembly.json", "source.cpp", "-o", "source.s")
        assert (cwd / "source.s").stat().st_size > 0 and facts("assembly.json")["factsSchema"] == "cxc.lowir-facts.v1"
        literal = run("-fsyntax-only", "--compile-facts", "--json", "source.cpp")
        assert facts("--json")["factsSchema"] == "cxc.lowir-facts.v1"
        assert not literal.stdout.startswith('{"schema":"cxc.compile.v1"')
        run("-c", "source.cpp", "-o", "--compile-facts")
        assert (cwd / "--compile-facts").read_bytes().startswith(b"\x7fELF")

        new = run("plan", "-c", "--compile-facts", "plan.json", "source.cpp", "-o", "plan.o", "--json")
        old = run("plan", "-c", "--emit-compile-facts=plan.json", "source.cpp", "-o", "plan.o", "--json", success=False)
        assert json.loads(new.stdout)["schema"]=="cxc.driver.v1" and json.loads(old.stdout)["schema"]=="cxc.error.v1"
        assert not (cwd / "plan.json").exists() and not (cwd / "plan.o").exists()

        for argv in [
            ("-fsyntax-only", "source.cpp", "--compile-facts"),
            ("-fsyntax-only", "source.cpp", "--compile-facts="),
            ("-fsyntax-only", "source.cpp", "--compile-facts", "-"),
            ("-fsyntax-only", "source.cpp", "--compile-facts", "a.json", "--emit-compile-facts=b.json"),
            ("-E", "source.cpp", "--compile-facts", "bad.json"),
            ("emit", "ast", "source.cpp", "-o", "bad.ast", "--compile-facts", "bad.json"),
            ("interpret", "source.cpp", "--compile-facts", "bad.json"),
            ("-c", "source.cpp", "-o", "collision.o", "--compile-facts", "./collision.o"),
            ("-c", "source.cpp", "--compile-facts", "source.cpp", "-o", "collision.o"),
            ("-c", "source.cpp", "-MD", "-MF", "dep.json", "--compile-facts", "./dep.json"),
            ("-c", "source.cpp", "-MD", "--compile-facts", "./source.d"),
        ]:
            run(*argv, success=False)
        assert source.read_text(encoding="utf8") == original
        for path in ["bad.ast", "bad.json", "collision.o", "dep.json", "source.d", "a.json", "b.json"]:
            assert not (cwd / path).exists(), path
        bad = run("-c", "source.cpp", "-o", "bad.json", "--compile-facts", "bad.json", "--json", success=False)
        envelope = json.loads(bad.stdout)
        assert envelope["schema"] == "cxc.compile.v1" and not envelope["ok"] and envelope["exitCode"] == bad.returncode

        # Actual freestanding x86-64 internal linker, with ordinary exit code.
        # No GPU runtime or hosted library required.
        assert platform.system() == "Linux" and platform.machine().lower() in ("x86_64", "amd64")
        asm = cwd / "start.s"
        asm.write_text(".text\n.globl _start\n_start:\n mov $42,%edi\n mov $60,%eax\n syscall\n"
                       ".section .note.GNU-stack,\"\",@progbits\n", encoding="ascii")
        subprocess.run([cc, "-c", str(asm), "-o", "start.o"], cwd=cwd, check=True, timeout=30)
        link = ("--internal-link", "-nostdlib", "start.o")
        new = run(*link, "--link-facts", "link.json", "-o", "app", "--json")
        old = run(*link, "--emit-link-facts=link-old.json", "-o", "app-old", "--json", success=False)
        assert json.loads(new.stdout)["schema"] == json.loads(old.stdout)["schema"] == "cxc.compile.v1"
        assert not json.loads(old.stdout)["ok"] and not (cwd/"link-old.json").exists() and not (cwd/"app-old").exists()
        for name in ["link.json"]:
            report = facts(name)
            assert report["schema"] == "cxc.native-link-facts.v1" and report["requested"] == "cpu"
        for name in ["app"]:
            executable = subprocess.run([str(cwd / name)], cwd=cwd, timeout=10)
            assert executable.returncode == 42
        start_before = (cwd / "start.o").read_bytes()
        run(*link, "--link-facts", "same", "-o", "./same", success=False)
        run(*link, "--link-facts", "start.o", "-o", "bad-link", success=False)
        run("-c", "source.cpp", "--link-facts", "bad-link.json", "-o", "bad-link.o", success=False)
        assert (cwd / "start.o").read_bytes() == start_before
        for name in ["same", "bad-link", "bad-link.json", "bad-link.o"]:
            assert not (cwd / name).exists(), name
if __name__ == "__main__":
    main()
