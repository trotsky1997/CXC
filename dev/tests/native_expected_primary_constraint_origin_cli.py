#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Diagnostic-only origin evidence; no runtime expected or storage removal."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--cx-root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);cx=a.cx_root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
fixture=Path(__file__).resolve().parent/'fixtures/native_expected_primary_constraint'
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23',
      '--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding','-fno-exceptions',
      '-nostdinc','-nostdinc++','-O0','-I',cx/'src/runtime']
seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
for name in ('origin','prior-address','later-reference'):
    obj=d/(name+'.obj');safety=d/(name+'.safety.jsonl');diag=d/(name+'.diagnostic.json')
    argv=list(map(str,[*base,'--strict','--safety-report='+str(safety),'--diagnostic-facts='+str(diag),
                       '-c',fixture/(name+'.cpp'),'-o',obj]))
    t=time.monotonic_ns();v=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={'argv':argv,'rc':v.returncode,'elapsedNs':time.monotonic_ns()-t}
    (d/(name+'.stdout')).write_bytes(v.stdout);(d/(name+'.stderr')).write_bytes(v.stderr);save()
    assert v.returncode==1 and not obj.exists(),(name,v.returncode,v.stderr)
    rows=[json.loads(x) for x in safety.read_text().splitlines()];seen[name]['report']=rows;save()
    q=next(x for x in rows if x['kind']=='summary')
    assert not q['accepted'] and q['objectBytes']==0 and not q['validatedLowIR'] and not q['validatedMachine'] and not q['validatedABI'] and not q['validatedObject'],q
    common={'expectedPrimaryConstraintObservations':2,'expectedPrimaryConstraintValueSites':1,
        'expectedPrimaryConstraintErrorSites':1,'expectedPrimaryConstraintCompleteSuffixes':2,
        'expectedPrimaryConstraintNewOther':0,'expectedPrimaryConstraintValueNewSelected':1,
        'expectedPrimaryConstraintFinalDemands':2,'expectedPrimaryConstraintValueFinalDemands':1,
        'expectedPrimaryConstraintErrorFinalDemands':1,'unexpectedConstraintObservations':1,
        'unexpectedConstraintPriorDemands':1,'unexpectedConstraintFinalDemands':1,
        'unexpectedConstraintConsumed':0,'unexpectedConstraintNewDemands':0,'unexpectedSourceEnrollments':0}
    for k,x in common.items():assert q[k]==x,(name,k,q[k],x)
    if name=='prior-address':
        expected={'expectedPrimaryConstraintNewDemands':1,'expectedPrimaryConstraintNewSelected':1,
            'expectedPrimaryConstraintErrorNewSelected':0,'expectedPrimaryConstraintPriorDemands':1,
            'expectedPrimaryConstraintLinkedUnexpectedPrior':0,'expectedPrimaryConstraintLinkedUnexpectedError':0}
    else:
        expected={'expectedPrimaryConstraintNewDemands':2,'expectedPrimaryConstraintNewSelected':2,
            'expectedPrimaryConstraintErrorNewSelected':1,'expectedPrimaryConstraintPriorDemands':0,
            'expectedPrimaryConstraintLinkedUnexpectedPrior':1,'expectedPrimaryConstraintLinkedUnexpectedError':1}
    for k,x in expected.items():assert q[k]==x,(name,k,q[k],x)
    assert any('unexpected constraint retains actual static storage demand' in x.get('message','') for x in rows),rows
print('Actual expected primary two-constraint origin observations, no storage removal or runtime admission.')
