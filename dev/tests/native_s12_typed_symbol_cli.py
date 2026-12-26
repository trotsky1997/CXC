#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual typed C/Itanium symbols, closed ABI proof, real Native ELF execution."""
import argparse,json,subprocess,tempfile,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--compiler',type=Path,required=True);p.add_argument('--nm',default='nm')
a=p.parse_args();cxc=a.compiler.resolve(strict=True)
with tempfile.TemporaryDirectory(prefix='cxc-s12-symbol-') as tmp:
    root=Path(tmp)
    src=root/'symbol.cpp';obj=root/'symbol.o';report=root/'symbol.jsonl';program=root/'symbol'
    src.write_text('namespace abc { int pick(int x){return x;} unsigned int pick(unsigned int x){return x;} }\n'
                   'extern "C" int c_pick(int x){return x;}\n'
                   'int main(){unsigned int u=abc::pick(9u); if(u!=9u)return 1; return c_pick(abc::pick(42));}\n')
    common=[str(cxc),'--backend=native','--compile-device=cpu','--target=linux','-std=c++23','-nostdinc','--strict','-O0']
    def run(args,rc=0):
        t=time.monotonic_ns();q=subprocess.run(args,cwd=root,text=True,capture_output=True,timeout=30)
        assert q.returncode==rc,(args,q.returncode,q.stdout,q.stderr)
        print('actual rc',q.returncode,'elapsed_ns',time.monotonic_ns()-t,args[-1],flush=True)
        return q
    run(common+['-c',str(src),'-o',str(obj),'--safety-report='+str(report)])
    rows=[json.loads(l) for l in report.read_text().splitlines()]
    s=rows[-1]
    assert rows[0]['scope']=='native-runtime-scope-v1' and rows[0]['frontend']=='CXCfronted',rows
    assert s['accepted'] and s['validatedABI'] and s['validatedMachine'] and s['validatedObject'],rows
    assert s['abiFunctions']==s['machineFunctions']+s['machinePrunedFunctions']==4,s
    assert s['abiSymbolChecks']==4 and s['abiMangledSymbols']==2 and s['abiCLinkageSymbols']==2,s
    assert s['abiCalls']==3 and s['abiParameterChecks']==6 and s['abiRegisterArguments']==6 and s['abiStackArguments']==s['abiStackArgumentBytes']==0,s
    assert s['objectBytes']==obj.stat().st_size,s
    names={line.split()[-1] for line in run([a.nm,'--defined-only',str(obj)]).stdout.splitlines() if line.split()}
    assert {'_ZN3abc4pickEi','_ZN3abc4pickEj','c_pick','main'}<=names,names
    run([str(cxc),'--backend=native','--compile-device=cpu','--linker=cxclinker',str(obj),'-o',str(program)])
    run([str(program)],42)
    print('S12_TYPED_ABI_SYMBOL_PASS',s)
