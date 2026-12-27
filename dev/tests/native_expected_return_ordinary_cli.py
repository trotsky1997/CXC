#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected expected by-value return, ordinary prerequisite only."""
import argparse,json,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--cx-root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);cx=a.cx_root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
fixture=Path(__file__).resolve().parent/'fixtures/native_expected_return'
frame=cx/'src/runtime'
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23',
      '--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding',
      '-fno-exceptions','-nostdinc','-nostdinc++','-O0','-I',frame]
seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def run(name,args,rc):
    argv=list(map(str,args));t=time.monotonic_ns();v=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={'argv':argv,'rc':v.returncode,'elapsedNs':time.monotonic_ns()-t}
    (d/(name+'.stdout')).write_bytes(v.stdout);(d/(name+'.stderr')).write_bytes(v.stderr);save()
    assert v.returncode==rc,(name,v.returncode,v.stderr)
    return v.stdout.decode(errors='replace')
def dump(name,v):(d/name).write_text(json.dumps(v,indent=2)+'\n')
def rows(elf,symbol):
    return [t for t in (line.split() for line in elf.splitlines() if line.strip().endswith(symbol))
            if len(t)==8 and t[0].endswith(':')]
def reloc(elf,symbol):
    return [line for line in elf.splitlines() if re.search(r'R_X86_64_\w+',line) and
            re.search(r'\b'+re.escape(symbol)+r'\s+[+-]\s+',line)]
def body(machine,symbol):
    lines=machine.splitlines();i=next(i for i,l in enumerate(lines) if l.endswith('<'+symbol+'>:'))
    j=i+1
    while j<len(lines) and lines[j].strip():j+=1
    assert j>i+1,(symbol,machine)
    return lines[i:j]
def layout(obj,elf):
    sy=rows(elf,'s40_expected_return_layout');assert len(sy)==1,sy
    r=sy[0];assert r[2]=='48' and r[3]=='OBJECT' and r[6].isdigit(),r
    data=obj.read_bytes();assert data[:6]==b'\x7fELF\x02\x01' and struct.unpack_from('<H',data,16)[0]==1
    shoff=struct.unpack_from('<Q',data,40)[0];entsize,count=struct.unpack_from('<HH',data,58)
    index=int(r[6]);pos=int(r[1],16);assert entsize==64 and 0<index<count and shoff+entsize*count<=len(data)
    sec=shoff+index*entsize;assert struct.unpack_from('<I',data,sec+4)[0]==1
    off,size=struct.unpack_from('<QQ',data,sec+24);assert off+size<=len(data) and pos<=size and 48<=size-pos
    actual=struct.unpack_from('<6Q',data,off+pos)
    assert all(x>0 and y>0 and x%y==0 for x,y in zip(actual[::2],actual[1::2])),actual
    return dict(zip(('resultBytes','resultAlign','unexpectedBytes','unexpectedAlign','errorBytes','errorAlign'),actual))
names=('s40_return_invalid','s40_return_callback','s40_return_value')
ctors=('_ZNSt10unexpectedIN4cxrt13DispatchErrorEEC1ERKS1_',
       '_ZNSt8expectedImN4cxrt13DispatchErrorEEC1ERKSt10unexpectedIS1_E',
       '_ZNSt8expectedImN4cxrt13DispatchErrorEEC1ERKm')
actual={}
for name in ('provider','consumer'):
    obj=d/(name+'.o');typed=d/(name+'.typed.json');lf=d/(name+'.compile-facts.json')
    dep=d/(name+'.dependencies.json');diag=d/(name+'.diagnostics.json')
    run(name+'-compile',[*base,'--stats','--typed-facts='+str(typed),'--emit-compile-facts='+str(lf),
        '--dependency-facts='+str(dep),'--diagnostic-facts='+str(diag),'-c',fixture/(name+'.cpp'),'-o',obj],0)
    t=json.loads(typed.read_text());l=json.loads(lf.read_text());q=json.loads(dep.read_text())
    assert t['accepted'] and t['safety']=='ordinary-native' and Path(t['source']).resolve()==fixture/(name+'.cpp'),t
    assert l['factsSchema']=='cxc.lowir-facts.v1' and l['ok'] and l['loweringDevice']=='cpu' and l['requested']=='cpu',l
    assert q['accepted'] and q['complete'] and q['objectBytes']==obj.stat().st_size and json.loads(diag.read_text())['accepted'],q
    paths={Path(v['path']).resolve() for v in q['inputs']}
    selected=root/'sysroot/usr/lib/cxc/freestanding-headers/include/cx'
    assert {frame/'cxrt.hpp',frame/'dispatch_error.hpp',selected/'native_expected_primary.hpp',
        selected/'native_unexpected.hpp',selected/'native_expected_storage.hpp'}<=paths,paths
    assert all(v.is_relative_to(root/'sysroot') or v.is_relative_to(frame) or v.is_relative_to(fixture) for v in paths),paths
    telemetry={}
    for line in (d/(name+'-compile.stderr')).read_text().splitlines():
        if line.startswith('cppgm compile stats ') and 'mir_instructions=' in line:
            assert not telemetry,line
            telemetry={k:int(v) for k,v in re.findall(r'\b(\w+)=(\d+)\b',line)}
    elf=run(name+'-elf',['readelf','-Wrs',obj],0);machine=run(name+'-machine',['objdump','-dr',obj],0)
    functions={x['objectName']:x for x in l['functions']}
    functions_by_name={x['name']:x for x in l['functions']}
    selected_functions={}
    wanted=names if name=='provider' else ('main',)
    for key in wanted:
        fn=functions_by_name[key]
        for stage in ('cfg','useDef','pointerOrigins'):
            f=fn[stage];assert f['status']=='computed' and f['completed'] and f['device']=='cpu' and not f['fallback'],(key,stage,f)
        selected_functions[key]={'facts':fn,'machine':body(machine,fn['objectName'])}
    if name=='provider':
        for ctor in ctors:
            fn=functions[ctor]
            assert len(rows(elf,ctor))==1 and rows(elf,ctor)[0][3]=='FUNC' and rows(elf,ctor)[0][6]!='UND',ctor
            assert reloc(elf,ctor),ctor
            selected_functions[ctor]={'facts':fn,'machine':body(machine,ctor),'relocations':reloc(elf,ctor)}
        for key in names:
            fn=functions_by_name[key]
            edges=[e for e in l['callGraph']['edges'] if e['caller']==fn['symbol']]
            expected=ctors[:2] if key!=names[2] else ctors[2:]
            assert all(any(e['callee']==functions[k]['symbol'] for e in edges) for k in expected),(key,edges)
        memory_layout=layout(obj,elf)
    else:
        for key in names:
            symbol=actual['provider']['selectedFunctions'][key]['facts']['objectName']
            sy=rows(elf,symbol);assert len(sy)==1 and sy[0][6]=='UND' and reloc(elf,symbol),(symbol,sy,elf)
            selected_functions['external:'+key]={'symbol':sy[0],'relocations':reloc(elf,symbol)}
    types={x['id']:x for x in t['types']};entities={x['id']:x for x in t['entities']}
    relevant=[]
    for e in t['expressions']:
        if Path(e['file']).resolve()!=fixture/(name+'.cpp'):continue
        if name=='provider' and not (fixture/'provider.cpp').read_text().splitlines()[e['line']-1].strip().startswith('return '):continue
        relevant.append({'expression':e,'entity':entities.get(e['entityId']),'type':types[e['typeId']],
                         'conversionTarget':types.get((e.get('conversion') or {}).get('targetTypeId')),
                         'conversionResult':types.get((e.get('conversion') or {}).get('resultTypeId'))})
    if name=='provider':
        assert sum(row['type']['kind']=='class' and row['expression']['valueCategory']=='prvalue' for row in relevant)>=2,relevant
        assert any(row['expression'].get('conversion') for row in relevant),relevant
    else:
        assert all(any(row['entity'] and row['entity']['name']==key and row['expression']['directCall'] for row in relevant) for key in names),relevant
    unsupported=[{'function':fn['name'],'stage':key,'fact':v} for fn in l['functions'] for key,v in fn.items() if isinstance(v,dict) and v.get('status')=='unsupported']
    actual[name]={'objectBytes':obj.stat().st_size,'typedReturnOrUseRows':relevant,'selectedFunctions':selected_functions,
        'callGraph':l['callGraph'],'callArgumentOrigins':l['callArgumentOrigins'],'wholeLowirComplete':l['complete'],
        'wholeLowirUnsupported':unsupported,'telemetry':telemetry}
    dump('actual-observed.json',actual)
actual['physicalLayout']=memory_layout
# The measured result layout, not a guessed shape, establishes the need
# to inspect the actual lowered aggregate result convention.
if memory_layout['resultBytes']>16:
    for role in ('provider','consumer'):
        counters=actual[role]['telemetry']
        if counters:assert counters['abi_sret_results']+counters['abi_lowered_sret_results']>0,(role,counters)
dump('actual-observed.json',actual)
app=d/'return.app';proof=d/'return.link.json'
run('link',[*base,'--linker=cxclinker','--link-facts',proof,d/'provider.o',d/'consumer.o','-o',app],0)
facts=json.loads(proof.read_text())['proof'];assert facts['accepted'] and facts['validatedInputs'] and facts['validatedImage'] and facts['executableBytes']==app.stat().st_size,facts
assert Path(facts['sdkRoot']).resolve(strict=True)==root
seen['link']['proof']=facts;save()
run('target',[app],42)
# Actual expected runtime is not admitted by Strict; never execute any negative.
for name in ('provider','temporary-escape','inactive-read'):
    obj=d/(name+'.strict.o');safety=d/(name+'.safety.jsonl')
    run('strict-'+name,[*base,'--strict','--safety-report='+str(safety),'-c',fixture/(name+'.cpp'),'-o',obj],1)
    assert not obj.exists()
    q=next(x for x in map(json.loads,safety.read_text().splitlines()) if x['kind']=='summary')
    assert not q['accepted'] and q['objectBytes']==0 and not q['validatedLowIR'] and not q['validatedMachine'] and not q['validatedABI'],q
    seen['strict-'+name]['summary']=q;save()
wrong=d/'wrong-payload.o';wrongdiag=d/'wrong-payload.diagnostic.json'
run('wrong-payload',[*base,'--diagnostic-facts='+str(wrongdiag),'-c',fixture/'wrong-payload.cpp','-o',wrong],1)
assert not wrong.exists()
q=json.loads(wrongdiag.read_text());assert not q['accepted'] and q['complete'],q
print('Actual selected expected by-value ordinary provider/consumer return and target42; runtime Strict remains refused.')
