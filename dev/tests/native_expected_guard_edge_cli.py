#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--cx-root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);cx=a.cx_root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
fixture=Path(__file__).resolve().parent/'fixtures/native_expected_return';sources=[fixture/'provider.cpp',fixture/'consumer.cpp']
obj=d/'combined.o';report=d/'program.json'
argv=list(map(str,[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23',
      '--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding',
      '-fno-exceptions','-nostdinc','-nostdinc++','-O0','-I',cx/'src/runtime','-flto=full',
      '--emit-program-facts='+str(report),'-c',*sources,'-o',obj]))
t=time.monotonic_ns();v=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
seen={'argv':argv,'rc':v.returncode,'elapsedNs':time.monotonic_ns()-t}
(d/'compile.stdout').write_bytes(v.stdout);(d/'compile.stderr').write_bytes(v.stderr)
(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
assert v.returncode==0,(v.returncode,v.stderr)
j=json.loads(report.read_text());assert j['schema']=='cxc.lowir-program-facts.v1' and j['ok'] and not j['complete']
providers,caller=j['siteObservations'];reads=caller['reads'];assert len(providers['providers'])==3 and len(reads)==6
assert all(r['normalCompletion']['observed'] for r in providers['providers'])
assert len(j['tagAccessors'])==1 and j['tagAccessors'][0]['observed']
bindings={}
for row in reads:
    b=row['tagBinding'];g=row['normalGuardEdge']
    assert b['accessorObserved'] and b['providerGuardMatches'] and b['matchingOwnerCalls']==1
    assert g['observed'] and g['failure'] is None and g['blocks']==19 and g['edges']==24,row
    assert g['compare'] is not None if b['sourceGuard']==1 else g['compare'] is None
    key=row['destinationSlot'];val=(g['branch'],g['compare'],g['from'],g['continuation'])
    assert key not in bindings or bindings[key]==val;bindings[key]=val
assert len(bindings)==4 and len({x[0] for x in bindings.values()})==4
assert all(f['localInitialization']['status']=='unsupported' for f in j['functions'])
main=next(f for f in j['functions'] if f['symbol']==reads[0]['caller'])
assert sum(e['mayUnwind'] for e in main['callEffects'])==4
seen.update(objectBytes=obj.stat().st_size,reportBytes=report.stat().st_size,bindings=bindings,rows=reads)
(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
print('Actual ordinary normal guarded-edge observations only; no initialization transfer or Strict admission.')
