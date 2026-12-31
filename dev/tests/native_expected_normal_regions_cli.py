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
providers,caller=j['siteObservations'];assert caller['callerMemory']['observed']
pmap={x['symbol']:x for x in providers['providers']}
r=caller['normalRegions'];assert r['observed'] and r['failure'] is None,r
assert (r['ownerCount'],r['regionCount'],r['tagCount'],r['readCount'])==(4,10,4,6)
owners={o['slot']:o for o in r['owners']};assert len(owners)==4 and sorted(o['tagBit'] for o in owners.values())==[0,0,1,1]
assert len({o['providerCall'] for o in owners.values()})==len({o['tagCall'] for o in owners.values()})==4
for o in owners.values():
    p=pmap[o['provider']];assert p['normalCompletion']['observed'] and o['writes']==p['stores'] and o['writes'][-1]['offset']==16 and o['writes'][-1]['width']==1
    assert o['providerReturn']==p['normalCompletion']['return'] and o['tagBit']==(0 if p['error'] else 1)
    assert o['tagAccessor']==j['tagAccessors'][0]['symbol'] and o['tagLoad']==j['tagAccessors'][0]['load']
old={x['field']['instruction']:x for x in caller['reads']}
assert len(old)==6
for x in r['reads']:
    o=owners[x['slot']];y=old[x['callerRead']]
    assert x['provider']==o['provider']==y['callee'] and x['providerCall']==y['call'] and x['tagCall']==y['tagBinding']['call']
    assert x['branch']==y['normalGuardEdge']['branch'] and x['readBlock']==y['normalGuardEdge']['readBlock']
    assert any(w['instruction']==x['providerStore'] and w['offset']==x['offset']==y['field']['offset'] and w['width']==x['width']==y['field']['width'] for w in o['writes'][:-1])
assert all(f['localInitialization']['status']=='unsupported' for f in j['functions'])
main=next(f for f in j['functions'] if f['symbol']==caller['reads'][0]['caller'])
assert sum(e['mayUnwind'] for e in main['callEffects'])==4
seen.update(objectBytes=obj.stat().st_size,reportBytes=report.stat().st_size,normalRegions=r)
(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
print('Actual exact normal-region write/read association only; no generic initialization or Strict admission.')
