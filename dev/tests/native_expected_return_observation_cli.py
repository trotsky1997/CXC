#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Observe actual selected return chain and indirect-result boundaries only."""
import argparse,json,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--cx-root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True);p.add_argument('--prior',type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);cx=a.cx_root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
prior=a.prior.resolve(strict=True);old=json.loads((prior/'observations.json').read_text());previous=json.loads((prior/'actual-observed.json').read_text())
assert old['target']['rc']==42 and old['link']['proof']['accepted']
fixture=Path(__file__).resolve().parent/'fixtures/native_expected_return'
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23',
      '--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding',
      '-fno-exceptions','-nostdinc','-nostdinc++','-O0','-I',cx/'src/runtime']
seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def run(name,args):
    argv=list(map(str,args));t=time.monotonic_ns();v=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={'argv':argv,'rc':v.returncode,'elapsedNs':time.monotonic_ns()-t}
    (d/(name+'.stdout')).write_bytes(v.stdout);(d/(name+'.stderr')).write_bytes(v.stderr);save()
    assert v.returncode==0,(name,v.returncode,v.stderr)
    return v.stdout.decode(errors='replace')
def rows(elf,symbol):
    return [x for x in (l.split() for l in elf.splitlines() if l.strip().endswith(symbol)) if len(x)==8 and x[0].endswith(':')]
def relocs(elf,symbol):
    return [l for l in elf.splitlines() if re.search(r'R_X86_64_\w+',l) and re.search(r'\b'+re.escape(symbol)+r'\s+[+-]\s+',l)]
def layout(obj,elf):
    sy=rows(elf,'s40_expected_return_layout');assert len(sy)==1,sy
    r=sy[0];assert r[2]=='48' and r[3]=='OBJECT' and r[6].isdigit(),r
    data=obj.read_bytes();assert data[:6]==b'\x7fELF\x02\x01' and struct.unpack_from('<H',data,16)[0]==1
    shoff=struct.unpack_from('<Q',data,40)[0];entsize,count=struct.unpack_from('<HH',data,58)
    index=int(r[6]);pos=int(r[1],16);assert entsize==64 and 0<index<count and shoff+entsize*count<=len(data)
    sec=shoff+index*entsize;assert struct.unpack_from('<I',data,sec+4)[0]==1
    off,size=struct.unpack_from('<QQ',data,sec+24);assert off+size<=len(data) and pos<=size and 48<=size-pos
    return dict(zip(('resultBytes','resultAlign','unexpectedBytes','unexpectedAlign','errorBytes','errorAlign'),
        struct.unpack_from('<6Q',data,off+pos)))
names=('s40_return_invalid','s40_return_callback','s40_return_value')
actual={}
for role in ('provider','consumer'):
    obj=d/(role+'.o');typed=d/(role+'.typed.json');lf=d/(role+'.compile-facts.json')
    run(role+'-compile',[*base,'--typed-facts='+str(typed),'--emit-compile-facts='+str(lf),
                         '-c',fixture/(role+'.cpp'),'-o',obj])
    t=json.loads(typed.read_text());l=json.loads(lf.read_text())
    assert t['accepted'] and t['safety']=='ordinary-native' and Path(t['source']).resolve()==fixture/(role+'.cpp'),t
    assert not t['expectedReturnObservationsTruncated'] and not t['indirectResultsTruncated'],t
    assert l['ok'] and l['factsSchema']=='cxc.lowir-facts.v1' and l['loweringDevice']=='cpu',l
    types={x['id']:x for x in t['types']};entities={x['id']:x for x in t['entities']}
    # Interned identity links must agree within this actual translation unit.
    sites=t['expectedReturnSites'];calls=t['expectedResultCalls']
    if role=='provider':
        assert len(sites)==3 and len(calls)==0,sites
        errors=[x for x in sites if x['errorAlternative']];value=[x for x in sites if not x['errorAlternative']]
        assert len(errors)==2 and len(value)==1,sites
        assert len({x['expectedClassId'] for x in sites})==len({x['resultTypeId'] for x in sites})==1,sites
        assert all(entities[x['expectedClassId']]['typeId']==x['resultTypeId'] and
                   entities[x['outerConstructorId']]['kind']=='function' and
                   entities[x['outerPatternId']]['kind']=='function' and
                   types[x['valueTypeId']]['fundamental']=='unsigned long int' and
                   types[x['errorTypeId']]['kind']=='class' for x in sites),sites
        assert {entities[x['enumeratorId']]['name'] for x in errors}=={'invalid_action','callback_failed'},errors
        assert len({x['outerConstructorId'] for x in errors})==1 and len({x['unexpectedConstructorId'] for x in errors})==1,errors
        assert value[0]['outerConstructorId']!=errors[0]['outerConstructorId'] and value[0]['errorArgument'] is None,sites
        for x in sites:
            assert entities[x['dynamicEntityId']]['kind']=='parameter',x
            r=x['resultArgument'];assert r['form']==1 and types[r['targetTypeId']]['kind']=='lvalue-reference',x
        for x in errors:
            assert x['operandCategory']=='prvalue' and x['guideId'] and x['selectedGuideId'] and x['unexpectedPatternId'],x
            r=x['errorArgument'];assert r['form']==1 and types[r['targetTypeId']]['kind']=='lvalue-reference',x
        assert value[0]['operandCategory']=='xvalue',value
    else:
        assert len(sites)==0 and len(calls)==4,calls
        assert len({x['expectedClassId'] for x in calls})==len({x['resultTypeId'] for x in calls})==1,calls
        assert sorted(entities[x['entityId']]['name'] for x in calls)==sorted([names[0],names[1],names[2],names[2]]),calls
        assert all(entities[x['expectedClassId']]['typeId']==x['resultTypeId'] for x in calls),calls
    elf=run(role+'-elf',['readelf','-Wrs',obj])
    if role=='provider':
        actual_layout=layout(obj,elf);assert actual_layout==previous['physicalLayout'],actual_layout
    selected=[x for x in t['indirectResults'] if x['name'] in names]
    assert len(selected)==3 and {x['name'] for x in selected}==set(names),t['indirectResults']
    for x in selected:
        assert x['definition']==x['hasBody']==(role=='provider'),x
        assert x['voidResult'] and x['exclusiveResult'] and x['parameterCount']==2 and x['pointerBytes']==8,x
        assert x['objectBytes']==actual_layout['resultBytes'],x
        sy=rows(elf,x['objectName']);assert len(sy)==1 and (sy[0][6]!='UND')==(role=='provider'),(x,sy)
        if role=='consumer':
            refs=relocs(elf,x['objectName']);assert len(refs)==(2 if x['name']==names[2] else 1),(x,refs)
            origins=[o for o in l['callArgumentOrigins']['arguments'] if o['callee']==x['symbol'] and o['ordinal']==0]
            assert len(origins)==len(refs) and all(not o['unknown'] and len(o['origins'])==1 for o in origins),(x,origins)
            x['actualDestinationOrigins']=origins;x['actualRelocations']=refs
    actual[role]={'objectBytes':obj.stat().st_size,'sites':sites,'calls':calls,'selectedIndirectResults':selected,
        'wholeLowirComplete':l['complete']}
    (d/'actual-observed.json').write_text(json.dumps(actual,indent=2)+'\n')
actual['physicalLayout']=actual_layout;actual['priorTargetReceipt']=str(prior)
(d/'actual-observed.json').write_text(json.dumps(actual,indent=2)+'\n')
print('Actual selected expected return and exclusive indirect-result metadata observed; prior ordinary target retained, no new admission.')
