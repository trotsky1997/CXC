# SPDX-License-Identifier: Apache-2.0
"""Syntax-stage explicit-object parameters, with unsupported template cases gated."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', required=True, type=Path)
    args = parser.parse_args()
    profile = [str(args.compiler.resolve()), '--backend=native', '-std=c++23']
    with TemporaryDirectory() as tmp:
        directory = Path(tmp)
        source = directory / 'member.cpp'
        ast = directory / 'ast.txt'
        source.write_text("""
struct counter {
    int value;
    constexpr int get(this const counter& self) { return self.value; }
    template<class T> constexpr int deduce(this T&& self, int n) { return self.value+n; }
};
""", encoding='ascii')
        result = subprocess.run([profile[0], "emit", "ast", *profile[1:], str(source), '-o', str(ast)],
                                text=True, capture_output=True)
        assert result.returncode == 0, result.stderr + result.stdout
        assert ast.read_text(encoding='utf8').count('explicit-object this') == 2
        result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(source)],
                                text=True, capture_output=True)
        assert result.returncode != 0 and ('explicit object parameters require a supported concrete non-static member' in result.stderr or 'explicit object parameter semantics are not yet implemented' in result.stderr)
        for invalid in (
            'struct S { void f(int x, this S& self); };',
            'struct S { void f(this S self = S{}); };',
            'struct S { template<class... T> void f(this T... self); };',
        ):
            source.write_text(invalid, encoding='ascii')
            result = subprocess.run([profile[0], "emit", "ast", *profile[1:], str(source), '-o', str(ast)],
                                    text=True, capture_output=True)
            assert result.returncode != 0, (invalid, result.stdout)


if __name__ == '__main__':
    main()
