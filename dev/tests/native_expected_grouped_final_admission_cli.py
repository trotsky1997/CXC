#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual final grouped route refusal and prior output preservation controls."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser()
for key in ('root','cx-root','directory'):p.add_argument('--'+key,type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);cx=a.cx_root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
fixture=Path(__file__).resolve().parent/'fixtures/native_expected_return'
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23',
      '--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding',
      '-nostdinc','-nostdinc++','-O0','-I',cx/'src/runtime','--strict','--strict-program']
seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def run(name,provider,caller,no_eh):
    obj=d/(name+'.o');safety=d/(name+'.safety.jsonl');ownership=d/(name+'.ownership.json')
    previous_obj=b'prior object bytes\x00';previous_ownership=b'prior ownership bytes\x00'
    obj.write_bytes(previous_obj);ownership.write_bytes(previous_ownership);safety.write_bytes(b'prior safety\n')
    argv=list(map(str,[*base,*(['-fno-exceptions'] if no_eh else []),'--safety-report='+str(safety),
         '--ownership-facts='+str(ownership),'-c',fixture/provider,fixture/caller,'-o',obj]))
    t=time.monotonic_ns();v=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={'argv':argv,'rc':v.returncode,'elapsedNs':time.monotonic_ns()-t}
    (d/(name+'.stdout')).write_bytes(v.stdout);(d/(name+'.stderr')).write_bytes(v.stderr);save()
    assert v.returncode==1 and obj.read_bytes()==previous_obj and ownership.read_bytes()==previous_ownership,(name,v.returncode,v.stderr)
    rows=[json.loads(x) for x in safety.read_text().splitlines()];q=next(x for x in rows if x['kind']=='summary')
    seen[name]['report']=rows;seen[name]['priorArtifactsPreserved']=True;save()
    assert not q['accepted'] and q['objectBytes']==0 and not any(q[x] for x in ('validatedLowIR','validatedMachine','validatedObject','validatedABI')),q
    assert not q['groupedExpectedFinalAdmission'] and q['groupedExpectedFinalAdmissionScope'] is None,q
    assert q['groupedExpectedDischargedSourceRows']==q['groupedExpectedDischargedPendingRows']==0,q
    assert q['groupedExpectedDischargedStageClasses']==[] and not any(x['kind']=='discharged' for x in rows),q
    assert any(x['kind']=='diagnostic' for x in rows),rows
run('default-language-eh','provider.cpp','consumer.cpp',False)
run('wrong-guard','provider.cpp','wrong-guard-caller.cpp',True)
run('wrong-layout','wrong-layout-order.cpp','consumer.cpp',True)
run('reversed','consumer.cpp','provider.cpp',True)
print('Actual final grouped refusal controls preserve prior object and ownership; no final admission or target.')
