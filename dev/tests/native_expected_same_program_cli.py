#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual existing ordinary -flto=full two-source Program gate; no Strict admission."""
import argparse,json,re,subprocess,time
from collections import Counter
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--cx-root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True);p.add_argument('--prior',type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);cx=a.cx_root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
prior=a.prior.resolve(strict=True);typed=json.loads((prior/'provider.typed.json').read_text())
entities={x['id']:x for x in typed['entities']}
source_rows=typed['expectedReturnSites'];assert len(source_rows)==3 and all(x['providerVerified'] for x in source_rows)
names={entities[x['providerId']]['name']:x for x in source_rows}
abi={x['name']:x for x in typed['indirectResults'] if x['name'] in names}
assert len(names)==len(abi)==3 and set(names)==set(abi)
# Previous observation gives only actual source names for this observer.
# Current same-object definitions/relocations must independently agree.
fixture=Path(__file__).resolve().parent/'fixtures/native_expected_return'
sources=[fixture/'provider.cpp',fixture/'consumer.cpp']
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
obj=d/'combined.o'
_,err=run('combined-compile',[*base,'-flto=full','--stats','-c',*sources,'-o',obj])
wanted={'expected_provider_plans':1,'expected_provider_returns':3,'expected_provider_stores':8,
        'expected_projection_plans':1,'expected_projection_reads':6,
        'expected_projection_layout_requests':1,'expected_projection_layout_successes':1}
counts={}
for key in wanted:
    n=re.findall(r'\b'+re.escape(key)+r'=(\d+)',err)
    assert len(n)==1,(key,n,err);counts[key]=int(n[0])
seen['combined-compile']['actualCounters']=counts;seen['combined-compile']['objectBytes']=obj.stat().st_size
seen['combined-compile']['priorReceipt']=str(prior);save()
assert counts==wanted,counts
elf,_=run('combined-elf',['readelf','-Wrs',obj])
machine,_=run('combined-machine',['objdump','-dr','-Mintel',obj])
def defined(symbol):
    rows=[x for x in (l.split() for l in elf.splitlines()) if len(x)==8 and x[0].endswith(':') and x[-1]==symbol]
    assert len(rows)==1 and rows[0][3]=='FUNC' and rows[0][6].isdigit() and int(rows[0][2])>0,(symbol,rows)
    return rows[0]
def body(symbol):
    match=re.search(r'(?m)^\s*[0-9a-f]+ <'+re.escape(symbol)+r'>:\s*$',machine);assert match,symbol
    return re.split(r'(?m)^\s*[0-9a-f]+ <[^>]+>:\s*$|^Disassembly of section ',machine[match.end():],maxsplit=1)[0]
symbols={name:abi[name]['objectName'] for name in names}
defs={symbol:defined(symbol) for symbol in symbols.values()}
defs['main']=defined('main')
provider={}
for name,row in names.items():
    symbol=symbols[name];b=body(symbol)
    assert not re.search(r'\b(call|memcpy|memmove|movups|movdqu|xmm\d+|ymm\d+)\b',b,re.I),b
    assert not re.search(r'R_X86_64_\w+',b),b
    fields=[(width,int(off or '0',16),value) for width,off,value in re.findall(
        r'\bmov\s+(BYTE|QWORD) PTR \[rdi(?:\+0x([0-9a-f]+))?\],([^\s]+)',b)]
    expected=[('BYTE',0),('QWORD',8),('BYTE',16)] if row['errorAlternative'] else [('QWORD',0),('BYTE',16)]
    assert [(w,o) for w,o,_ in fields]==expected,(name,b)
    assert int(fields[-1][2],0)==(0 if row['errorAlternative'] else 1)
    if row['errorAlternative']:
        enum_name=entities[row['enumeratorId']]['name'];assert enum_name in ('invalid_action','callback_failed')
        assert int(fields[0][2],0)==(0 if enum_name=='invalid_action' else 1)
    assert next(v for w,o,v in fields if w=='QWORD')=='rsi',fields
    provider[name]={'symbol':defs[symbol],'body':b,'actualStores':fields}
# Verify actual direct x86 call sites in the single object, resolving
# named physical relocations or direct same-section addresses against
# current symbol definitions. Do not use prior graph-local JSON identities.
main=body('main');lines=main.splitlines()
provider_calls=[];calls=0
for i,line in enumerate(lines):
    m=re.search(r'^\s*([0-9a-f]+):\s+(e8(?:\s+[0-9a-f]{2}){4})\s+call\s+([0-9a-f]+)\s+<([^>]+)>',line)
    if not m:continue
    calls+=1;at=int(m.group(1),16);target=int(m.group(3),16);label=m.group(4)
    reloc=re.search(r'R_X86_64_(?:PLT32|PC32)\s+(\S+?)-0x4\b',lines[i+1]) if i+1<len(lines) else None
    if reloc and reloc.group(1) in defs and reloc.group(1)!='main':
        dest=reloc.group(1);mode='same-object-relocation'
    elif not reloc and label in defs and label!='main':
        dest=label;assert defs[dest][6]==defs['main'][6] and int(defs[dest][1],16)==target,(line,defs[dest]);mode='same-section-direct'
    else:continue
    provider_calls.append({'instructionOffset':at,'target':dest,'mode':mode,'callLine':line,'relocationLine':lines[i+1] if reloc else None})
assert calls==8,main
expect=Counter({symbols['s40_return_invalid']:1,symbols['s40_return_callback']:1,symbols['s40_return_value']:2})
assert Counter(x['target'] for x in provider_calls)==expect,provider_calls
mem=Counter((w,int(o,16)) for w,o in re.findall(r'\b(BYTE|QWORD) PTR \[rbp-0x([0-9a-f]+)\]',main))
assert sum(mem.values())==6 and len(mem)==6,main
seen['combined-machine']['actualDefinitions']=defs;seen['combined-machine']['provider']=provider
seen['combined-machine']['main']=main;seen['combined-machine']['actualProviderCalls']=provider_calls
seen['combined-machine']['mainMemoryOperands']=[(w,o,n) for (w,o),n in sorted(mem.items())];save()
app=d/'combined.app';link=d/'combined.link.json'
run('link',[*base,'--linker=cxclinker','--link-facts',link,obj,'-o',app])
proof=json.loads(link.read_text())['proof'];assert proof['accepted'] and proof['validatedInputs'] and proof['validatedImage'] and proof['executableBytes']==app.stat().st_size,proof
seen['link']['proof']=proof;save();run('target',[app],42)
# Existing multi-source compile-facts route is actually unsupported; do
# not pretend the combined artifact already has same-Program typed facts.
no_obj=d/'unsupported-facts.o';facts=d/'unsupported-facts.json'
_,neg=run('multi-source-facts-refused',[*base,'-flto=full','--emit-compile-facts='+str(facts),'-c',*sources,'-o',no_obj],1)
assert '--emit-compile-facts requires one native -c, -S or -fsyntax-only input' in neg,neg
assert not no_obj.exists() and not facts.exists(),(no_obj,facts)
print('Actual ordinary same Program two-source object and internal target42; multi-source facts remain unsupported; no Strict admission.')
