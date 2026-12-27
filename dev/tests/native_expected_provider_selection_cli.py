#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Strict diagnostic-only actual backend selection barrier."""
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
selection_keys=('expectedProviderSelectionSealed','expectedProviderSelectionStructural','expectedProviderSelectionAttempts','expectedProviderSelectionCompleted','expectedProviderSelectionRefused','expectedProviderSelectionMirInstructions','expectedProviderSelectionRetained','expectedProviderSelectionPruned')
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
        assert tuple(q[k] for k in selection_keys[:5])==(1,1,1,0,1),q
        assert q['expectedProviderSelectionRetained']==0 and q['expectedProviderSelectionPruned']==0,q
        assert len([x for x in messages if x.startswith('expected provider diagnostic backend refusal: unsupported native ABI proof for ')])==1,rows
        assert 'expected provider physical machine/ELF/ABI and return lifetime/runtime proof remain unsupported' in messages,rows
    else:
        assert tuple(q[k] for k in selection_keys)==(0,)*len(selection_keys),q
        assert q['expectedProviderSourceFunctions']==0 and 'function result/arity outside native scalar scope' in messages,rows
print('Actual strict backend ABI barrier diagnostic, pending physical/ABI/lifetime/runtime and two no-plan controls refused; no artifacts.')
