#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual declaration-only fixed boolean selectors; distinct ordinary substitution."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True);p.add_argument('--ordinary-source',action='store_true')
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
dev=Path(__file__).resolve().parent.parent;fixture=dev/'tests/fixtures/native_bool_selectors'
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23','--sysroot='+str(root/'sysroot'),'-O0']
header=(dev.parent/'sdk/runtime/include/cx/bool_selector_patterns.hpp') if a.ordinary_source else root/'sysroot/usr/lib/cxc/freestanding-headers/include/cx/bool_selector_patterns.hpp'
assert header.is_file()
if a.ordinary_source:base+=['-I'+str(header.parent.parent)]
else:base+=['--sdk-component=freestanding-headers','-ffreestanding']
seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def run(name,args,rc=0):
    argv=list(map(str,args));t=time.monotonic_ns();r=subprocess.run(argv,cwd=d,capture_output=True,timeout=90)
    seen[name]={'argv':argv,'rc':r.returncode,'elapsedNs':time.monotonic_ns()-t};save()
    (d/(name+'.stdout')).write_bytes(r.stdout);(d/(name+'.stderr')).write_bytes(r.stderr)
    assert r.returncode==rc,(name,r.returncode,r.stderr)
    return r.stdout.decode(errors='replace')
def dependency(dep):
    facts=json.loads(dep.read_text());assert facts['accepted'] and facts['complete']
    assert header.resolve(strict=True) in {Path(x['path']).resolve(strict=True) for x in facts['inputs']}
def linkrun(name,obj):
    exe=d/(name+'.app');link=d/(name+'.link.json')
    run(name+'-link',[*base,'--linker=cxclinker','--link-facts',link,obj,'-o',exe]);proof=json.loads(link.read_text())['proof']
    assert proof['accepted'] and proof['validatedInputs'] and proof['validatedImage'];seen[name+'-link']['proof']=proof;save();run(name+'-target',[exe],42)
def strict(name,src,rc=0):
    obj=d/(name+'.obj');proof=d/(name+'.safety.jsonl');dep=d/(name+'.dependencies.json')
    run(name,[*base,*(['--dependency-facts='+str(dep)] if rc==0 else []),'--strict','--safety-report='+str(proof),'-c',src,'-o',obj],rc)
    rows=[json.loads(x) for x in proof.read_text().splitlines()];seen[name]['report']=rows;save()
    return obj,next(x for x in rows if x['kind']=='summary'),rows,dep
if a.ordinary_source:
    obj=d/'sfinae.obj';dep=d/'sfinae.dependencies.json'
    run('sfinae-compile',[*base,'--dependency-facts='+str(dep),'-c',fixture/'sfinae.cpp','-o',obj]);dependency(dep)
    syms=run('sfinae-symbols',['nm','-C','--defined-only',obj]);assert 'pick<true>' in syms and 'pick<false>' in syms,syms;linkrun('sfinae',obj)
    bad=d/'false-type.obj';run('false-type',[*base,'-c',fixture/'false-type.cpp','-o',bad],1)
    assert not bad.exists() and (d/'false-type.stderr').stat().st_size
else:
    obj,s,rows,dep=strict('bool-selectors',fixture/'main.cpp');dependency(dep)
    assert s['accepted'] and all(s[k] for k in ('validatedLowIR','validatedABI','validatedMachine','validatedObject')) and s['objectBytes']==obj.stat().st_size
    for k,v in {'typeOnlyTemplateChecks':4,'typeOnlyTemplateAliasChecks':3,'typeOnlySelectorEmptyPrimaryChecks':1,'typeOnlyTemplatePartialChecks':2,'typeOnlyForwardAliasChecks':2,'functions':1,'sourceFunctionsChecked':1,'machineFunctions':1,'abiFunctions':1}.items():assert s[k]==v,(k,s)
    syms=run('defined-symbols',['nm','-C','--defined-only',obj]);assert 'main' in syms and not any(x in syms for x in ('enable_if','conditional','vtable for','typeinfo for')),syms
    linkrun('strict',obj)
    for name,source in [
        ('bad-default','template<bool,class T=int>struct P{}; int main(){return 42;}'),
        ('data-member','template<bool,class T=void>struct P{T value;}; int main(){return 42;}'),
        ('bad-primary-selection','template<bool,class T,class F>struct P{using type=F;}; int main(){return 42;}'),
        ('partial-wrong-type','template<bool,class T,class F>struct P{using type=T;};template<class T,class F>struct P<false,T,F>{using type=T;};int main(){return 42;}'),
        ('partial-other-bool','template<bool,class T=void>struct P{};template<class T>struct P<false,T>{using type=T;};int main(){return 42;}'),
        ('alias-wrong-member','template<bool,class T=void>struct P{};template<class T>struct P<true,T>{using type=T;};template<bool B,class T=void>using X=typename P<B,T>::missing;int main(){return 42;}'),
        ('runtime-class','#include <cx/bool_selector_patterns.hpp>\nint main(){cx::rt::enable_if<true,int> object;return 42;}')]:
        src=d/(name+'.cpp');src.write_text(source+'\n');refused,s,rows,_=strict(name,src,1)
        assert not s['accepted'] and not refused.exists() and any(x.get('code')=='CXN0001' and x.get('unsupported') for x in rows),(name,rows)
print('S40 actual bool selectors',len(seen),'observations PASS')
