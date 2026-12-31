#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected provider fieldwise ordinary return. No Strict/ABI admission."""
import argparse,json,re,subprocess,time
from collections import Counter
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--cx-root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);cx=a.cx_root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
fixture=Path(__file__).resolve().parent/'fixtures/native_expected_return'
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23',
      '--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding',
      '-fno-exceptions','-nostdinc','-nostdinc++','-O0','-I',cx/'src/runtime']
seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def run(name,args,rc=0):
    argv=list(map(str,args));t=time.monotonic_ns();v=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={'argv':argv,'rc':v.returncode,'elapsedNs':time.monotonic_ns()-t}
    (d/(name+'.stdout')).write_bytes(v.stdout);(d/(name+'.stderr')).write_bytes(v.stderr);save()
    assert v.returncode==rc,(name,v.returncode,v.stderr)
    return v.stdout.decode(errors='replace'),v.stderr.decode(errors='replace')
def compile(name,expected,metadata):
    obj=d/(name+'.o');typed=d/(name+'.typed.json');facts=d/(name+'.compile-facts.json')
    flags=['--stats','--typed-facts='+str(typed)]
    if metadata:flags+=['--emit-compile-facts='+str(facts)]
    _,err=run(name+'-compile',[*base,*flags,'-c',fixture/(name+'.cpp'),'-o',obj])
    counts={k:int(v) for k,v in re.findall(r'\b(expected_provider_\w+)=(\d+)',err)}
    seen[name+'-compile']['provider']=counts;seen[name+'-compile']['objectBytes']=obj.stat().st_size;save()
    assert counts==dict(zip(('expected_provider_plans','expected_provider_returns','expected_provider_stores'),expected)),(name,counts)
    q=json.loads(typed.read_text());assert q['accepted'] and q['safety']=='ordinary-native' and not q['expectedReturnObservationsTruncated'],q
    return obj,q,json.loads(facts.read_text()) if metadata else None,err
provider,pt,pf,_=compile('provider',(1,3,8),True)
rows=pt['expectedReturnSites'];assert len(rows)==3 and all(x['providerVerified'] for x in rows),rows
entities={x['id']:x for x in pt['entities']};actual_names={entities[x['providerId']]['name']:x for x in rows}
assert len(actual_names)==3 and sum(x['errorAlternative'] for x in rows)==2
abi={x['name']:x for x in pt['indirectResults'] if x['name'] in actual_names}
assert set(abi)==set(actual_names) and all(x['definition'] and x['hasBody'] and x['voidResult'] and x['exclusiveResult'] and x['objectBytes']==24 and x['pointerBytes']==8 and x['parameterCount']==2 for x in abi.values()),abi
assert pf['ok'] and pf['loweringDevice']=='cpu' and pf['requested']=='cpu'
functions={x['name']:x for x in pf['functions']}
elf,_=run('provider-elf',['readelf','-Wrs',provider])
machine,_=run('provider-machine',['objdump','-dr','-Mintel',provider])
actual={}
for name,row in actual_names.items():
    fn=functions[name];sym=abi[name]['objectName'];assert fn['objectName']==sym and fn['symbol']==abi[name]['symbol'],fn
    assert not [x for x in pf['callGraph']['edges'] if x['caller']==fn['symbol']],pf['callGraph']
    for stage in ('cfg','useDef','pointerOrigins'):
        f=fn[stage];assert f['status']=='computed' and f['completed'] and f['device']=='cpu' and not f['fallback'],f
    stores=[x for x in fn['localMemoryRanges'] if x['access']==1 and x['temporary']!=4294967295]
    expected_widths=Counter([1,8,1] if row['errorAlternative'] else [8,1])
    assert Counter(x['width'] for x in stores)==expected_widths,stores
    # Independent actual use-def trace of each destination address back
    # to parameter0 (actual exclusive result). It does not assert unknown
    # external origins or initialization are solved.
    edges=fn['useDef']['uses'];paths=[]
    for store in stores:
        target=store['temporary'];use=store['instruction'];chain=[]
        for _ in range(4):
            edge=[x for x in edges if x['instruction']==use and x['value']==target]
            assert len(edge)==1,edge
            edge=edge[0];chain.append(edge)
            if edge['definitionKind']=='parameter':
                assert edge['value']==0,chain;break
            assert edge['definitionKind']=='instruction',chain
            use=edge['definition'];operand=[x for x in edges if x['instruction']==use]
            assert len(operand)==1,operand
            target=operand[0]['value']
        else:raise AssertionError(chain)
        paths.append(chain)
    assert Counter(len(p)-1 for p in paths)==Counter([3,3,1] if row['errorAlternative'] else [2,1]),paths
    match=re.search(r'(?m)^\s*[0-9a-f]+ <'+re.escape(sym)+r'>:\s*$',machine);assert match,sym
    body=re.split(r'(?m)^\s*[0-9a-f]+ <[^>]+>:\s*$|^Disassembly of section ',machine[match.end():],maxsplit=1)[0]
    assert not re.search(r'\b(call|memcpy|memmove|movups|movdqu|xmm\d+|ymm\d+)\b',body,re.I),body
    assert not re.search(r'R_X86_64_\w+',body),body
    # Actual incoming destination is RDI; allow a single observed direct
    # transfer to callee-saved register, never arbitrary memory base.
    assert len(re.findall(r'\bmov\s+QWORD PTR \[rbp-0x8\],rdi\b',body))==1,body
    assert len(re.findall(r'\bmov\s+rax,QWORD PTR \[rbp-0x8\]',body))==1,body
    bases={'rdi'}
    copies=re.findall(r'\bmov\s+(r(?:bx|12|13|14|15)),rdi\b',body)
    assert len(copies)<=1,body
    bases.update(copies)
    physical=[]
    for width,reg,offset,value in re.findall(r'\bmov\s+(BYTE|QWORD) PTR \[(r[a-z0-9]+)(?:\+0x([0-9a-f]+))?\],([^\s]+)',body):
        if reg=='rbp':continue
        assert reg in bases,body
        physical.append((width,int(offset or '0',16),value))
    want=[('BYTE',0),('QWORD',8),('BYTE',16)] if row['errorAlternative'] else [('QWORD',0),('BYTE',16)]
    assert [(w,o) for w,o,_ in physical]==want,(name,physical,body)
    assert int(physical[-1][2],0)==(0 if row['errorAlternative'] else 1),physical
    if row['errorAlternative']:
        enum_name=entities[row['enumeratorId']]['name']
        assert enum_name in ('invalid_action','callback_failed')
        assert int(physical[0][2],0)==(0 if enum_name=='invalid_action' else 1),physical
    actual[name]={'useDefAddressPaths':paths,'actualDestinationStores':stores,'actualMachineStores':physical,
        'mainBody':body,'actualSignature':abi[name],'localInitialization':fn['localInitialization'],
        'actualStackLifetime':fn['stackLifetime']}
seen['provider-compile']['actualProviderBodies']=actual;seen['provider-compile']['wholeComplete']=pf['complete'];save()
consumer,ct,cf,err=compile('consumer',(0,0,0),True)
projection={k:int(v) for k,v in re.findall(r'\b(expected_projection_(?:plans|reads|layout_requests|layout_successes))=(\d+)',err)}
assert projection=={'expected_projection_plans':1,'expected_projection_reads':6,'expected_projection_layout_requests':1,'expected_projection_layout_successes':1},projection
assert len(ct['expectedCallerSites'])==4 and all(x['verified'] for x in ct['expectedCallerSites'])
main=next(x for x in cf['functions'] if x['name']=='main')
assert len(main['stackLifetime']['fixedFrameReads'])==6 and main['stackLifetime']['unsupported']==0,main
assert main['localInitialization']['status']=='unsupported' and not cf['complete'],main
seen['consumer-compile']['projection']=projection;seen['consumer-compile']['fixedFrameReads']=main['stackLifetime']['fixedFrameReads'];save()
app=d/'provider-fieldwise.app';link=d/'provider-fieldwise.link.json'
run('link',[*base,'--linker=cxclinker','--link-facts',link,provider,consumer,'-o',app])
proof=json.loads(link.read_text())['proof'];assert proof['accepted'] and proof['validatedInputs'] and proof['validatedImage'] and proof['executableBytes']==app.stat().st_size,proof
seen['link']['proof']=proof;save();run('target',[app],42)
for name in ('provider-extra-statement','provider-wrong-source'):
    obj,q,_,_=compile(name,(0,0,0),False)
    rows=q['expectedReturnSites'];assert len(rows)==1 and not rows[0]['providerVerified'] and rows[0]['constructorBodyVerified'],rows
    assert rows[0]['providerFailure']==('provider-lexical-body' if name=='provider-extra-statement' else 'provider-parameter'),rows
print('Actual exact selected provider fieldwise ordinary return and internal target42; no Strict/ABI admission.')
