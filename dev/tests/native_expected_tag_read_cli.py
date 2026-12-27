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
providers,caller=j['siteObservations'];assert len(providers['providers'])==3 and len(caller['reads'])==6
assert all(r['normalCompletion']['observed'] for r in providers['providers'])
tags=j['tagAccessors'];assert len(tags)==1 and tags[0]['observed'] and tags[0]['failure'] is None
tag=tags[0];assert tag['coveredInstructions']==5 and tag['coveredUses']==4 and tag['load'] is not None and tag['return'] is not None
bindings={}
for row in caller['reads']:
    b=row['tagBinding'];assert b['accessor']==tag['symbol'] and b['accessorObserved'] and b['providerGuardMatches'] and b['matchingOwnerCalls']==1,row
    assert b['sourceGuard'] in (0,1) and b['call'] is not None
    key=row['destinationSlot'];val=(b['call'],b['sourceGuard'])
    assert key not in bindings or bindings[key]==val;bindings[key]=val
assert len(bindings)==4 and len({x[0] for x in bindings.values()})==4 and sorted(x[1] for x in bindings.values())==[0,0,1,1]
assert all(f['localInitialization']['status']=='unsupported' for f in j['functions'])
main=next(f for f in j['functions'] if f['symbol']==caller['reads'][0]['caller'])
assert sum(e['mayUnwind'] for e in main['callEffects'])==4
assert sum(e['callee']==tag['symbol'] and e['mayRead'] and e['mayWrite'] for e in main['callEffects'])==4
seen.update(objectBytes=obj.stat().st_size,reportBytes=report.stat().st_size,tag=tag,bindings=bindings)
(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
print('Actual selected tag accessor and four owner call observations; no generic effect rewrite or Strict admission.')
