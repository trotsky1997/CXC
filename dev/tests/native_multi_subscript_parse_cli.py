# SPDX-License-Identifier: Apache-2.0
"""C++23 multidimensional and pack subscript syntax; semantics gated."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', required=True, type=Path)
    args = parser.parse_args()
    with TemporaryDirectory() as tmp:
        d = Path(tmp)
        source = d / 'subscript.cpp'
        ast = d / 'ast.txt'
        profile = [str(args.compiler.resolve()), '--backend=native']
        source.write_text("""
struct Matrix {
    int operator[](int, int) const;
    template<class... T> int operator[](T... args) const;
};
int f(Matrix m) { return m[1, 2, 3]; }
template<class... T> int g(Matrix m, T... args) { return m[args...]; }
""", encoding='ascii')
        result = subprocess.run([profile[0], "emit", "ast", *profile[1:], '-std=c++23', str(source), '-o', str(ast)],
                                text=True, capture_output=True)
        assert result.returncode == 0, result.stderr + result.stdout
        dump = ast.read_text(encoding='utf8')
        assert dump.count('subscript-argument-list') == 2 and 'pack-expansion' in dump, dump
        source.write_text('int f(int* p){return p[0, 1];}', encoding='ascii')
        # Legacy C++20: comma-expression in brackets (possibly diagnosed
        # as deprecated); C++23: argument list, deliberately sema gated.
        old = subprocess.run([profile[0], "emit", "ast", *profile[1:], '-std=c++20', str(source), '-o', str(ast)],
                             text=True, capture_output=True)
        assert old.returncode == 0 and 'subscript-argument-list' not in ast.read_text(encoding='utf8')
        new = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], '-std=c++23', str(source)],
                             text=True, capture_output=True)
        assert new.returncode != 0 and 'multi-argument or pack-expansion subscript semantics' in new.stderr
        source.write_text('int f(int* p){return p[(0, 1)];}', encoding='ascii')
        result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], '-std=c++23', str(source)],
                                text=True, capture_output=True)
        assert result.returncode == 0, result.stderr
        for text in ('int f(int*p){return p[1,];}', 'int f(int*p){return p[,1];}',
                     'int f(int*p){return p[];}'):
            source.write_text(text, encoding='ascii')
            result = subprocess.run([profile[0], "emit", "ast", *profile[1:], '-std=c++23', str(source), '-o', str(ast)],
                                    text=True, capture_output=True)
            assert result.returncode != 0, (text, result.stdout)


if __name__ == '__main__':
    main()
