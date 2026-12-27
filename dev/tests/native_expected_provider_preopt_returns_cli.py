#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Strict diagnostic-only provider actual normal return observation."""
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
keys=('expectedProviderPreoptPending','expectedProviderPreoptFunctions','expectedProviderPreoptDataObjects','expectedProviderPreoptDataItems','expectedProviderPreoptDataBytes','expectedProviderPreoptDataAlignment','expectedProviderPreoptReturnFunctions','expectedProviderPreoptReturnRegions','expectedProviderPreoptReturnInstructions','expectedProviderPreoptReturnUses','expectedProviderPreoptReturnCfgBlocks','expectedProviderPreoptReturnErrors','expectedProviderPreoptReturnValues')
for name,expected in {'provider':(True,3,1,6,48,16,3,8,30,27,3,2,1),'provider-whole-extra-statement':(False,0,0,0,0,0,0,0,0,0,0,0,0),'wrong-layout-order':(False,0,0,0,0,0,0,0,0,0,0,0,0)}.items():
    obj=d/(name+'.strict.o');safety=d/(name+'.safety.jsonl')
    run('strict-'+name,[*base,'--strict','--safety-report='+str(safety),'-c',fixture/(name+'.cpp'),'-o',obj],1)
    assert not obj.exists()
    rows=[json.loads(x) for x in safety.read_text().splitlines()]
    q=next(x for x in rows if x['kind']=='summary')
    seen['strict-'+name]['report']=rows;save()
    assert not q['accepted'] and q['objectBytes']==0 and not q['validatedLowIR'] and not q['validatedMachine'] and not q['validatedABI'] and not q['validatedObject'],q
    assert tuple(q[k] for k in keys)==expected,(name,{k:q[k] for k in keys},expected)
    messages=[x.get('message','') for x in rows]
    if name=='provider':
        assert q['expectedProviderSourceFunctions']==3 and q['expectedProviderLayoutObjects']==1 and q['expectedSourcePending']==3,q
        assert [x for x in messages if x]==['expected provider preopt normal return regions observed; physical machine/ELF/ABI and return lifetime/runtime proof remain unsupported'],rows
    else:
        assert q['expectedProviderSourceFunctions']==0 and 'function result/arity outside native scalar scope' in messages,rows
print('Actual exact provider preopt normal return regions; pending machine/ELF/ABI/lifetime/runtime and controls refused, no artifacts.')
