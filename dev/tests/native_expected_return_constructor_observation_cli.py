#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected constructor source plan observation, no runtime admission."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--cx-root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True);p.add_argument('--prior',type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);cx=a.cx_root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
prior=a.prior.resolve(strict=True);old=json.loads((prior/'actual-observed.json').read_text())
assert len(old['provider']['sites'])==3 and len(old['consumer']['calls'])==4
fixture=Path(__file__).resolve().parent/'fixtures/native_expected_return'
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23',
      '--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding',
      '-fno-exceptions','-nostdinc','-nostdinc++','-O0','-I',cx/'src/runtime']
seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
for name in ('provider','wrong-constructor-tag','extra-constructor-body'):
    obj=d/(name+'.o');typed=d/(name+'.typed.json')
    argv=list(map(str,[*base,'--typed-facts='+str(typed),'-c',fixture/(name+'.cpp'),'-o',obj]))
    t=time.monotonic_ns();v=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={'argv':argv,'rc':v.returncode,'elapsedNs':time.monotonic_ns()-t}
    (d/(name+'.stdout')).write_bytes(v.stdout);(d/(name+'.stderr')).write_bytes(v.stderr);save()
    assert v.returncode==0,(name,v.returncode,v.stderr)
    q=json.loads(typed.read_text());assert q['accepted'] and q['safety']=='ordinary-native' and not q['expectedReturnObservationsTruncated'],q
    sites=q['expectedReturnSites'];seen[name]['objectBytes']=obj.stat().st_size;seen[name]['sites']=sites;save()
    entities={x['id']:x for x in q['entities']};types={x['id']:x for x in q['types']}
    if name=='provider':
        assert len(sites)==3 and all(x['constructorBodyVerified'] and x['constructorFailure'] is None for x in sites),sites
        errors=[x for x in sites if x['errorAlternative']];value=[x for x in sites if not x['errorAlternative']]
        assert len(errors)==2 and len(value)==1,sites
        assert len({x['storageMemberId'] for x in sites})==len({x['tagMemberId'] for x in sites})==1,sites
        assert len({x['activeMemberId'] for x in errors})==1 and value[0]['activeMemberId']!=errors[0]['activeMemberId'],sites
        assert all(x['constructorInitCount']==2 and entities[x['sourceParameterId']]['kind']=='parameter' for x in sites),sites
        assert all(x['tagBits']==0 and x['selectedGetterId'] and x['recordCopyId'] and
                   x['activeTypeId']==x['errorTypeId'] and entities[x['activeMemberId']]['name']=='error' for x in errors),errors
        x=value[0]
        assert x['tagBits']==1 and x['selectedGetterId'] is None and x['recordCopyId'] is None and x['activeTypeId']==x['valueTypeId'] and entities[x['activeMemberId']]['name']=='value',x
    else:
        # Deliberately well-formed but wrong tag/extra body. Preserve the
        # previously selected source row; the new body gate must refuse.
        assert len(sites)==1 and not sites[0]['constructorBodyVerified'],sites
        assert sites[0]['constructorFailure']==('tag-value' if name=='wrong-constructor-tag' else 'constructor-shape'),sites
        assert all(sites[0][k] is None for k in ('storageMemberId','tagMemberId','activeMemberId','selectedGetterId','recordCopyId')),sites
print('Actual selected expected constructor body observations and two distinct structural controls; no link or execution.')
