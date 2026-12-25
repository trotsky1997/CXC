#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Real generated #line, macro names and distinct GNU-style search roots."""
import argparse,subprocess,tempfile
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--compiler',required=True,type=Path);p.add_argument('--gnu',default='g++');p.add_argument('--native-only',action='store_true');a=p.parse_args()
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    def put(name,contents):
        f=root/name;f.parent.mkdir(exist_ok=True,parents=True);f.write_text(contents)
    put('physical/chosen.h','#define FOUND 40\n')
    put('decoy/chosen.h','#error wrong #line directory\n')
    put('quote/extra.h','#define QUOTED 1\n')
    put('quote/onlyquote.h','')
    put('physical/onlyphysical.h','')
    put('onlycwd.h','')
    put('include/extra.h','#error skipped quote precedence\n')
    put('include/angle.h','#define ANGLED 1\n')
    put('physical/angle.h','#error wrong angle directory\n')
    put('absolute.h','static_assert(true);\n')
    put('physical/main.cpp',f'''#line 20 "decoy/virtual.cpp"
#define HEADER "chosen.h"
#include HEADER
#include "extra.h"
#define ANGLE <angle.h>
#include ANGLE
#include "{root}/absolute.h"
#if __has_include(<onlyquote.h>) || __has_include(<onlycwd.h>) || __has_include(<onlyphysical.h>)
#error angle search leaked
#endif
static_assert(FOUND + QUOTED + ANGLED == 42);
int main() {{ return FOUND + QUOTED + ANGLED == 42 ? 0 : 1; }}
''')
    deps={'physical/main.cpp','physical/chosen.h','quote/extra.h','include/angle.h','absolute.h'}
    engines=[('native',a.compiler.resolve(),['--backend=native'])]
    if not a.native_only: engines.append(('gnu',a.gnu,[]))
    for engine,exe,prefix in engines:
        def run(*args):
            r=subprocess.run([exe,*prefix,'-std=c++23','-iquote','quote','-Iinclude',*args,'physical/main.cpp'],cwd=root,capture_output=True,text=True,timeout=45)
            assert r.returncode==0,(engine,args,r.stderr,r.stdout);return r.stdout
        out=run('-MM')
        actual={(root/f).absolute().relative_to(root).as_posix() for f in out.replace('\\\n',' ').split(':',1)[1].split()}
        assert actual==deps,(engine,actual)
        run('-MMD','-MF',engine+'.d','-o',engine)
        exe_path=root/engine;assert exe_path.read_bytes()[:4]==b'\x7fELF'
        subprocess.run([exe_path],cwd=root,check=True)
    print('physical #line path, macro includes, quote/angle/absolute search: exact Native CXCfronted deps and real program PASS' if a.native_only else 'physical #line path, macro includes, quote/angle/absolute search: exact native/GNU deps and real programs PASS')
