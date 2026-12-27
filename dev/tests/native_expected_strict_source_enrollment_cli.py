#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Strict diagnostic-only expected source enrollment and affected typed adapter."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--cx-root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);cx=a.cx_root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
fixture=Path(__file__).resolve().parent/'fixtures/native_expected_return'
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23',
      '--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding',
      '-fno-exceptions','-nostdinc','-nostdinc++','-O0','-I',cx/'src/runtime']
seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def run(name,args,rc):
    argv=list(map(str,args));t=time.monotonic_ns();v=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={'argv':argv,'rc':v.returncode,'elapsedNs':time.monotonic_ns()-t}
    (d/(name+'.stdout')).write_bytes(v.stdout);(d/(name+'.stderr')).write_bytes(v.stderr);save()
    assert v.returncode==rc,(name,v.returncode,v.stderr)
keys=('expectedReturnSourceRows','expectedReturnSourceEnrollments','expectedReturnSourceErrors','expectedReturnSourceValues',
      'expectedCallerSourceRows','expectedCallerSourceEnrollments','expectedCallerSourceReads','expectedSourcePending')
controls={
    'provider':(3,3,2,1,0,0,0,3),
    'consumer':(0,0,0,0,4,4,6,4),
    'wrong-constructor-tag':(1,0,0,0,0,0,0,0),
    'extra-constructor-body':(1,0,0,0,0,0,0,0),
    'unguarded-caller':(0,0,0,0,1,0,0,0),
    'wrong-guard-caller':(0,0,0,0,1,0,0,0)}
for name,expected in controls.items():
    obj=d/(name+'.strict.o');safety=d/(name+'.safety.jsonl')
    run('strict-'+name,[*base,'--strict','--safety-report='+str(safety),'-c',fixture/(name+'.cpp'),'-o',obj],1)
    assert not obj.exists()
    rows=[json.loads(x) for x in safety.read_text().splitlines()]
    q=next(x for x in rows if x['kind']=='summary')
    seen['strict-'+name]['report']=rows;save()
    assert not q['accepted'] and q['objectBytes']==0 and not q['validatedLowIR'] and not q['validatedMachine'] and not q['validatedABI'] and not q['validatedObject'],q
    assert tuple(q[k] for k in keys)==expected,(name,{k:q[k] for k in keys},expected)
    messages=[x.get('message','') for x in rows]
    assert 'template declaration outside native basic concrete function proof' in messages,rows
    assert messages.count('expected return source enrolled; lifetime, physical and ABI proof remain unsupported')==expected[1],rows
    assert messages.count('expected caller source enrolled; lifetime, physical and ABI proof remain unsupported')==expected[5],rows
    assert messages.count('expected return source enrollment not established')==expected[0]-expected[1],rows
    assert messages.count('expected caller source enrollment not established')==expected[4]-expected[5],rows
# The existing typed JSON adapter itself changed mechanically. Verify the
# affected actual provider/consumer source metadata, not old target runs.
for name in ('provider','consumer'):
    obj=d/(name+'.ordinary.o');typed=d/(name+'.typed.json')
    run('typed-'+name,[*base,'--typed-facts='+str(typed),'-c',fixture/(name+'.cpp'),'-o',obj],0)
    q=json.loads(typed.read_text());assert q['accepted'] and q['safety']=='ordinary-native' and not q['expectedReturnObservationsTruncated'],q
    r=q['expectedReturnSites'];calls=q['expectedCallerSites']
    if name=='provider':assert len(r)==3 and all(x['constructorBodyVerified'] for x in r) and len(calls)==0,r
    else:assert len(r)==0 and len(calls)==4 and all(x['verified'] for x in calls) and sum(x['readCount'] for x in calls)==6,calls
    seen['typed-'+name]['objectBytes']=obj.stat().st_size;seen['typed-'+name]['returnSites']=r;seen['typed-'+name]['callerSites']=calls;save()
print('Actual shared pointer-identity expected source enrollment; Strict remains refused pending lifetime/physical/ABI.')
