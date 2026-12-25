#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""S02 syntax-only portion of existing explicit-object and subscript contracts."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler',required=True,type=Path)
    args=parser.parse_args()
    profile=[str(args.compiler.resolve()),'emit','ast','--backend=native']
    with TemporaryDirectory() as tmp:
        root=Path(tmp);count=0;successes=0;negative=0
        def ast(text,standard='c++23',ok=True,strict=False):
            nonlocal count,successes,negative
            src=root/f'source{count}.cpp';out=root/f'ast{count}.txt';count+=1
            src.write_text(text,encoding='ascii')
            result=subprocess.run([*profile,'-std='+standard,*(['-pedantic-errors'] if strict else []),str(src),'-o',str(out)],
                                  cwd=root,text=True,capture_output=True,timeout=60)
            if ok:
                assert result.returncode==0 and out.is_file(),(text,result.stderr,result.stdout)
                successes+=1
                return out.read_text(encoding='utf8')
            assert result.returncode not in (0,70) and result.stderr,(text,result.returncode,result.stdout,result.stderr)
            negative+=1
        member='''
struct counter {
    int value;
    constexpr int get(this const counter& self) { return self.value; }
    template<class T> constexpr int deduce(this T&& self, int n) { return self.value+n; }
};
'''
        dump=ast(member)
        assert dump.count('explicit-object this')==2,dump
        ast(member,'c++20',False,strict=True)
        for bad in (
            'struct S { void f(int x, this S& self); };',
            'struct S { void f(this S self = S{}); };',
            'struct S { template<class... T> void f(this T... self); };',
        ):
            ast(bad,ok=False)
        subscript='''
struct Matrix {
    int operator[](int, int) const;
    template<class... T> int operator[](T... args) const;
};
int f(Matrix m) { return m[1, 2, 3]; }
template<class... T> int g(Matrix m, T... args) { return m[args...]; }
'''
        dump=ast(subscript)
        assert dump.count('subscript-argument-list')==2 and 'pack-expansion' in dump,dump
        # Same syntax changes with language mode; no semantic claim about a raw-pointer
        # multi-argument subscript in C++23 (that editor/semantic control remains in
        # native_multi_subscript_parse_cli.py).
        comma='int f(int* p){return p[0, 1];}'
        assert 'subscript-argument-list' not in ast(comma,'c++20')
        assert 'subscript-argument-list' in ast(comma,'c++23')
        assert 'subscript-argument-list' not in ast('int f(int* p){return p[(0, 1)];}')
        for bad in ('int f(int*p){return p[1,];}', 'int f(int*p){return p[,1];}'):
            ast(bad,ok=False)
        print(f'S02 existing syntax AST: {successes} positive, {negative} negative; explicit-object markers=2, multi-subscript+pack markers=2')
if __name__=='__main__':main()
