#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected expected caller active-alternative source observation."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--cx-root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True);p.add_argument('--prior',type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);cx=a.cx_root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
prior=a.prior.resolve(strict=True);old=json.loads((prior/'actual-observed.json').read_text())
assert len(old['provider']['sites'])==3 and len(old['consumer']['calls'])==4
previous={x['name']:x for x in old['consumer']['selectedIndirectResults']}
assert len(previous)==3
fixture=Path(__file__).resolve().parent/'fixtures/native_expected_return'
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23',
      '--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding',
      '-fno-exceptions','-nostdinc','-nostdinc++','-O0','-I',cx/'src/runtime']
seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
for name in ('consumer','unguarded-caller','wrong-guard-caller'):
    obj=d/(name+'.o');typed=d/(name+'.typed.json')
    argv=list(map(str,[*base,'--typed-facts='+str(typed),'-c',fixture/(name+'.cpp'),'-o',obj]))
    t=time.monotonic_ns();v=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={'argv':argv,'rc':v.returncode,'elapsedNs':time.monotonic_ns()-t}
    (d/(name+'.stdout')).write_bytes(v.stdout);(d/(name+'.stderr')).write_bytes(v.stderr);save()
    assert v.returncode==0,(name,v.returncode,v.stderr)
    q=json.loads(typed.read_text());assert q['accepted'] and q['safety']=='ordinary-native' and not q['expectedReturnObservationsTruncated'] and not q['indirectResultsTruncated'],q
    sites=q['expectedCallerSites'];calls=q['expectedResultCalls'];entities={x['id']:x for x in q['entities']}
    seen[name]['objectBytes']=obj.stat().st_size;seen[name]['sites']=sites;seen[name]['calls']=calls;save()
    if name=='consumer':
        assert len(sites)==4 and all(x['verified'] and x['failure'] is None for x in sites),sites
        assert len(calls)==4 and len({x['destinationId'] for x in sites})==4 and len({x['callerId'] for x in sites})==1,sites
        assert all(entities[x['destinationId']]['kind']=='variable' and entities[x['callerId']]['kind']=='function' for x in sites),sites
        assert {x['calleeId'] for x in sites}=={x['entityId'] for x in calls},(sites,calls)
        assert len({x['expectedClassId'] for x in sites})==len({x['tagMemberId'] for x in sites})==len({x['storageMemberId'] for x in sites})==len({x['booleanGetterId'] for x in sites})==1,sites
        values=[x for x in sites if x['guardBit']==1];errors=[x for x in sites if x['guardBit']==0]
        assert len(values)==len(errors)==2 and sum(x['readCount'] for x in sites)==6,sites
        assert all(x['readCount']==1 and x['leaf0Id'] is None and x['leaf1Id'] is None and entities[x['activeMemberId']]['name']=='value' for x in values),values
        assert all(x['readCount']==2 and entities[x['activeMemberId']]['name']=='error' and
                   entities[x['leaf0Id']]['name']=='kind' and entities[x['leaf1Id']]['name']=='index' for x in errors),errors
        abi={x['name']:x for x in q['indirectResults'] if x['name'] in previous}
        assert set(abi)==set(previous),abi
        for key,x in abi.items():
            assert x['objectName']==previous[key]['objectName'] and not x['definition'] and not x['hasBody'] and x['voidResult'] and x['exclusiveResult'],x
            # Prior real caller destinations/relocations retained; no
            # claim that a current source observation revalidates ABI.
            count=sum(entities[s['calleeId']]['name']==key for s in sites)
            assert count==len(previous[key]['actualDestinationOrigins'])==len(previous[key]['actualRelocations']),key
        seen[name]['actualCurrentDeclarations']=abi;seen[name]['priorPhysicalReceipt']=str(prior);save()
    else:
        assert len(sites)==1 and len(calls)==1 and not sites[0]['verified'],sites
        assert sites[0]['failure']==('guard-shape' if name=='unguarded-caller' else 'active-access'),sites
        assert sites[0]['readCount']==0 and sites[0]['activeGetterId'] is None and sites[0]['activeMemberId'] is None,sites
print('Actual selected expected caller guarded reads and two compile-only negatives; no link or execution.')
