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
safety=d/'fieldwise.safety.jsonl';dep=d/'fieldwise.dependencies.json'
_,err=run('strict-fieldwise',[*base,'--strict','--safety-report='+str(safety),'--dependency-facts='+str(dep),
    '--stats','--typed-facts='+str(typed),'--emit-compile-facts='+str(facts),'-c',fixture,'-o',obj])
report=[json.loads(x) for x in safety.read_text().splitlines()]
s=next(x for x in report if x['kind']=='summary')
seen['strict-fieldwise']['report']=report;save()
assert s['accepted'] and all(s[k] for k in ('validatedLowIR','validatedMachine','validatedABI','validatedObject','unexpectedMachineVerified'))
assert not s['unexpectedLowirPending'] and s['objectBytes']==obj.stat().st_size
expected={'unexpectedSourceRulePrimaries':1,'unexpectedSourceRuleGuides':1,'unexpectedSourceRuleAliases':2,
    'unexpectedSourceRuleOwners':1,'unexpectedSourceRuleReads':2,'unexpectedLowirPlans':1,'unexpectedLowirRegions':4,
    'unexpectedLowirLoads':2,'unexpectedLowirStores':2,'unexpectedLowirGetterReads':2,'unexpectedLowirCompares':2,
    'objectMemoryRegions':4,'objectFieldReads':4,'objectFieldWrites':4,'integerRuleChecks':2,'integerRuleProved':2,
    'enumLowirComparisons':1,'wideLowirComparisons':1,'functions':1,'sourceFunctionsChecked':1,'abiFunctions':1,
    'machineFunctions':1,'unexpectedMachineFunctions':1,'unexpectedMachineRegions':4,'unexpectedMachineLoads':2,
    'unexpectedMachineStores':4,'unexpectedMachineCompares':2,'unexpectedMachineBranches':4,'unexpectedMachineReturns':3,
    'unexpectedMachineBytes':s['machineCodeBytes'],'unexpectedMachineInstructions':s['machineInstructions']}
for k,v in expected.items():assert s[k]==v,(k,s[k],v)
dq=json.loads(dep.read_text());inputs={Path(x['path']).resolve(strict=True) for x in dq['inputs']}
assert dq['accepted'] and dq['complete'] and fixture.resolve() in inputs
assert (cx/'src/runtime/dispatch_error.hpp').resolve(strict=True) in inputs
assert any(str(x).endswith('/cx/native_unexpected.hpp') and x.is_relative_to(root) for x in inputs)
assert not any(str(x).endswith('/cx/native_expected.hpp') for x in inputs)
telemetry('strict-fieldwise',err,{'unexpected_fieldwise_plans':1,'unexpected_fieldwise_loads':2,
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
seen['strict-fieldwise']['actualLocalMemoryRanges']=rows
seen['strict-fieldwise']['actualWholeFactsComplete']=q['complete']
seen['strict-fieldwise']['actualMemoryEffects']=effects;save()
assert json.loads(typed.read_text())['accepted'] and obj.is_file()
elf,_=run('elf',['readelf','-Wrs',obj])
assert re.search(r'\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+main\s*$',elf,re.M) and ".rela.text" not in elf,elf
names,_=run('defined',['nm','--defined-only',obj]);assert len(names.splitlines())==1 and names.split()[-1]=='main',names
undefined,_=run('undefined',['nm','--undefined-only',obj]);assert not undefined.strip(),undefined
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
for name in ('mutable-access','stored-reference','reference-escape','owner-copy','uninitialized-source','padding-observation'):
    refused=d/(name+'.obj');neg=d/(name+'.safety.jsonl')
    run(name,[*base,'--strict','--safety-report='+str(neg),'-c',controls/(name+'.cpp'),'-o',refused],1)
    rows=[json.loads(x) for x in neg.read_text().splitlines()]
    seen[name]['report']=rows;save()
    q=next(x for x in rows if x['kind']=='summary')
    assert not q['accepted'] and not refused.exists() and not q['validatedLowIR'] and not q['validatedMachine']
    assert not q['validatedABI'] and not q['validatedObject'] and not q['unexpectedLowirPending']
    assert not q['unexpectedMachineVerified'] and q['unexpectedMachineFunctions']==0 and q['unexpectedSourceEnrollments']==0
print('Actual exact local unexpected Strict source/LowIR/machine/ABI/ELF/internal link/target42, six source controls refused.')
