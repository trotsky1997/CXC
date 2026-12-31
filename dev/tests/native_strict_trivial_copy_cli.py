#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual exact type-only intrinsic trivial-copy predicate."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True);p.add_argument('--ordinary-source',action='store_true')
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
dev=Path(__file__).resolve().parent.parent;fixture=dev/'tests/fixtures/native_trivial_copy'
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23','--sysroot='+str(root/'sysroot'),'-O0']
header=(dev.parent/'sdk/runtime/include/cx/trivial_copy_patterns.hpp') if a.ordinary_source else root/'sysroot/usr/lib/cxc/freestanding-headers/include/cx/trivial_copy_patterns.hpp'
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
    assert header.resolve(strict=True) in actual and (header.parent/'value_identity_patterns.hpp').resolve(strict=True) in actual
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
    obj,s,rows,dep=strict('trivial-copy',fixture/'main.cpp');dependency(dep)
    assert s['accepted'] and all(s[k] for k in ('validatedLowIR','validatedABI','validatedMachine','validatedObject')) and s['objectBytes']==obj.stat().st_size
    for k,v in {'trivialCopyPatternChecks':1,'trivialCopyConcreteChecks':12,'trivialCopyFoldChecks':12,'trivialCopyValueChecks':12,'arrayPhysicalRegions':20,'arrayReadChecks':12,'wideRecordLayoutChecks':2,'functions':1,'sourceFunctionsChecked':1,'machineFunctions':1,'abiFunctions':1}.items():assert s[k]==v,(k,s)
    syms=run('defined-symbols',['nm','-C','--defined-only',obj]);assert len(syms.splitlines())==1 and 'main' in syms,syms
    linkrun('strict',obj)
    pre='#include <cx/value_identity_patterns.hpp>\nnamespace cx::rt {'
    real='#include <cx/trivial_copy_patterns.hpp>\n'
    # A declaration-only trivial type predicate proves absolutely no
    # concrete trivial-copy specialization, fold, value or storage access.
    other=pre+'template<class T>struct P:bool_constant<__is_trivial(T)>{};}'
    src=d/'other-declaration.cpp';src.write_text(other+'int main(){return 42;}\n')
    other_obj,s,_,_=strict('other-declaration',src)
    assert s['accepted'] and all(s[k] for k in ('validatedLowIR','validatedABI','validatedMachine','validatedObject'))
    assert s['functions']==1 and s['objectBytes']==other_obj.stat().st_size and not any(
        s[k] for k in ('trivialCopyPatternChecks','trivialCopyConcreteChecks','trivialCopyFoldChecks','trivialCopyValueChecks'))
    linkrun('other-declaration',other_obj)
    for name,source in [
        ('wrong-intrinsic',other+'using Q=cx::rt::P<int>;int main(){return 42;}'),
        ('wrong-operand',pre+'template<class T>struct P:bool_constant<__is_trivially_copyable(T&)>{};}int main(){return 42;}'),
        ('fixed-operand',pre+'template<class T>struct P:bool_constant<__is_trivially_copyable(int)>{};}int main(){return 42;}'),
        ('private-base',pre+'template<class T>struct P:private bool_constant<__is_trivially_copyable(T)>{};}int main(){return 42;}'),
        ('runtime-object',real+'int main(){cx::rt::is_trivially_copyable<int> object;return 42;}'),
        ('nontrivial-dtor',real+'struct D{~D(){}};using Q=cx::rt::is_trivially_copyable<D>;int main(){return 42;}'),
        ('nontrivial-copy',real+'struct D{D(const D&) {}};using Q=cx::rt::is_trivially_copyable<D>;int main(){return 42;}'),
        ('pointer-query',real+'using Q=cx::rt::is_trivially_copyable<int*>;int main(){return 42;}')]:
        src=d/(name+'.cpp');src.write_text(source+'\n');refused,s,rows,_=strict(name,src,1)
        assert not s['accepted'] and not refused.exists() and any(x.get('code')=='CXN0001' and x.get('unsupported') for x in rows),(name,rows)
print('S40 actual trivial-copy predicate',len(seen),'observations PASS')
