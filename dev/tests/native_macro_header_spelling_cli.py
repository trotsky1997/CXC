#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Macro header strings are header-name spellings, not C++ string values."""
import argparse,subprocess,tempfile
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--compiler',required=True,type=Path);p.add_argument('--gnu',default='g++');p.add_argument('--native-only',action='store_true');a=p.parse_args()
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    raw=r'literal\n.h'
    (root/raw).write_text('#define FOUND 42\n')
    (root/'literal\n.h').write_text('#error escaped-value decoy\n')
    (root/'user.cpp').write_text('#define H "'+raw+'"\n#if !__has_include(H)\n#error false probe\n#endif\n#include H\nint main(){return FOUND==42?0:1;}\n')
    engines=[('native',a.compiler.resolve(),['--backend=native'])]
    if not a.native_only: engines.append(('gnu',a.gnu,[]))
    for engine,exe,flags in engines:
        def run(*args,ok=True):
            r=subprocess.run([exe,*flags,'-std=c++23',*args],cwd=root,text=True,capture_output=True,timeout=40)
            assert (r.returncode==0)==ok,(engine,args,r.stdout,r.stderr);return r
        dep=run('-MM','user.cpp').stdout
        assert raw in dep and 'escaped-value' not in dep,(engine,dep)
        run('-o',engine,'user.cpp')
        subprocess.run([root/engine],cwd=root,check=True)
        (root/'bad.cpp').write_text('#define H R"(literal\\n.h)"\n#include H\n')
        run('-E','bad.cpp',ok=False)
    print('macro replacement raw header spelling, matching probe, actual depfile and Native CXCfronted executable PASS' if a.native_only else 'macro replacement raw header spelling, matching probe, actual depfile and native/GNU executable PASS')
