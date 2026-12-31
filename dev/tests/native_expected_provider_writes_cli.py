#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""One new requested same-Program observation; no old physical or target replay."""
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
u,r=j['siteObservations'];assert len(u['providers'])==3 and len(r['reads'])==6
for row in u['providers']:
    s=row['normalCompletion'];assert s['observed'] and s['failure'] is None,row
    assert s['coveredInstructions']==(11 if row['error'] else 8) and s['coveredUses']==(10 if row['error'] else 7)
    assert s['regions']==len(row['stores'])==(3 if row['error'] else 2) and s['return'] is not None
    assert row['definition'] and row['exclusiveResultSignature'] and row['storeInstructionsObserved']
# A normal-completion summary changes no general effects/initialization.
assert all(f['localInitialization']['status']=='unsupported' for f in j['functions'])
main=next(f for f in j['functions'] if f['symbol']==r['reads'][0]['caller'])
assert sum(e['mayUnwind'] for e in main['callEffects'])==4
seen.update(objectBytes=obj.stat().st_size,reportBytes=report.stat().st_size,providers=u['providers'])
(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
print('Actual normal-completion provider write observations only; no caller initialization or Strict admission.')
