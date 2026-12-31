#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual C++20 bounded scalar aggregate copy/default initialization, no Strict claim."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True);p.add_argument('--constructors-only',action='store_true')
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
fixture=Path(__file__).resolve().parent/'fixtures/native_parenthesized_scalar_aggregate'
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','--sysroot='+str(root/'sysroot'),'-O0']
seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def run(name,args,rc=0):
    argv=list(map(str,args));t=time.monotonic_ns();r=subprocess.run(argv,cwd=d,capture_output=True,timeout=90)
    seen[name]={'argv':argv,'rc':r.returncode,'elapsedNs':time.monotonic_ns()-t};save()
    (d/(name+'.stdout')).write_bytes(r.stdout);(d/(name+'.stderr')).write_bytes(r.stderr)
    assert r.returncode==rc,(name,r.returncode,r.stderr)
    return r.stdout.decode(errors='replace')
def constructor_controls():
    for edition in ('c++23','c++17'):
        control=d/('deleted-constructor-'+edition+'.obj')
        run('deleted-constructor-'+edition,[*base,'-std='+edition,'-c',fixture/'deleted-constructor.cpp','-o',control])
        assert control.is_file()
        if edition=='c++23':
            app=d/'deleted-constructor.app';facts=d/'deleted-constructor.link.json'
            run('constructor-link',[*base,'-std='+edition,'--linker=cxclinker','--link-facts',facts,control,'-o',app])
            proof=json.loads(facts.read_text())['proof']
            assert proof['accepted'] and proof['validatedInputs'] and proof['validatedImage']
            seen['constructor-link']['proof']=proof;save()
            run('constructor-target',[app],42)
if a.constructors_only:
    constructor_controls()
    print('S40 actual constructor classification',len(seen),'observations PASS')
    raise SystemExit(0)
for stem in ('main','default-member','nested','member-pointer'):
    obj=d/(stem+'.obj')
    dep=d/(stem+'.dependencies.json')
    run(stem+'-compile',[*base,'-std=c++23','--dependency-facts='+str(dep),'-c',fixture/(stem+'.cpp'),'-o',obj])
    f=json.loads(dep.read_text())
    assert f['accepted'] and f['complete'] and f['objectBytes']==obj.stat().st_size
    run(stem+'-elf',['readelf','-Wrs',obj])
    exe=d/(stem+'.app')
    link=d/(stem+'.link.json')
    run(stem+'-link',[*base,'-std=c++23','--linker=cxclinker','--link-facts',link,obj,'-o',exe])
    proof=json.loads(link.read_text())['proof']
    assert proof['accepted'] and proof['validatedInputs'] and proof['validatedImage']
    seen[stem+'-link']['proof']=proof
    save()
    run(stem+'-target',[exe],42)
for name,diagnostic in [('bound65','requires 1 to 64 direct aggregate members'),('no-elision','no conversion to the parenthesized aggregate element'),('excess','too many parenthesized initializers')]:
    out=d/(name+'.obj');run(name,[*base,'-std=c++23','-c',fixture/(name+'.cpp'),'-o',out],1);assert not out.exists() and diagnostic.encode() in (d/(name+'.stderr')).read_bytes(),name
pre=d/'pre20.obj';run('pre20',[*base,'-std=c++17','-c',fixture/'pre20.cpp','-o',pre]);assert pre.is_file()
refused=d/'strict.obj';safety=d/'strict.safety.jsonl';run('strict',[*base,'-std=c++23','--strict','--safety-report='+str(safety),'-c',fixture/'strict-refusal.cpp','-o',refused],1)
rows=[json.loads(x) for x in safety.read_text().splitlines()];assert not refused.exists() and not next(x for x in rows if x['kind']=='summary')['accepted'] and any(x.get('code')=='CXN0001' and x.get('unsupported') for x in rows);seen['strict']['report']=rows;save()
constructor_controls()
print('S40 actual bounded parenthesized scalar aggregates',len(seen),'observations PASS')
