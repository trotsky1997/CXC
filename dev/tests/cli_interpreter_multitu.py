# SPDX-License-Identifier: Apache-2.0
"""Cross-unit exact external symbol merge, via actual CXC and LowIR interpreter."""
import argparse
import json
import subprocess
import tempfile
from pathlib import Path


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler", required=True, type=Path)
    p.add_argument("--interpreter", required=True, type=Path)
    args = p.parse_args()
    compiler = str(args.compiler.resolve())
    interpreter = str(args.interpreter.resolve())
    fixture = Path(__file__).resolve().parent / "fixtures" / "interpreter" / "multi"
    with tempfile.TemporaryDirectory(prefix="cxc-multitu-") as directory:
        root = Path(directory)

        def run(tool, *arguments, success=True):
            result = subprocess.run([tool, *arguments], cwd=root, capture_output=True,
                                    text=True, timeout=30, check=False)
            data = json.loads(result.stdout)
            assert (result.returncode == 0) is success and data["ok"] is success, (result, data)
            return data

        for suffix in ("c", "cpp"):
            for order in (("main", "answer"), ("answer", "main")):
                paths = [str(fixture / (base + "." + suffix)) for base in order]
                for mode in ("interpret", "--interpret"):
                    data = run(compiler, mode, "--json", *paths)
                    assert data["value"] == 42, data
        argv = run(compiler, "interpret", "--json", str(fixture / "argv.cpp"),
                   str(fixture / "answer.cpp"), "--", "x")
        assert argv["value"] == 42 and argv["argv"] == ["argv.cpp", "x"]

        declare = "declare function @add(%old : i32) -> i32 [binding=strong]\n"
        define = ("function @add(%actual : i32) -> i32 [binding=strong] {\n"
                  "block ^entry:\n  %n = binary add i32 %actual, 2\n  return i32 %n\n}\n")
        glob_decl = "declare global @g : i32 [binding=strong]\n"
        glob_define = "global @g : i32 [binding=strong] = 40\n"
        entry = ("function @main() -> i32 {\nblock ^entry:\n"
                 "  %g = load i32 @g\n  %n = call i32 @add(%g)\n  return i32 %n\n}\n")

        def lowir(*contents, success=True, error=None):
            paths = []
            for index, text in enumerate(contents):
                path = root / f"unit-{index}.lowir"
                path.write_text(text, encoding="utf8")
                paths.append(str(path))
            result = run(interpreter, "--json", *paths, success=success)
            if success:
                assert result["value"] == 42, result
            elif error:
                assert error in result["error"]["message"], result

        # Declarations merge across distinct units and in either order with
        # exactly one definition. Parameter names belong to the definition.
        lowir(declare + glob_decl + entry, declare + glob_decl, define + glob_define)
        lowir(define + glob_define, declare + glob_decl + entry)
        lowir(declare + glob_decl + entry, define + glob_define, declare + glob_decl)

        # Duplicate definitions and duplicate items in the same source still
        # reject; conflicts cannot be hidden by choosing the other definition.
        lowir(define, define, success=False, error="duplicate top-level symbol")
        lowir(declare + define, success=False, error="duplicate top-level symbol")
        lowir(declare + declare, success=False, error="duplicate top-level symbol")
        lowir(declare, define.replace("-> i32", "-> i64"), success=False,
              error="incompatible external function")
        lowir(declare, define.replace("binding=strong", "binding=strong, linkage=c"),
              success=False, error="incompatible external function")
        lowir(declare.replace("strong", "internal"), define.replace("strong", "internal"),
              success=False, error="incompatible external function")
        lowir(glob_decl, glob_define.replace("i32", "i64"), success=False,
              error="incompatible external global")
        lowir(glob_define, glob_define, success=False, error="duplicate top-level symbol")
        lowir(glob_decl, define.replace("@add", "@g"), success=False,
              error="duplicate top-level symbol")


if __name__ == "__main__":
    main()
