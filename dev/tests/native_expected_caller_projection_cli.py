#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected ordinary guarded projection, not lifetime/Strict/ABI admission."""
import argparse,json,re,subprocess,time
from collections import Counter
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--cx-root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True);p.add_argument('--prior',type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);cx=a.cx_root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
prior=a.prior.resolve(strict=True);old=json.loads((prior/'consumer.compile-facts.json').read_text())
old_main=next(x for x in old['functions'] if x['name']=='main')
assert old_main['nativeStrictLifetime']['unsupportedCount']==6 and old_main['stackLifetime']['unsupported']==6
assert len(old_main['localMemoryRanges'])==6 and all(x['status']==0 for x in old_main['localMemoryRanges'])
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
    out=d/(name+'.o');typed=d/(name+'.typed.json');facts=d/(name+'.compile-facts.json')
    flags=['--stats','--typed-facts='+str(typed)]
    if metadata:flags+=['--emit-compile-facts='+str(facts)]
    _,err=run(name+'-compile',[*base,*flags,'-c',fixture/(name+'.cpp'),'-o',out])
    telemetry={k:int(v) for k,v in re.findall(r'\b(expected_projection_(?:plans|reads|layout_requests|layout_successes))=(\d+)',err)}
    seen[name+'-compile']['projection']=telemetry;seen[name+'-compile']['objectBytes']=out.stat().st_size;save()
    assert telemetry==dict(zip(('expected_projection_plans','expected_projection_reads','expected_projection_layout_requests','expected_projection_layout_successes'),expected)),(name,telemetry)
    t=json.loads(typed.read_text());assert t['accepted'] and t['safety']=='ordinary-native' and not t['expectedReturnObservationsTruncated'],t
    return out,t,json.loads(facts.read_text()) if metadata else None
provider,pt,pf=compile('provider',(0,0,0,0),True)
assert len(pt['expectedReturnSites'])==3 and all(x['constructorBodyVerified'] for x in pt['expectedReturnSites'])
consumer,ct,cf=compile('consumer',(1,6,1,1),True)
sites=ct['expectedCallerSites'];assert len(sites)==4 and all(x['verified'] for x in sites) and sum(x['readCount'] for x in sites)==6,sites
assert pf['ok'] and cf['ok'] and cf['loweringDevice']=='cpu' and cf['requested']=='cpu'
main=next(x for x in cf['functions'] if x['name']=='main')
for stage in ('cfg','useDef','pointerOrigins','stackLifetime'):
    q=main[stage];assert q['status']=='computed' and q['completed'] and q['device']=='cpu' and not q['fallback'],q
rows=main['localMemoryRanges']
assert len(rows)==6 and all(x['status']==2 and x['slotBytes']==24 and x['access']==0 for x in rows),rows
slots={}
for x in rows:slots.setdefault(x['slot'],[]).append((x['offset'],x['width']))
assert Counter(tuple(sorted(v)) for v in slots.values())==Counter({((0,8),):2,((0,1),(8,8)):2}),slots
fixed=main['stackLifetime']['fixedFrameReads']
assert len(fixed)==6 and Counter((x['instruction'],x['temporary'],x['slot'],x['offset'],x['width']) for x in fixed)==Counter(
    (x['instruction'],x['temporary'],x['slot'],x['offset'],x['width']) for x in rows),fixed
assert Counter(x['depth'] for x in fixed)==Counter({2:2,3:4}),fixed
assert main['stackLifetime']['unsupported']==0 and main['nativeStrictLifetime']['unsupportedCount']==0,main
# Fixed frame classification is not lexical object initialization or
# a proof of the external result provider. Preserve actual incomplete facts.
assert main['localInitialization']['status']=='unsupported' and not cf['complete'] and not pf['complete'],main
seen['consumer-compile']['actualLocalMemoryRanges']=rows
seen['consumer-compile']['actualStackLifetime']=main['stackLifetime']
seen['consumer-compile']['actualNativeStrictLifetime']=main['nativeStrictLifetime']
seen['consumer-compile']['actualLocalInitialization']=main['localInitialization']
seen['consumer-compile']['actualMemoryEffects']=main['memoryEffects']
seen['consumer-compile']['wholeComplete']=cf['complete']
seen['consumer-compile']['providerWholeComplete']=pf['complete']
seen['consumer-compile']['priorReceipt']=str(prior)
seen['consumer-compile']['priorLocalMemoryRanges']=old_main['localMemoryRanges'];save()
symbols={x['symbol']:x for x in cf['functions']}
main_edges=[x for x in cf['callGraph']['edges'] if x['caller']==main['symbol']]
external=[x for x in main_edges if x['callee'] not in symbols]
internal=[x for x in main_edges if x['callee'] in symbols]
assert len(main_edges)==8 and len(external)==len(internal)==4,main_edges
assert len({x['callee'] for x in internal})==1,internal
bool_symbol=symbols[internal[0]['callee']]['objectName']
assert bool_symbol.endswith('cvbEv'),bool_symbol
names=('s40_return_invalid','s40_return_callback','s40_return_value')
external_names={x['name']:x['objectName'] for x in ct['indirectResults'] if x['name'] in names and not x['definition']}
assert set(external_names)==set(names),external_names
elf,_=run('consumer-elf',['readelf','-Wrs',consumer])
machine,_=run('consumer-machine',['objdump','-dr','-Mintel',consumer])
match=re.search(r'(?m)^\s*[0-9a-f]+ <main>:\s*$',machine);assert match,machine
body=re.split(r'(?m)^\s*[0-9a-f]+ <[^>]+>:\s*$|^Disassembly of section ',machine[match.end():],maxsplit=1)[0]
for name,symbol in external_names.items():
    assert len(re.findall(r'R_X86_64_\w+\s+'+re.escape(symbol)+r'-0x4\b',body))==(2 if name==names[2] else 1),(name,body)
assert len(re.findall(r'R_X86_64_\w+\s+'+re.escape(bool_symbol)+r'-0x4\b',body))==4,body
assert len(re.findall(r'\bcall\s',body))==8 and not re.search(r'\b(memcpy|memmove|movups|movdqu|xmm\d+|ymm\d+)\b',body,re.I),body
bases=sorted(set(int(x,16) for x in re.findall(r'\blea\s+rdi,\[rbp-0x([0-9a-f]+)\]',body)),key=int)
assert len(bases)==4 and all(y-x>=24 for x,y in zip(bases,bases[1:])),body
memory=Counter((w,int(o,16)) for w,o in re.findall(r'\b(BYTE|QWORD) PTR \[rbp-0x([0-9a-f]+)\]',body))
assert len(memory)==6 and all(v==1 for v in memory.values()),memory
assert sum(('QWORD',b) in memory for b in bases)==2
assert sum(('BYTE',b) in memory and ('QWORD',b-8) in memory for b in bases)==2,memory
seen['consumer-machine']['main']=body;seen['consumer-machine']['ownerFrameOffsets']=bases
seen['consumer-machine']['actualMemoryOperands']=[(w,o,n) for (w,o),n in sorted(memory.items())]
seen['consumer-machine']['mainCallEdges']=main_edges;save()
app=d/'projection.app';proof=d/'projection.link.json'
run('link',[*base,'--linker=cxclinker','--link-facts',proof,provider,consumer,'-o',app])
facts=json.loads(proof.read_text())['proof']
assert facts['accepted'] and facts['validatedInputs'] and facts['validatedImage'] and facts['executableBytes']==app.stat().st_size,facts
seen['link']['proof']=facts;save();run('target',[app],42)
for name in ('unguarded-caller','wrong-guard-caller'):
    out,t,_=compile(name,(0,0,0,0),False)
    r=t['expectedCallerSites'];assert len(r)==1 and not r[0]['verified'] and r[0]['readCount']==0,r
    assert r[0]['failure']==('guard-shape' if name=='unguarded-caller' else 'active-access'),r
print('Actual selected guarded ordinary expected scalar field projection; no Strict/ABI admission.')
