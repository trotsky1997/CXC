#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
import argparse,json,re,subprocess,time
from collections import Counter
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--cx-root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);cx=a.cx_root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
fixture=Path(__file__).resolve().parent/'fixtures/native_unexpected_constraint/main.cpp'
controls=cx/'tests/fixtures/s40-native-unexpected-fieldwise'
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23','--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding','-fno-exceptions','-nostdinc','-nostdinc++','-O0','-I',cx/'src/runtime']
seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def run(name,args,rc=0):
    argv=list(map(str,args));t=time.monotonic_ns();v=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={'argv':argv,'rc':v.returncode,'elapsedNs':time.monotonic_ns()-t}
    (d/(name+'.stdout')).write_bytes(v.stdout);(d/(name+'.stderr')).write_bytes(v.stderr);save()
    assert v.returncode==rc,(name,v.returncode,v.stderr)
    return v.stdout.decode(errors='replace'),v.stderr.decode(errors='replace')
def telemetry(name,err,expected):
    counts={k:int(v) for k,v in re.findall(r'\b(unexpected_fieldwise_\w+)=(\d+)',err)}
    seen[name]['fieldwiseTelemetry']=counts;save()
    assert counts==expected,(name,counts,expected)
obj=d/'fieldwise.obj';facts=d/'fieldwise.compile.json';typed=d/'fieldwise.typed.json'
_,err=run('ordinary-fieldwise',[*base,'--stats','--typed-facts='+str(typed),'--emit-compile-facts='+str(facts),'-c',fixture,'-o',obj])
telemetry('ordinary-fieldwise',err,{'unexpected_fieldwise_plans':1,'unexpected_fieldwise_loads':2,
    'unexpected_fieldwise_stores':2,'unexpected_fieldwise_getter_reads':2})
q=json.loads(facts.read_text());assert q['ok'] and q['loweringDevice']=='cpu',q
f=next(x for x in q['functions'] if x['name']=='main')
assert f['useDef']['completed'] and f['cfg']['completed'] and f['pointerOrigins']['completed'],f
effects=f['memoryEffects']
assert effects['localReads']==4 and effects['localWrites']==4 and effects['calls']==0 and effects['unknownReads']==0 and effects['unknownWrites']==0,effects
rows=f['localMemoryRanges']
assert len(rows)==8 and all(x['status']==2 and x['slotBytes']==16 for x in rows),rows
expected=Counter((slot,off,width,access) for slot in (0,1) for off,width in ((0,1),(8,8)) for access in (0,1))
assert Counter((x['slot'],x['offset'],x['width'],x['access']) for x in rows)==expected,rows
source_read=[x['instruction'] for x in rows if x['slot']==0 and x['access']==0]
dest_write=[x['instruction'] for x in rows if x['slot']==1 and x['access']==1]
assert max(source_read)<min(dest_write),rows
seen['ordinary-fieldwise']['actualLocalMemoryRanges']=rows
seen['ordinary-fieldwise']['actualWholeFactsComplete']=q['complete']
seen['ordinary-fieldwise']['actualMemoryEffects']=effects;save()
assert json.loads(typed.read_text())['accepted'] and obj.is_file()
elf,_=run('elf',['readelf','-Wrs',obj])
dis,_=run('physical-main',['objdump','-dr','-Mintel',obj])
match=re.search(r'(?m)^\s*[0-9a-f]+ <main>:\s*$',dis);assert match,dis
body=dis[match.end():];body=re.split(r'(?m)^\s*[0-9a-f]+ <[^>]+>:\s*$|^Disassembly of section ',body,maxsplit=1)[0]
assert not re.search(r'\b(call|memcpy|memmove|movups|movdqu|xmm\d+|ymm\d+)\b',body,re.I),body
# The body has exactly the two separately placed record regions,
# and no memory access to padding. The actual frame offsets are not
# assumed; recognize both byte/QWORD pairs and actual observed uses.
mem=Counter((width,int(off,16)) for width,off in re.findall(r'\b(BYTE|QWORD) PTR \[rbp-0x([0-9a-f]+)\]',body))
bytes_=[off for width,off in mem if width=='BYTE'];words=[off for width,off in mem if width=='QWORD']
assert len(bytes_)==2 and len(words)==2 and {off-8 for off in bytes_}==set(words),body
assert all(n>=2 for n in mem.values()),body
seen['physical-main']['body']=body;seen['physical-main']['actualMemoryOperands']=[(k[0],k[1],v) for k,v in sorted(mem.items())];save()
app=d/'fieldwise.app';link=d/'fieldwise.link.json'
run('link',[*base,'--linker=cxclinker','--link-facts',link,obj,'-o',app])
proof=json.loads(link.read_text())['proof'];assert proof['accepted'] and proof['validatedInputs'] and proof['validatedImage'],proof
seen['link']['proof']=proof;save()
run('target',[app],42)
# These formerly refused source shapes are valid ordinary syntax.
# Actual compiled fallback controls must not select the new plan.
# Never execute them; no claim about other unproved runtime shapes.
zero={k:0 for k in ('unexpected_fieldwise_plans','unexpected_fieldwise_loads','unexpected_fieldwise_stores','unexpected_fieldwise_getter_reads')}
for name in ('mutable-access','stored-reference'):
    _,err=run('ordinary-no-plan-'+name,[*base,'--stats','-c',controls/(name+'.cpp'),'-o',d/(name+'.obj')])
    telemetry('ordinary-no-plan-'+name,err,zero)
print('Actual scoped ordinary fieldwise local copy/reads; not Strict runtime/ABI.')
