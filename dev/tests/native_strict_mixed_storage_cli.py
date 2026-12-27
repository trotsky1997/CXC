#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected immutable active mixed union, not runtime expected."""
import argparse,json,re,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--cx-root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);cx=a.cx_root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
fixture=Path(__file__).resolve().parent/'fixtures/native_mixed_storage'
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23','--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding','-fno-exceptions','-nostdinc','-nostdinc++','-O0','-I',cx/'src/runtime'];seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def run(name,args,expected=0):
    argv=list(map(str,args));t=time.monotonic_ns();v=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={'argv':argv,'rc':v.returncode,'elapsedNs':time.monotonic_ns()-t};save()
    (d/(name+'.stdout')).write_bytes(v.stdout);(d/(name+'.stderr')).write_bytes(v.stderr)
    assert v.returncode==expected,(name,v.returncode,v.stderr)
    return v.stdout.decode(errors='replace')
def strict(name,src,rc=0):
    obj=d/(name+'.obj');safety=d/(name+'.safety.jsonl');dep=d/(name+'.dependencies.json')
    run(name,[*base,'--strict','--safety-report='+str(safety),'--typed-facts='+str(d/(name+'.typed.json')),'--dependency-facts='+str(dep),'-c',src,'-o',obj],rc)
    rows=[json.loads(x) for x in safety.read_text().splitlines()]
    seen[name]['report']=rows;save()
    return obj,next(x for x in rows if x['kind']=='summary'),rows,dep
obj,s,rows,dep=strict('mixed-storage',fixture/'main.cpp')
q=json.loads(dep.read_text());inputs={Path(x['path']).resolve(strict=True) for x in q['inputs']}
assert q['accepted'] and q['complete'] and fixture.resolve()/'main.cpp' in inputs
assert (cx/'src/runtime/dispatch_error.hpp').resolve(strict=True) in inputs
assert any(str(x).endswith('/cx/native_expected_storage.hpp') and x.is_relative_to(root) for x in inputs)
assert not any(str(x).endswith('/cx/native_expected.hpp') for x in inputs)
assert s['accepted'] and all(s[k] for k in ('validatedLowIR','validatedABI','validatedMachine','validatedObject')) and s['objectBytes']==obj.stat().st_size
expected={'mixedUnionPatternChecks':1,'mixedUnionConcreteChecks':1,'mixedUnionLifetimeChecks':2,'mixedUnionReads':3,
          'mixedUnionValueLifetimes':1,'mixedUnionErrorLifetimes':1,'mixedUnionValueRegions':1,
          'mixedUnionErrorEnumRegions':1,'mixedUnionErrorU64Regions':1,'mixedUnionNestedProjections':4,
          'objectMemoryRegions':3,'objectFieldReads':3,'objectFieldWrites':3,
          'wideRecordLayoutChecks':1,'wideRecordLifetimeChecks':0,'functions':1,'sourceFunctionsChecked':1,
          'machineFunctions':1,'abiFunctions':1,'enumComparisonChecks':1,'enumLowirComparisons':1,
          'wideComparisonChecks':2,'wideLowirComparisons':2,'integerRuleChecks':3,'integerRuleProved':3}
for k,v in expected.items():assert s[k]==v,(k,s)
elf=run('physical-elf',['readelf','-Wrs',obj]);assert re.search(r'\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+main\s*$',elf,re.M)
nm=run('defined',['nm','--defined-only',obj]);assert len(nm.splitlines())==1 and nm.split()[-1]=='main',nm
assert not run('undefined',['nm','--undefined-only',obj]).strip()
asm=run('physical-widths',['objdump','-dr','-Mintel',obj]);assert 'QWORD PTR' in asm and 'BYTE PTR' in asm,asm
app=d/'mixed.app';lf=d/'link.json';run('internal-link',[*base,'--linker=cxclinker','--link-facts',lf,obj,'-o',app])
proof=json.loads(lf.read_text())['proof'];assert proof['accepted'] and proof['validatedInputs'] and proof['validatedImage'];seen['internal-link']['proof']=proof;save();run('target',[app],42)
for name in ('inactive-error','inactive-value','write-active','copy-owner','reference-escape'):
    refused,s,rows,_=strict(name,fixture/(name+'.cpp'),1)
    assert not s['accepted'] and not refused.exists()
    if name.startswith('inactive-'):assert any(x.get('code')=='CXN1004' for x in rows),(name,rows)
    else:assert any(x.get('code') in ('CXN0001','CX2004') for x in rows),(name,rows)
print('S40 actual selected mixed union local',len(seen),'observations PASS')
