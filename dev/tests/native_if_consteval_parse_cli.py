# SPDX-License-Identifier: Apache-2.0
"""Check syntax-stage AST and mandatory compound arms of consteval-if."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', type=Path, required=True)
    args = parser.parse_args()
    with TemporaryDirectory() as tmp:
        source = Path(tmp) / 'consteval-if.cpp'
        source.write_text("""
constexpr int f() { if consteval { return 1; } else { return 2; } }
constexpr int g() { if ! consteval { return 3; } else { return 4; } }
""", encoding='ascii')
        profile = [str(args.compiler.resolve()), '--backend=native', '-std=c++23']
        ast = Path(tmp) / 'ast.txt'
        run = subprocess.run(profile + ['--emit-ast', str(source), '-o', str(ast)],
                             text=True, capture_output=True)
        assert run.returncode == 0, run.stderr + run.stdout
        dump = ast.read_text(encoding='utf8')
        assert 'consteval positive' in dump and 'consteval negated' in dump, dump
        source.write_text('int bad(){ if consteval return 1; }', encoding='ascii')
        run = subprocess.run(profile + ['--emit-ast', str(source), '-o', str(ast)],
                             text=True, capture_output=True)
        assert run.returncode != 0, run.stdout


if __name__ == '__main__':
    main()
