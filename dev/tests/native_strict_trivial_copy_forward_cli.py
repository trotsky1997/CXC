#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual exact constexpr forwarding variable Bool value reads."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True);p.add_argument('--ordinary-source',action='store_true');p.add_argument('--ordinary-installed',action='store_true')
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
dev=Path(__file__).resolve().parent.parent;fixture=dev/'tests/fixtures/native_trivial_copy_forward'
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
if a.ordinary_source or a.ordinary_installed:
    assert not (a.ordinary_source and a.ordinary_installed)
    obj=d/'ordinary.obj';dep=d/'ordinary.dependencies.json'
    run('ordinary-compile',[*base,'--dependency-facts='+str(dep),'-c',fixture/'ordinary.cpp','-o',obj]);dependency(dep)
    # First actual physical inventory, not yet a claim that runtime storage is absent.
    syms=run('ordinary-symbols',['nm','-C','--defined-only',obj])
    if a.ordinary_installed:assert len(syms.splitlines())==1 and 'main' in syms,syms
    linkrun('ordinary',obj)
    bad=d/'ordinary-false.obj';run('ordinary-false',[*base,'-c',fixture/'ordinary-false.cpp','-o',bad],1)
    assert not bad.exists() and (d/'ordinary-false.stderr').stat().st_size
    if a.ordinary_installed:
        storage=d/'storage-controls.obj';dep=d/'storage-controls.dependencies.json'
        run('storage-controls-compile',[*base,'--dependency-facts='+str(dep),'-c',fixture/'storage-controls.cpp','-o',storage]);dependency(dep)
        syms=run('storage-controls-symbols',['nm','-C','--defined-only',storage])
        for name in ('integral_constant<bool, true>::value','integral_constant<bool, false>::value',
                     'is_trivially_copyable_v<int>','is_trivially_copyable_v<void>'):
            assert name in syms,(name,syms)
        run('storage-controls-relocations',['readelf','-Wr',storage]);linkrun('storage-controls',storage)
else:
    obj,s,rows,dep=strict('trivial-copy-forward',fixture/'main.cpp');dependency(dep)
    assert s['accepted'] and all(s[k] for k in ('validatedLowIR','validatedABI','validatedMachine','validatedObject')) and s['objectBytes']==obj.stat().st_size
    for k,v in {'trivialCopyPatternChecks':1,'trivialCopyForwardPatternChecks':1,'trivialCopyConcreteChecks':1,'trivialCopyFoldChecks':1,'trivialCopyValueChecks':1,'arrayPhysicalRegions':2,'trivialCopyForwardValueChecks':8,'trivialCopyForwardFoldChecks':8,'trivialCopyForwardMemberChecks':8,'wideRecordLayoutChecks':2,'functions':1,'sourceFunctionsChecked':1,'machineFunctions':1,'abiFunctions':1}.items():assert s[k]==v,(k,s)
    syms=run('defined-symbols',['nm','-C','--defined-only',obj]);assert len(syms.splitlines())==1 and 'main' in syms,syms
    linkrun('strict',obj)
    pre='#include <cx/trivial_copy_patterns.hpp>\nnamespace cx::rt {'
    real='#include <cx/trivial_copy_patterns.hpp>\n'
    for name,source in [
        ('wrong-argument',pre+'template<class T> inline constexpr bool P=is_trivially_copyable<int>::value;}int main(){return 42;}'),
        ('inverted',pre+'template<class T> inline constexpr bool P=!is_trivially_copyable<T>::value;}int main(){return 42;}'),
        ('mutable-variable',pre+'template<class T> inline bool P=is_trivially_copyable<T>::value;}int main(){return 42;}'),
        ('arbitrary-initializer',pre+'template<class T> inline constexpr bool P=true;}int main(){return 42;}'),
        ('address',real+'int main(){const bool* p=&cx::rt::is_trivially_copyable_v<int>;return *p?42:1;}'),
        ('reference',real+'int main(){const bool& r=cx::rt::is_trivially_copyable_v<int>;return r?42:1;}'),
        ('explicit-specialization',real+'namespace cx::rt {template<> inline constexpr bool is_trivially_copyable_v<int> = false;}int main(){bool b=cx::rt::is_trivially_copyable_v<int>;return b?1:42;}'),
        ('pointer-query',real+'int main(){bool b=cx::rt::is_trivially_copyable_v<int*>;return b?42:1;}')]:
        src=d/(name+'.cpp');src.write_text(source+'\n');refused,s,rows,_=strict(name,src,1)
        assert not s['accepted'] and not refused.exists() and any(x.get('code')=='CXN0001' and x.get('unsupported') for x in rows),(name,rows)
print('S40 actual trivial-copy forwarding',len(seen),'observations PASS')
