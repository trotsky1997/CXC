#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exact origin-local value demand controls; no runtime expected admission."""
import argparse,json,re,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--cx-root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True);p.add_argument('--object-suffix',choices=('.obj','.o'),default='.obj');p.add_argument('--strict-only',action='store_true')
a=p.parse_args();root=a.root.resolve(strict=True);cx=a.cx_root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
fixture=Path(__file__).resolve().parent/'fixtures/native_expected_primary_constraint'
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23',
      '--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding','-fno-exceptions',
      '-nostdinc','-nostdinc++','-O0','-I',cx/'src/runtime']
seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def run(name,args,rc):
    argv=list(map(str,args));t=time.monotonic_ns();v=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={'argv':argv,'rc':v.returncode,'elapsedNs':time.monotonic_ns()-t}
    (d/(name+'.stdout')).write_bytes(v.stdout);(d/(name+'.stderr')).write_bytes(v.stderr);save()
    assert v.returncode==rc,(name,v.returncode,v.stderr)
    return v.stdout.decode(errors='replace')
for name in ('origin','prior-address','later-reference'):
    obj=d/(name+'.strict'+a.object_suffix);safety=d/(name+'.safety.jsonl');diag=d/(name+'.diagnostic.json')
    tag='strict-'+name
    run(tag,[*base,'--strict','--safety-report='+str(safety),'--diagnostic-facts='+str(diag),'-c',fixture/(name+'.cpp'),'-o',obj],1)
    assert not obj.exists()
    rows=[json.loads(x) for x in safety.read_text().splitlines()];seen[tag]['report']=rows;save()
    q=next(x for x in rows if x['kind']=='summary')
    assert not q['accepted'] and q['objectBytes']==0 and not q['validatedLowIR'] and not q['validatedMachine'] and not q['validatedABI'] and not q['validatedObject'],q
    prior=name=='prior-address';retained=name!='origin'
    expected={'expectedPrimaryConstraintObservations':2,'expectedPrimaryConstraintValueSites':1,'expectedPrimaryConstraintErrorSites':1,
        'expectedPrimaryConstraintCompleteSuffixes':2,'expectedPrimaryConstraintNewDemands':1 if prior else 2,
        'expectedPrimaryConstraintNewSelected':1 if prior else 2,'expectedPrimaryConstraintNewOther':0,
        'expectedPrimaryConstraintPriorDemands':int(prior),'expectedPrimaryConstraintValueNewSelected':1,
        'expectedPrimaryConstraintErrorNewSelected':int(not prior),'expectedPrimaryConstraintConsumed':1 if prior else 2,
        'expectedPrimaryConstraintRemaining':0,'expectedPrimaryConstraintValueConsumed':1,'expectedPrimaryConstraintErrorConsumed':int(not prior),
        'expectedPrimaryConstraintFinalDemands':int(retained),'expectedPrimaryConstraintValueFinalDemands':0,
        'expectedPrimaryConstraintErrorFinalDemands':int(retained),'expectedPrimaryConstraintLinkedUnexpectedPrior':0,
        'expectedPrimaryConstraintLinkedUnexpectedError':0,'unexpectedConstraintObservations':1,
        'unexpectedConstraintPriorDemands':int(prior),'unexpectedConstraintFinalDemands':int(retained),
        'unexpectedConstraintConsumed':int(not prior),'unexpectedConstraintNewDemands':int(not prior),'unexpectedSourceEnrollments':0}
    for k,x in expected.items():assert q[k]==x,(name,k,q[k],x)
    assert any(x.get('message')=='unexpected constraint retains actual static storage demand' for x in rows)==retained,rows
    assert any(x.get('message')=='template declaration outside native basic concrete function proof' for x in rows),rows
if a.strict_only:
    print('Actual exact expected-primary Strict value controls refused with selected output suffix '+a.object_suffix)
    raise SystemExit(0)
# Exact actual physical static member identity, not blanket object pruning.
error='_ZN2cx2rt22native_expected_detail11alternativeIN4cxrt13DispatchErrorEE5validE'
value='_ZN2cx2rt22native_expected_detail11alternativeImE5validE'
for name in ('origin','prior-physical','later-physical'):
    obj=d/(name+a.object_suffix);app=d/(name+'.app');proof=d/(name+'.link.json')
    run('ordinary-'+name,[*base,'-c',fixture/(name+'.cpp'),'-o',obj],0)
    elf=run('elf-'+name,['readelf','-Wrs',obj],0)
    assert value not in elf,elf
    symbols=[l.split() for l in elf.splitlines() if l.strip().endswith(error)]
    symbols=[t for t in symbols if len(t)==8 and t[0].endswith(':')]
    relocs=[l for l in elf.splitlines() if re.search(r'R_X86_64_\w+',l) and error in l]
    if name=='origin':assert not symbols and not relocs and error not in elf,elf
    else:
        assert any(t[2]=='1' and t[3]=='OBJECT' and t[4] in ('WEAK','GLOBAL','UNIQUE') and t[6]!='UND' for t in symbols),elf
        assert relocs,elf
    seen['elf-'+name]['errorSymbols']=symbols;seen['elf-'+name]['errorRelocations']=relocs;save()
    run('link-'+name,[*base,'--linker=cxclinker','--link-facts',proof,obj,'-o',app],0)
    facts=json.loads(proof.read_text())['proof']
    assert facts['accepted'] and facts['validatedInputs'] and facts['validatedImage'],facts
    assert Path(facts['sdkRoot']).resolve(strict=True)==root and facts['executableBytes']==app.stat().st_size,facts
    seen['link-'+name]['proof']=facts;save()
    run('target-'+name,[app],42)
print('Actual exact expected-primary value demand consumption, ordinary physical/ODR controls, all Strict runtime expected refused.')
