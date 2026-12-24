# SPDX-License-Identifier: Apache-2.0
"""Run C/C++ and REPL through the ordinary CXC native driver."""
import argparse
import json
from pathlib import Path
import subprocess

def run(tool, args, root):
    result = subprocess.run([str(tool), *args], cwd=root, text=True,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=40)
    assert result.returncode == 0, result.stderr + result.stdout
    return result.stdout

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    options = parser.parse_args()
    root = options.directory.resolve()
    root.mkdir(parents=True, exist_ok=True)
    cxx = root / "evaluate.cpp"
    cxx.write_text("int square(int x) { return x*x; }\n"
                   "int main() { int values[3] = {2,3,4}; int& x=values[1]; x+=4; return square(x)+values[0]; }\n",
                   encoding="utf8")
    compiler = options.compiler.resolve()
    flags = ["--backend=native","--interpret","--json"]
    result = json.loads(run(compiler, flags + ["-std=c++29", str(cxx)], root))
    assert result["ok"] and result["value"] == 51, result
    c = root / "arguments.c"
    c.write_text("int main(int argc,char** argv) { return argc + (argv[1][0]=='a' ? 10 : 0); }\n", encoding="utf8")
    result = json.loads(run(compiler, flags + ["--interpret-argv", "--interpret-program-arg=alpha",
                       "-std=c23", str(c)], root))
    assert result["ok"] and result["value"] == 12 and result["argv"][1] == "alpha", result
    repl = root / "session.repl"
    repl.write_text("int twice(int n = 5) { return n*2; }\ntwice();\n", encoding="utf8")
    records = [json.loads(line) for line in run(compiler, ["repl","--jsonl","--script", str(repl)], root).splitlines() if line.strip()]
    assert any(row.get("value") == 10 or row.get("result",{}).get("value") == 10 for row in records), records

if __name__ == "__main__":
    main()
