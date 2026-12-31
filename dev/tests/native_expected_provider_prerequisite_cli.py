#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Observe actual whole provider return source prerequisite; no link/target/admission."""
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
for name in ('provider','provider-extra-statement','provider-wrong-source'):
    obj=d/(name+'.o');typed=d/(name+'.typed.json')
    args=list(map(str,[*base,'--typed-facts='+str(typed),'-c',fixture/(name+'.cpp'),'-o',obj]))
    t=time.monotonic_ns();v=subprocess.run(args,cwd=d,capture_output=True,timeout=120)
    seen[name]={'argv':args,'rc':v.returncode,'elapsedNs':time.monotonic_ns()-t}
    (d/(name+'.stdout')).write_bytes(v.stdout);(d/(name+'.stderr')).write_bytes(v.stderr);save()
    assert v.returncode==0,(name,v.stderr)
    q=json.loads(typed.read_text());assert q['accepted'] and q['safety']=='ordinary-native' and not q['expectedReturnObservationsTruncated'],q
    rows=q['expectedReturnSites'];seen[name]['actualRows']=rows;seen[name]['objectBytes']=obj.stat().st_size;save()
    assert all(x['constructorBodyVerified'] and x['providerAttempted'] for x in rows),rows
    if name=='provider':
        assert len(rows)==3 and all(x['providerVerified'] and x['providerFailure'] is None and x['providerStatementCount']==1 for x in rows),rows
        assert len({x['providerId'] for x in rows})==3 and len({x['providerParameterId'] for x in rows})==3,rows
        assert all(x['providerParameterId']==x['dynamicEntityId'] for x in rows),rows
        errors=[x for x in rows if x['errorAlternative']];values=[x for x in rows if not x['errorAlternative']]
        assert len(errors)==2 and len(values)==1 and len({x['enumeratorId'] for x in errors})==2,rows
        assert all(x['innerFieldId'] and x['innerParameterId'] and x['innerCopyId'] and x['innerCopyId']==x['recordCopyId'] and
                   x['innerInitCount']==1 and x['providerDestructorCount']==4 and x['unexpectedDestructorId'] for x in errors),errors
        assert all(x['expectedDestructorId'] and x['storageDestructorId'] and x['recordDestructorId'] for x in rows),rows
        y=values[0];assert y['innerInitCount']==0 and y['providerDestructorCount']==3 and not y['innerFieldId'] and not y['unexpectedDestructorId'],y
        assert len({x['expectedDestructorId'] for x in rows})==len({x['storageDestructorId'] for x in rows})==len({x['recordDestructorId'] for x in rows})==1,rows
    else:
        assert len(rows)==1 and not rows[0]['providerVerified'],rows
        assert rows[0]['providerFailure']==('provider-lexical-body' if name=='provider-extra-statement' else 'provider-parameter'),rows
        assert rows[0]['innerInitCount']==0 and rows[0]['providerDestructorCount']==0,rows
print('Actual selected provider source prerequisite and two structural controls; no link or execution.')
