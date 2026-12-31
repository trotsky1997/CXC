#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
import argparse,json,re,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--cx-root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True);p.add_argument('--resume',type=Path)
a=p.parse_args();root=a.root.resolve(strict=True);cx=a.cx_root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
fixtures=Path(__file__).resolve().parent/'fixtures/native_unexpected_constraint'
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23','--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding','-fno-exceptions','-nostdinc','-nostdinc++','-O0','-I',cx/'src/runtime']
seen={}
prior=a.resume.resolve(strict=True) if a.resume else None
retained=json.loads((prior/'observations.json').read_text()) if prior else {}
if prior:
    assert set(retained)=={'strict-main','strict-prior','strict-later','ordinary-main','elf-main','link-main'}
    assert prior!=d
def save():
    (d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def run(name,args,rc):
    argv=list(map(str,args))
    if name in retained:
        record=retained[name]
        assert record['argv']==argv and record['rc']==rc,(name,record['argv'],argv)
        stdout=(prior/(name+'.stdout')).read_text(errors='replace')
        assert (prior/(name+'.stderr')).is_file()
        seen[name]={**record,'retainedFrom':str(prior)};save()
        return stdout
    t=time.monotonic_ns();v=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={'argv':argv,'rc':v.returncode,'elapsedNs':time.monotonic_ns()-t}
    (d/(name+'.stdout')).write_bytes(v.stdout);(d/(name+'.stderr')).write_bytes(v.stderr);save()
    assert v.returncode==rc,(name,v.returncode,v.stderr)
    return v.stdout.decode(errors='replace')
for name in ('main','prior','later'):
    out=prior if 'strict-'+name in retained else d
    safety=out/(name+'.safety.jsonl');obj=out/(name+'.strict.obj')
    run('strict-'+name,[*base,'--strict','--safety-report='+str(safety),'-c',fixtures/(name+'.cpp'),'-o',obj],1)
    assert not obj.exists()
    rows=[json.loads(x) for x in safety.read_text().splitlines()]
    seen['strict-'+name]['report']=rows;save()
    s=next(x for x in rows if x['kind']=='summary')
    assert not s['accepted'] and s['objectBytes']==0 and not s['validatedLowIR'],s
    assert s['unexpectedConstraintObservations']==1 and s['unexpectedConstraintCompleteSuffixes']==1,s
    assert s['unexpectedConstraintNewDemands']==s['unexpectedConstraintNewSelected']+s['unexpectedConstraintNewOther'],s
    assert s['unexpectedConstraintNewOther']==s['unexpectedConstraintRemaining']==0,s
    assert s['unexpectedConstraintConsumed']==(0 if name=='prior' else 1),s
    assert s['unexpectedConstraintPriorDemands']==(1 if name=='prior' else 0),s
    assert s['unexpectedConstraintFinalDemands']==(0 if name=='main' else 1),s
    storage=any(x.get('message')=='unexpected constraint retains actual static storage demand' for x in rows)
    assert storage==(name!='main'),rows
    assert any(x.get('message')=='template declaration outside native basic concrete function proof' for x in rows),rows
# Ordinary physical controls use actual production unexpected and, on
# each side of the pure read, a real stored address/reference consumed.
valid='_ZN2cx2rt22native_expected_detail11alternativeIN4cxrt13DispatchErrorEE5validE'
ctor='_ZNSt10unexpectedIN4cxrt13DispatchErrorEEC1ERKS1_'
getter='_ZNKRSt10unexpectedIN4cxrt13DispatchErrorEE5errorEv'
for name in ('main','prior-odr','later-odr'):
    out=prior if 'ordinary-'+name in retained else d
    obj=out/(name+'.obj');app=out/(name+'.app');proof=out/(name+'.link.json')
    run('ordinary-'+name,[*base,'-c',fixtures/(name+'.cpp'),'-o',obj],0)
    elf=run('elf-'+name,['readelf','-Wrs',obj],0)
    assert ctor in elf and getter in elf,elf
    rows=[l.split() for l in elf.splitlines() if l.strip().endswith(valid)]
    syms=[t for t in rows if len(t)==8 and t[0].endswith(':')]
    relocs=[l for l in elf.splitlines() if re.search(r'R_X86_64_\w+',l) and valid in l]
    if name=='main':assert not syms and not relocs and valid not in elf,elf
    else:
        assert any(t[2]=='1' and t[3]=='OBJECT' and t[4] in ('WEAK','GLOBAL','UNIQUE') and t[6]!='UND' for t in syms),elf
        assert relocs,elf
    seen['elf-'+name]['validSymbols']=syms;seen['elf-'+name]['validRelocations']=relocs;save()
    run('link-'+name,[*base,'--linker=cxclinker','--link-facts',proof,obj,'-o',app],0)
    wrapper=json.loads(proof.read_text());facts=wrapper['proof']
    assert facts['accepted'] and facts['validatedInputs'] and facts['validatedImage'],wrapper
    assert Path(facts['sdkRoot']).resolve(strict=True)==root and facts['executableBytes']==app.stat().st_size,wrapper
    seen['link-'+name]['proof']=facts;save()
    run('target-'+name,[app],42)
print('Actual scoped pure constraint demand consumption; all3 Strict remain refused; ordinary physical+ODR controls passed.')
