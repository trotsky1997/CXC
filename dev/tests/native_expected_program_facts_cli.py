#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual ordinary same-Program metadata only; no target replay or Strict admission."""
import argparse,json,re,subprocess,time
from collections import Counter
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--cx-root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);cx=a.cx_root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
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
obj=d/'combined.o';report=d/'program.json'
_,err=run('group-facts',[*base,'-flto=full','--stats','--emit-program-facts='+str(report),'-c',*sources,'-o',obj])
j=json.loads(report.read_text());assert j['schema']=='cxc.lowir-program-facts.v1' and j['stage']=='preopt-program-facts'
assert j['sources']==list(map(str,sources)) and 'input' not in j and j['ok'] is True
assert j['optimizationChanged'] is False and j['loweringDevice']=='cpu'
u,v=j['siteObservations'];assert [u['unit'],v['unit']]==[0,1] and not u['reads'] and not v['providers']
providers=u['providers'];reads=v['reads'];assert len(providers)==3 and len(reads)==6
ids={r['symbol'] for r in providers};assert len(ids)==3 and Counter(r['error'] for r in providers)=={True:2,False:1}
assert all(r['definition'] and r['exclusiveResultSignature'] and r['storeInstructionsObserved'] and r['line']>0 and r['column']>0 for r in providers),providers
for r in providers:
    abi=r['abi'];assert abi['voidResult'] and abi['parameters']==2 and abi['resultPointerBytes']==8 and abi['resultObjectBytes']==24
    assert [(s['offset'],s['width'],s['depth']) for s in r['stores']]==([(0,1,3),(8,8,3),(16,1,1)] if r['error'] else [(0,8,2),(16,1,1)])
    assert len({s['instruction'] for s in r['stores']})==len(r['stores'])
assert all(r['callee'] in ids and r['calleeDefinition'] and r['fixedFrameReadObserved'] and r['matchingDirectDestinationCalls']==1 and r['call'] is not None and r['line']>0 for r in reads),reads
assert len({r['caller'] for r in reads})==1 and len({r['destinationSlot'] for r in reads})==4
assert len({r['call'] for r in reads})==4 and len({r['field']['instruction'] for r in reads})==6
assert Counter((r['field']['offset'],r['field']['width'],r['field']['depth']) for r in reads)=={(0,8,2):2,(0,1,3):2,(8,8,3):2}
edges=j['callGraph']['edges'];assert all(any(e['caller']==r['caller'] and e['callee']==r['callee'] and e['instruction']==r['call'] for e in edges) for r in reads)
args=j['callArgumentOrigins']['arguments']
assert all(any(a['caller']==r['caller'] and a['callee']==r['callee'] and a['instruction']==r['call'] and a['ordinal']==0 and a['unknown'] is False and a['origins']==[{'kind':0,'id':r['destinationSlot']}] for a in args) for r in reads)
wanted={'expected_provider_plans':1,'expected_provider_returns':3,'expected_provider_stores':8,'expected_projection_plans':1,'expected_projection_reads':6}
for key,value in wanted.items():
    n=re.findall(r'\b'+key+r'=(\d+)',err);assert n==[str(value)],(key,n)
assert obj.stat().st_size>0
seen['group-facts'].update(objectBytes=obj.stat().st_size,reportBytes=report.stat().st_size,complete=j['complete'],providers=providers,reads=reads);save()
elf,_=run('physical-group',['readelf','-Ws',obj])
# The metadata identifies actual Program symbols; names are only an independent
# physical observer of this known source, not the implementation's proof rule.
for name in ('s40_return_invalid','s40_return_callback','s40_return_value','main'):
    assert any(name in line and 'FUNC' in line and ' UND ' not in line for line in elf.splitlines()),name
bad=d/'wrong.o';facts=d/'wrong.json'
_,err=run('wrong-route',[*base,'-O1','-flto=full','--emit-program-facts='+str(facts),'-c',*sources,'-o',bad],1)
assert '--emit-program-facts requires' in err and not bad.exists() and not facts.exists()
_,err=run('path-conflict',[*base,'-flto=full','--emit-program-facts='+str(bad),'-c',*sources,'-o',bad],1)
assert 'must be distinct' in err and not bad.exists()
_,err=run('single-facts-preflight',[*base,'-flto=full','--emit-compile-facts='+str(facts),'-c',*sources,'-o',bad],1)
assert '--emit-compile-facts requires one native' in err and not bad.exists() and not facts.exists()
_,err=run('interpret-route',[*base,'--interpret','--emit-program-facts='+str(facts),sources[1]],2)
assert 'program facts require native compilation mode' in err and not facts.exists()
_,err=run('primary-route',[*base,'--emit-ast','--emit-program-facts='+str(facts),sources[1],'-o',bad],2)
assert 'program facts require native compilation mode' in err and not bad.exists() and not facts.exists()
print('Actual ordered two-source preopt Program observations and physical definitions; no Strict admission or target replay.')
