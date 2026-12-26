#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected two forwarding aliases; no generic runtime class admission."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
dev=Path(__file__).resolve().parent.parent;fixture=dev/'tests/fixtures/native_forward_type_aliases'
header=root/'sysroot/usr/lib/cxc/freestanding-headers/include/cx/type_identity_patterns.hpp';assert header.is_file()
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23','--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-headers','-ffreestanding','-O0']
seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def run(name,args,rc=0):
    argv=list(map(str,args));start=time.monotonic_ns();r=subprocess.run(argv,cwd=d,capture_output=True,timeout=90)
    seen[name]={'argv':argv,'rc':r.returncode,'elapsedNs':time.monotonic_ns()-start};save()
    (d/(name+'.stdout')).write_bytes(r.stdout);(d/(name+'.stderr')).write_bytes(r.stderr)
    assert r.returncode==rc,(name,r.returncode,r.stderr);return r.stdout.decode(errors='replace')
def compile_strict(name,src,rc=0):
    obj=d/(name+'.obj');proof=d/(name+'.safety.jsonl');dep=d/(name+'.dependencies.json')
    flags=['--dependency-facts='+str(dep)] if rc==0 else []
    run(name,[*base,*flags,'--strict','--safety-report='+str(proof),'-c',src,'-o',obj],rc)
    rows=[json.loads(x) for x in proof.read_text().splitlines()];seen[name]['report']=rows;save()
    return obj,next(x for x in rows if x['kind']=='summary'),rows,dep
def dependency(dep):
    facts=json.loads(dep.read_text());assert facts['accepted'] and facts['complete']
    assert header.resolve() in {Path(x['path']).resolve(strict=True) for x in facts['inputs']}
def linkrun(name,obj):
    exe=d/(name+'.app');link=d/(name+'.link.json')
    run(name+'-link',[*base,'--linker=cxclinker','--link-facts',link,obj,'-o',exe]);p=json.loads(link.read_text())['proof'];assert p['accepted'] and p['validatedInputs'] and p['validatedImage'];seen[name+'-link']['proof']=p;save();run(name+'-target',[exe],42)
obj,s,rows,dep=compile_strict('actual-forward-aliases',fixture/'main.cpp');dependency(dep)
assert s['accepted'] and all(s[k] for k in ('validatedLowIR','validatedABI','validatedMachine','validatedObject'))
for k,v in {'typeOnlyTemplateChecks':10,'typeOnlyTemplateAliasChecks':10,'typeOnlyTemplatePartialChecks':5,'typeOnlyForwardAliasChecks':2,'functions':1,'sourceFunctionsChecked':1,'machineFunctions':1,'abiFunctions':1}.items():assert s[k]==v,(k,s)
assert s['objectBytes']==obj.stat().st_size
syms=run('defined-symbols',['nm','-C','--defined-only',obj]);assert 'main' in syms and not any(x in syms for x in ('type_identity','remove_reference','vtable for','typeinfo for')),syms
linkrun('strict',obj)
# Separate actual ordinary non-deduced source; never claim Strict function
# generic deduction from the declaration-only proof above.
obj=d/'non-deduced.obj';dep=d/'non-deduced.dependencies.json'
run('non-deduced-compile',[*base,'--dependency-facts='+str(dep),'-c',fixture/'non_deduced.cpp','-o',obj]);dependency(dep)
syms=run('non-deduced-symbols',['nm','-C','--defined-only',obj]);assert 'select<unsigned int>' in syms,syms;linkrun('non-deduced',obj)
for name,source in [
 ('wrong-member','template<class T> struct P {using type=T;}; template<class T> using Bad=typename P<T>::missing; int main(){return 42;}'),
 ('wrapped-param','template<class T> struct P {using type=T;}; template<class T> using Bad=typename P<T*>::type; int main(){return 42;}'),
 ('default-param','template<class T> struct P {using type=T;}; template<class T=int> using Bad=typename P<T>::type; int main(){return 42;}'),
 ('pack-param','template<class T> struct P {using type=T;}; template<class... T> using Bad=typename P<int>::type; int main(){return 42;}'),
 ('unverified-primary','template<class T> struct P {using type=T; T data;}; template<class T> using Bad=typename P<T>::type; int main(){return 42;}'),
 ('runtime-object','#include <cx/type_identity_patterns.hpp>\nusing X=cx::rt::type_identity_t<cx::rt::type_identity<int>>;int main(){X object;return 42;}')]:
    src=d/(name+'.cpp');src.write_text(source+'\n');refused,s,rows,_=compile_strict(name,src,1)
    assert not s['accepted'] and not refused.exists()
    assert any(x.get('code')=='CXN0001' and x.get('unsupported') for x in rows),(name,rows)
print('S40 actual forwarding type aliases:',len(seen),'observations PASS')
