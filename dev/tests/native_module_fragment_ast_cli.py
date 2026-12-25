#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual driver structural module output; ordinary compilation still rejects module loading."""
import argparse,subprocess,tempfile
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--compiler',required=True,type=Path);a=p.parse_args()
cx=a.compiler.resolve()
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    (root/"global.hpp").write_text("namespace legacy { int before; }\n")
    def parse(source,standard='c++23',ok=True,strict=True,warning=None):
        src=root/'unit.cppm';src.write_text(source);out=root/'ast.txt'
        r=subprocess.run([cx,'emit','ast','--backend=native','-std='+standard,*(['-pedantic-errors'] if strict else []),src,'-o',out],cwd=root,text=True,capture_output=True,timeout=30)
        assert (r.returncode==0)==ok,(source,r.stderr,r.stdout)
        if warning is not None: assert warning in r.stderr,(warning,r.stderr)
        return out.read_text() if ok else ''
    x=parse('module;\n#include "global.hpp"\nexport module demo [[vendor::mark]];\nimport <support>;\nexport import helper;\nexport namespace outer::inline v2::impl { int api; }\nmodule : private;\nimport detail;\nint hidden;\n')
    for text in ['module-translation-unit','global-module-fragment','namespace-definition legacy','module-interface demo','attribute-specifier','vendor','header-unit-import <support>','module-import helper','namespace-definition outer','namespace-definition v2','inline','namespace-definition impl','private-module-fragment','module-import detail','identifier hidden']:
        assert text in x,(text,x)
    assert x.index('global-module-fragment')<x.index('module-interface demo')<x.index('namespace-definition v2')<x.index('private-module-fragment')
    x=parse('export module demo:api;\nexport import :part;\nexport int f();\n')
    assert 'module-partition demo:api' in x and 'partition-import :part' in x
    x=parse('namespace outer::inline v2 { int f(); }\nnamespace alias=outer::v2;\n',standard='c++20')
    assert 'namespace-definition v2' in x and 'inline' in x and 'namespace-alias-definition alias' in x
    x=parse('namespace outer::inline v2 {}',standard='c++17',strict=False,warning='inline nested namespace requires C++20')
    assert 'namespace-definition v2' in x and 'inline' in x
    for source,std in [('namespace outer::inline v2 {}','c++17'),('namespace outer {} inline namespace alias=outer;','c++20'),('export module demo;\nint x;\nimport late;','c++23'),('export module demo:part;\nmodule : private;','c++23'),('module;\nint x;','c++23')]:
        parse(source,std,False)
    src=root/'unit.cppm';src.write_text('export module demo;\nexport int value();\n')
    r=subprocess.run([cx,'--backend=native','-std=c++23','-fsyntax-only',src],cwd=root,text=True,capture_output=True)
    assert r.returncode!=0 and 'module' in r.stderr.lower(),r.stderr
    print('driver module AST global/purview/private, header/partition imports, nested inline, negative and ordinary module gate PASS')
