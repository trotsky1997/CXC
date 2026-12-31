#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual exact one-inert-pointer predicate and Cv delegation."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True);p.add_argument('--ordinary-source',action='store_true')
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
dev=Path(__file__).resolve().parent.parent;fixture=dev/'tests/fixtures/native_pointer_predicate'
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23','--sysroot='+str(root/'sysroot'),'-O0']
header=(dev.parent/'sdk/runtime/include/cx/pointer_predicate_patterns.hpp') if a.ordinary_source else root/'sysroot/usr/lib/cxc/freestanding-headers/include/cx/pointer_predicate_patterns.hpp'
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
    actual={Path(x['path']).resolve(strict=True) for x in facts['inputs']}
    assert all((header.parent/f).resolve(strict=True) in actual for f in ('pointer_predicate_patterns.hpp','value_identity_patterns.hpp','cv_composition_patterns.hpp','type_identity_patterns.hpp'))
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
    obj=d/'ordinary.obj';dep=d/'ordinary.dependencies.json'
    run('ordinary-compile',[*base,'--dependency-facts='+str(dep),'-c',fixture/'ordinary.cpp','-o',obj]);dependency(dep);linkrun('ordinary',obj)
    bad=d/'ordinary-false.obj';run('ordinary-false',[*base,'-c',fixture/'ordinary-false.cpp','-o',bad],1)
    assert not bad.exists() and (d/'ordinary-false.stderr').stat().st_size
else:
    obj,s,rows,dep=strict('pointer-predicate',fixture/'main.cpp');dependency(dep)
    assert s['accepted'] and all(s[k] for k in ('validatedLowIR','validatedABI','validatedMachine','validatedObject')) and s['objectBytes']==obj.stat().st_size
    for k,v in {'unaryTypePrimaryChecks':1,'unaryTypePartialChecks':1,'unaryTypeConcreteChecks':6,'unaryTypeValueChecks':6,'unaryPointerChecks':6,'pointerDelegatePatternChecks':1,'pointerDelegateConcreteChecks':9,'pointerDelegateCvChecks':9,'pointerDelegateImplChecks':9,'pointerDelegateValueChecks':9,'cvCompositionPatternChecks':2,'cvCompositionForwardChecks':2,'arrayAliasChecks':15,'arrayPhysicalRegions':22,'functions':1,'sourceFunctionsChecked':1,'machineFunctions':1,'abiFunctions':1}.items():assert s[k]==v,(k,s)
    syms=run('defined-symbols',['nm','-C','--defined-only',obj]);assert len(syms.splitlines())==1 and 'main' in syms,syms
    linkrun('strict',obj)
    pre='#include <cx/value_identity_patterns.hpp>\nnamespace cx::rt {namespace detail{'
    p2='#include <cx/pointer_predicate_patterns.hpp>\nnamespace cx::rt {'
    for name,source in [
        ('wrong-impl-bool',pre+'template<class T>struct P:false_type{};template<class T>struct P<T*>:false_type{};}}int main(){return 42;}'),
        ('two-level-partial',pre+'template<class T>struct P:false_type{};template<class T>struct P<T**>:true_type{};}}int main(){return 42;}'),
        ('cv-partial',pre+'template<class T>struct P:false_type{};template<class T>struct P<T*const>:true_type{};}}int main(){return 42;}'),
        ('wrong-transform',p2+'template<class T>struct P:trait_detail::is_pointer_impl<remove_reference_t<T>>{};}int main(){return 42;}'),
        ('wrong-argument',p2+'template<class T>struct P:trait_detail::is_pointer_impl<remove_cv_t<int>>{};}int main(){return 42;}'),
        ('unrelated-namespace',p2+'namespace other{template<class T>struct P:cx::rt::trait_detail::is_pointer_impl<cx::rt::remove_cv_t<T>>{};}}int main(){return 42;}'),
        ('runtime-wrapper','#include <cx/pointer_predicate_patterns.hpp>\nint main(){cx::rt::is_pointer<int*> value;return 42;}'),
        ('nested-pointer-query','#include <cx/pointer_predicate_patterns.hpp>\nusing Q=cx::rt::is_pointer<int**>;using A=int[Q::value+1];int main(){return 42;}'),
        ('function-pointer-query','#include <cx/pointer_predicate_patterns.hpp>\nusing Q=cx::rt::is_pointer<int(*)()>;using A=int[Q::value+1];int main(){return 42;}'),
        ('member-pointer-query','#include <cx/pointer_predicate_patterns.hpp>\nstruct A{int value;};using Q=cx::rt::is_pointer<int A::*>;using B=int[Q::value+1];int main(){return 42;}')]:
        src=d/(name+'.cpp');src.write_text(source+'\n');refused,s,rows,_=strict(name,src,1)
        assert not s['accepted'] and not refused.exists() and any(x.get('code')=='CXN0001' and x.get('unsupported') for x in rows),(name,rows)
print('S40 actual pointer predicate',len(seen),'observations PASS')
