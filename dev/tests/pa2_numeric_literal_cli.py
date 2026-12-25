#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Real CXC source -> native object -> link/run + rejected literal sources."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

def run(cmd,ok=True,cwd=None):
    r=subprocess.run(cmd,cwd=cwd,text=True,capture_output=True,timeout=90)
    assert (r.returncode==0)==ok,([str(p) for p in cmd],r.stdout,r.stderr)
    return r

def main():
    p=argparse.ArgumentParser();p.add_argument('--compiler',type=Path,required=True)
    p.add_argument('--elf-host-linker',type=Path,required=True)
    p.add_argument('--hosted-compiler',type=Path,required=True);p.add_argument('--executor',type=Path,required=True)
    a=p.parse_args()
    cxc=a.compiler.resolve()
    common=[cxc,'--backend=native','--compile-device=cpu','--target=linux','-std=c++23']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        tests=0;failures=0
        # Direct source uses mathematical literal values in four spellings.
        for dialect in [23,29]:
            profile=list(common)
            if dialect==29:profile=[a.hosted_compiler.resolve(),'--backend=gcc','--experimental','-std=c++29','-Werror']
            src=d/f'pa2-{dialect}.cpp';obj=d/f'pa2-{dialect}.o'
            lines=[]
            values=[0,1,2**31-1,2**31,2**32-1,2**32,2**63-1,2**63,2**64-1]
            for x in values:
                for literal in [f'0x{x:x}', f'0b{x:b}', (f'0o{x:o}' if dialect==29 else f'0{x:o}'),str(x)]:
                    if literal==str(x) and x>=2**63:continue
                    isdecimal=literal==str(x) and x!=0
                    if x<2**31:t='int'
                    elif not isdecimal and x<2**32:t='unsigned int'
                    elif x<2**63:t='long'
                    else:t='unsigned long'
                    lines.append(f'static_assert(__is_same(decltype({literal}), {t}));')
                    lines.append(f'static_assert({literal} == {x}ULL);')
                    lines.append(f'static_assert(__is_same(decltype({literal}ULL), unsigned long long));')
                    tests+=3
            lines.extend([
               "static_assert(0b1'001 == 9 && 0xf'0 ==240 && 1'000 ==1000);",
               "static_assert(0x1.8p1 == 3.0);",
               "static_assert(0x1.000001p0f == 1.0f && 0x1.000003p0f > 1.0f);",
               "static_assert(0x1p-149f > 0.0f);",
               "static_assert(__is_same(decltype(0x1.8p1f), float));",
               "static_assert(__is_same(decltype(0x1.8p1L), long double));",
               "static_assert(0x1.8p1L==3.0L);",
               'extern "C" unsigned long long pa2_probe(int x){',
               "  return x==7 ? (0x8000000000000000ULL + 0b101'101ULL + "+("0o77ULL" if dialect==29 else "077ULL")+") : 0;",
               "}"])
            tests+=7
            src.write_text('\n'.join(lines)+'\n',encoding='ascii')
            run(profile+['-c',src,'-o',obj],cwd=d)
            host=d/'host.cpp';host.write_text('extern "C" unsigned long long pa2_probe(int);\n'
                'int main(){return !(pa2_probe(7)==9223372036854775916ULL && pa2_probe(0)==0);}\n')
            exe=d/'probe'
            if dialect==23:
                run([a.elf_host_linker.resolve(),host,obj,'-o',exe],cwd=d)
                run([exe],cwd=d)
            else:
                run(profile+[host,obj,'-o',exe],cwd=d)
                run([a.executor.resolve(),exe],cwd=d)
            rejected=['0b102','08','0x1p','1e+','1lL','18446744073709551616ULL','0x10000000000000000ULL','1.0e+9999F']
            if dialect==29:rejected+=['0o8','077']
            else:rejected+=['0o77']
            for i,bad in enumerate(rejected):
                source=d/f'bad-{dialect}-{i}.cpp';out=d/f'bad-{dialect}-{i}.o'
                source.write_text(f'auto value={bad};\n')
                r=run(profile+['-c',source,'-o',out],ok=False,cwd=d)
                assert not out.exists() and 'error' in (r.stderr+r.stdout).lower(),(bad,r.stderr)
                print(f'c++{dialect} rejected {bad}: {r.returncode}',flush=True)
                failures+=1
        print(f'PA2 native23/hosted29 CLI: type/value static cases={tests} rejected={failures} linked runs=2')
if __name__=='__main__':main()
