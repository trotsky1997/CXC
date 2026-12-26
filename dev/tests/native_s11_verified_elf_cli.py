#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual Strict -c and syntax-only proof consume the same x86/ELF path."""
import argparse,json,subprocess,tempfile,time
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument('--compiler',type=Path,required=True)
a=p.parse_args();cxc=a.compiler.resolve(strict=True)
with tempfile.TemporaryDirectory(prefix='cxc-s11-proof-') as tmp:
    root=Path(tmp)
    src=root/'proof.cpp'
    src.write_text('int pick(int x){if(x==7)return 42;return x;}\nint main(){int v=pick(7);return v;}\n')
    common=[str(cxc),'--backend=native','--compile-device=cpu','--target=linux','-std=c++23','-nostdinc','--strict']
    def run(args,rc=0):
        t=time.monotonic_ns();proc=subprocess.run(args,cwd=root,text=True,capture_output=True,timeout=30)
        assert proc.returncode==rc,(args,proc.returncode,proc.stdout,proc.stderr)
        print('actual rc',proc.returncode,'elapsed_ns',time.monotonic_ns()-t,args[-1],flush=True)
        return proc
    def report(path):
        rows=[json.loads(r) for r in path.read_text().splitlines()]
        assert rows[0]['scope']=='native-machine-scope-v1' and rows[0]['frontend']=='CXCfronted',rows
        return rows
    def accepted(rows):
        s=rows[-1]
        assert s['accepted'] and s['validatedLowIR'] and s['validatedMachine'] and s['validatedObject'],rows
        assert s['machineFunctions']>0 and s['machineInstructions']>=s['machineFunctions'] and s['machineCodeBytes']>=s['machineInstructions'],s
        assert s['objectBytes']>=s['machineCodeBytes'] and s['machineMirInstructions']>0 and s['machineSectionChecks']>0 and s['machineSymbolChecks']>=s['machineFunctions'],s
        return s
    for opt in ('-O0','-O1'):
        out=root/(opt[1:]+'.o');receipt=root/(opt[1:]+'.jsonl');program=root/(opt[1:]+'.program')
        run(common+[opt,'-c',str(src),'-o',str(out),'--safety-report='+str(receipt)])
        s=accepted(report(receipt));assert out.stat().st_size==s['objectBytes']
        assert out.read_bytes()[:4]==b'\x7fELF'
        run([str(cxc),'--backend=native','--compile-device=cpu','--linker=cxclinker',str(out),'-o',str(program)])
        run([str(program)],42)
        print(opt,s)
    sentinel=root/'no-object.o';prior=b'untouched old artifact';sentinel.write_bytes(prior)
    syntax=root/'syntax.jsonl'
    run(common+['-O0','-fsyntax-only',str(src),'-o',str(sentinel),'--safety-report='+str(syntax)])
    s=accepted(report(syntax));assert sentinel.read_bytes()==prior
    assert s['machineInstructions']==accepted(report(root/'O0.jsonl'))['machineInstructions']
    src.write_text('int main(){int value;return value;}\n')
    negative=root/'rejected.jsonl'
    proc=run(common+['-O0','-c',str(src),'-o',str(sentinel),'--safety-report='+str(negative)],1)
    rows=report(negative);s=rows[-1]
    assert not s['accepted'] and not s['validatedMachine'] and not s['validatedObject'] and s['objectBytes']==0,rows
    assert any(d.get('code')=='CXN1003' for d in rows),rows
    assert sentinel.read_bytes()==prior
    print('S11_VERIFIED_ELF_PASS')
