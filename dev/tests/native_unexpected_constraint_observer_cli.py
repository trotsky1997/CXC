#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--cx-root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);cx=a.cx_root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
fixtures=Path(__file__).resolve().parent/'fixtures/native_unexpected_constraint'
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23','--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding','-fno-exceptions','-nostdinc','-nostdinc++','-O0','-I',cx/'src/runtime']
seen={}
def save():
    (d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
for name in ('main','prior','later'):
    safety=d/(name+'.safety.jsonl');obj=d/(name+'.obj')
    argv=list(map(str,[*base,'--strict','--safety-report='+str(safety),'-c',fixtures/(name+'.cpp'),'-o',obj]))
    t=time.monotonic_ns();v=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={'argv':argv,'rc':v.returncode,'elapsedNs':time.monotonic_ns()-t}
    (d/(name+'.stdout')).write_bytes(v.stdout);(d/(name+'.stderr')).write_bytes(v.stderr);save()
    assert v.returncode==1 and not obj.exists(),(name,v.returncode,v.stderr)
    rows=[json.loads(x) for x in safety.read_text().splitlines()]
    seen[name]['report']=rows;save()
    s=next(x for x in rows if x['kind']=='summary')
    assert not s['accepted'] and s['objectBytes']==0 and not s['validatedLowIR'],s
    assert s['unexpectedConstraintObservations']==1 and s['unexpectedConstraintCompleteSuffixes']==1,s
    assert s['unexpectedConstraintNewSelected']+s['unexpectedConstraintNewOther']==s['unexpectedConstraintNewDemands'],s
    assert s['unexpectedConstraintFinalDemands']==1,s
    if name=='main':assert s['unexpectedConstraintPriorDemands']==0 and s['unexpectedConstraintNewSelected']==1,s
    if name=='prior':assert s['unexpectedConstraintPriorDemands']==1 and s['unexpectedConstraintNewSelected']==0,s
    if name=='later':assert s['unexpectedConstraintNewSelected']==1,s
    assert any(x.get('message')=='unexpected constraint retains actual static storage demand' for x in rows),rows
print('Actual selected unexpected constraint observations: 3 intentionally refused source gates; no runtime proof.')
