#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual Native constant-template identity only; no runtime class admission."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True);p.add_argument('--source-include',type=Path)
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
dev=Path(__file__).resolve().parent.parent
include=a.source_include.resolve(strict=True) if a.source_include else root/'sysroot/usr/lib/cxc/freestanding-headers/include'
header=include/'cx/value_identity_patterns.hpp';assert header.is_file()
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23','--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-headers','-ffreestanding','-O0']
if a.source_include:base+=['-I',include]
seen={}
def save(): (d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def run(name,args,rc=0):
    argv=list(map(str,args));start=time.monotonic_ns();r=subprocess.run(argv,cwd=d,capture_output=True,timeout=90)
    seen[name]={'argv':argv,'rc':r.returncode,'elapsedNs':time.monotonic_ns()-start};save()
    (d/(name+'.stdout')).write_bytes(r.stdout);(d/(name+'.stderr')).write_bytes(r.stderr)
    assert r.returncode==rc,(name,r.returncode,r.stderr);return r.stdout.decode(errors='replace')
def compile(name,src,rc=0):
    obj=d/(name+'.obj');proof=d/(name+'.safety.jsonl');dep=d/(name+'.dependencies.json')
    flags=['--dependency-facts='+str(dep)] if rc==0 else []
    run(name,[*base,*flags,'--strict','--safety-report='+str(proof),'-c',src,'-o',obj],rc)
    rows=[json.loads(x) for x in proof.read_text().splitlines()];seen[name]['report']=rows;save()
    return obj,next(x for x in rows if x['kind']=='summary'),rows,dep
obj,s,rows,dep=compile('actual-value-identities',dev/'tests/fixtures/native_value_identity_patterns/main.cpp')
assert s['accepted'] and all(s[k] for k in ('validatedLowIR','validatedABI','validatedMachine','validatedObject'))
for k,v in {'inertValuePrimaryChecks':1,'inertValueAliasTemplateChecks':1,'inertBooleanValueAliasChecks':2,'functions':1,'sourceFunctionsChecked':1,'machineFunctions':1,'abiFunctions':1}.items():assert s[k]==v,(k,s)
assert s['objectBytes']==obj.stat().st_size
facts=json.loads(dep.read_text());assert facts['accepted'] and facts['complete']
assert header.resolve() in {Path(x['path']).resolve(strict=True) for x in facts['inputs']}
syms=run('defined-symbols',['nm','-C','--defined-only',obj]);assert 'main' in syms and not any(x in syms for x in ('integral_constant','vtable for','typeinfo for')),syms
exe=d/'identity.app';link=d/'link.json';run('internal-link',[*base,'--linker=cxclinker','--link-facts',link,obj,'-o',exe]);q=json.loads(link.read_text())['proof'];assert q['accepted'] and q['validatedInputs'] and q['validatedImage'];seen['internal-link']['proof']=q;save();run('target',[exe],42)
body=header.read_text()
for name,source in [
 ('initializer-not-parameter',body.replace('value = V;','value = V + 1;')+'\nint main(){return 42;}'),
 ('method-not-identity',body.replace('return value;','return value + 1;',1)+'\nint main(){return 42;}'),
 ('static-mutable',body.replace('static constexpr T value','inline static T value')+'\nint main(){return 42;}'),
 ('pointer-nttp','template<class T,T* V> struct Bad { static constexpr T* value=V; using value_type=T*; using type=Bad<T,V>; constexpr operator value_type() const noexcept {return value;} constexpr value_type operator()() const noexcept {return value;} }; int main(){return 42;}'),
 ('extra-data',body.replace('using value_type = T;','T object; using value_type = T;')+'\nint main(){return 42;}'),
 ('alias-wrong-binding',body.replace('integral_constant<bool,V>','integral_constant<bool,!V>')+'\nint main(){return 42;}'),
 ('runtime-object','#include <cx/value_identity_patterns.hpp>\nint main(){cx::rt::integral_constant<int,42> object;return 42;}'),
 ('runtime-member','#include <cx/value_identity_patterns.hpp>\nint main(){return cx::rt::integral_constant<int,42>{}();}'),
 ('static-address','#include <cx/value_identity_patterns.hpp>\nint main(){const int* p=&cx::rt::integral_constant<int,42>::value;return *p;}')]:
    src=d/(name+'.cpp');src.write_text(source+'\n');refused,s,rows,_=compile(name,src,1)
    assert not s['accepted'] and not refused.exists()
    assert any(x.get('code')=='CXN0001' and x.get('unsupported') for x in rows),(name,rows)
print('S40 actual value identity:',len(seen),'observations PASS')
