#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exact inert void pack declaration and ordinary true discarded-argument substitution."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
dev=Path(__file__).resolve().parent.parent;fixture=dev/'tests/fixtures/native_void_pack_aliases'
header=root/'sysroot/usr/lib/cxc/freestanding-headers/include/cx/type_identity_patterns.hpp';assert header.is_file()
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23','--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-headers','-ffreestanding','-O0']
seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def run(name,args,rc=0):
    argv=list(map(str,args));start=time.monotonic_ns();r=subprocess.run(argv,cwd=d,capture_output=True,timeout=90)
    seen[name]={'argv':argv,'rc':r.returncode,'elapsedNs':time.monotonic_ns()-start};save()
    (d/(name+'.stdout')).write_bytes(r.stdout);(d/(name+'.stderr')).write_bytes(r.stderr)
    assert r.returncode==rc,(name,r.returncode,r.stderr);return r.stdout.decode(errors='replace')
def strict(name,src,rc=0):
    obj=d/(name+'.obj');proof=d/(name+'.safety.jsonl');dep=d/(name+'.dependencies.json')
    flags=['--dependency-facts='+str(dep)] if rc==0 else []
    run(name,[*base,*flags,'--strict','--safety-report='+str(proof),'-c',src,'-o',obj],rc)
    rows=[json.loads(x) for x in proof.read_text().splitlines()];seen[name]['report']=rows;save()
    return obj,next(x for x in rows if x['kind']=='summary'),rows,dep
def dependency(dep):
    facts=json.loads(dep.read_text());assert facts['accepted'] and facts['complete']
    assert header.resolve() in {Path(x['path']).resolve(strict=True) for x in facts['inputs']}
def linkrun(name,obj):
    exe=d/(name+'.app');link=d/(name+'.link.json');run(name+'-link',[*base,'--linker=cxclinker','--link-facts',link,obj,'-o',exe]);p=json.loads(link.read_text())['proof'];assert p['accepted'] and p['validatedInputs'] and p['validatedImage'];seen[name+'-link']['proof']=p;save();run(name+'-target',[exe],42)
obj,s,rows,dep=strict('actual-void-pack',fixture/'main.cpp');dependency(dep)
assert s['accepted'] and all(s[k] for k in ('validatedLowIR','validatedABI','validatedMachine','validatedObject'))
for k,v in {'typeOnlyTemplateChecks':10,'typeOnlyForwardAliasChecks':2,'typeOnlyVoidPackAliasChecks':1,'functions':1,'sourceFunctionsChecked':1,'machineFunctions':1,'abiFunctions':1}.items():assert s[k]==v,(k,s)
assert s['objectBytes']==obj.stat().st_size
syms=run('defined-symbols',['nm','-C','--defined-only',obj]);assert 'main' in syms and not any(x in syms for x in ('void_t','type_identity','remove_reference','vtable for','typeinfo for')),syms;linkrun('strict',obj)
# Actual ordinary alias substitution/SFINAE. The declaration-only proof does
# not purport to certify either class-template's runtime body.
obj=d/'sfinae.obj';dep=d/'sfinae.dependencies.json';run('sfinae-compile',[*base,'--dependency-facts='+str(dep),'-c',fixture/'sfinae.cpp','-o',obj]);dependency(dep)
syms=run('sfinae-symbols',['nm','-C','--defined-only',obj]);assert all(x in syms for x in ('Category<Present','Category<Missing','Kind<KindPresent','Kind<KindMissing')),syms;linkrun('sfinae',obj)
refused=d/'invalid-substitution.obj';diag=d/'invalid-substitution.diagnostics.json'
run('invalid-substitution',[*base,'--diagnostic-facts='+str(diag),'-c',fixture/'invalid_substitution.cpp','-o',refused],1)
q=json.loads(diag.read_text());assert not q['accepted'] and q['diagnosticCount']>0 and not refused.exists();seen['invalid-substitution']['diagnostic']=q;save()
for name,source in [
 ('nonvoid','template<class...> using Bad=int;int main(){return 42;}'),
 ('named-pack','template<class... T> using Bad=void;int main(){return 42;}'),
 ('mixed-pack','template<class T,class...> using Bad=void;int main(){return 42;}'),
 ('value-pack','template<int...> using Bad=void;int main(){return 42;}'),
 ('pointer-result','template<class...> using Bad=void*;int main(){return 42;}')]:
    src=d/(name+'.cpp');src.write_text(source+'\n');refused,s,rows,_=strict(name,src,1)
    assert not s['accepted'] and not refused.exists() and s['typeOnlyVoidPackAliasChecks']==0
    assert any(x.get('code')=='CXN0001' and x.get('unsupported') for x in rows),(name,rows)
print('S40 actual inert void pack alias:',len(seen),'observations PASS')
