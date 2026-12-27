#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual expected/utility include boundary; declval is unevaluated only."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--cx-root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True);p.add_argument('--ordinary-source',action='store_true')
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
dev=Path(__file__).resolve().parent.parent;fixture=dev/'tests/fixtures/native_declval_boundary';cx=a.cx_root.resolve(strict=True)/'src/runtime';dispatch=(cx/'dispatch_error.hpp').resolve(strict=True)
selected=root/'sysroot/usr/lib/cxc/freestanding-headers/include'
wrappers=(dev.parent/'sdk/native-minimal/freestanding-headers/include') if a.ordinary_source else selected
headers=(dev.parent/'sdk/runtime/include') if a.ordinary_source else selected
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23','--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding','-fno-exceptions','-nostdinc','-nostdinc++','-O0']
if a.ordinary_source:base+=['-I'+str(wrappers),'-I'+str(headers)]
seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def run(name,args,rc=0):
    argv=list(map(str,args));t=time.monotonic_ns();r=subprocess.run(argv,cwd=d,capture_output=True,timeout=90)
    seen[name]={'argv':argv,'rc':r.returncode,'elapsedNs':time.monotonic_ns()-t};save()
    (d/(name+'.stdout')).write_bytes(r.stdout);(d/(name+'.stderr')).write_bytes(r.stderr)
    assert (r.returncode!=0 if rc is None else r.returncode==rc),(name,r.returncode,r.stderr)
    return r.stdout.decode(errors='replace')
def depcheck(dep,kind):
    f=json.loads(dep.read_text());assert f['accepted'] and f['complete'];paths={Path(x['path']).resolve(strict=True) for x in f['inputs']}
    assert (headers/'cx/declval_core.hpp').resolve(strict=True) in paths
    utility=(headers/'cx/utility_core.hpp').resolve(strict=True)
    if kind=='expected':
        assert (headers/'cx/native_expected.hpp').resolve(strict=True) in paths and (wrappers/'expected').resolve(strict=True) in paths and dispatch in paths
        assert utility not in paths and not any(x.name=='utility_core.hpp' for x in paths),paths
    elif kind=='utility':assert utility in paths and (wrappers/'utility').resolve(strict=True) in paths
    elif kind=='declval':assert utility not in paths
    if not a.ordinary_source:assert not any(x.is_relative_to(dev.parent/'sdk') for x in paths)
    seen[kind+'-compile']['dependencyInputCount']=len(paths);save()
def linkrun(name,obj):
    exe=d/(name+'.app');link=d/(name+'.link.json')
    run(name+'-link',[*base,'--linker=cxclinker','--link-facts',link,obj,'-o',exe]);proof=json.loads(link.read_text())['proof']
    assert proof['accepted'] and proof['validatedInputs'] and proof['validatedImage'];seen[name+'-link']['proof']=proof;save();run(name+'-target',[exe],42)
for name,src,flags in [('expected','expected-constraints.cpp',['-I'+str(cx)]),('utility','utility-surface.cpp',[])]:
    obj=d/(name+'.obj');dep=d/(name+'.dependencies.json');run(name+'-compile',[*base,*flags,'--dependency-facts='+str(dep),'-c',fixture/src,'-o',obj]);depcheck(dep,name);linkrun(name,obj)
# The real changed edge is exercised once per source/installed selection. Negative
# controls run on initial direct only; selected positive reconnects package provenance.
if a.ordinary_source:
    bad=d/'expected-nontrivial.obj';run('expected-nontrivial',[*base,'-c',fixture/'expected-nontrivial.cpp','-o',bad],1);assert not bad.exists()
    obj=d/'declval.obj';dep=d/'declval.dependencies.json'
    run('declval-compile',[*base,'--dependency-facts='+str(dep),'-c',fixture/'declval-runtime.cpp','-o',obj]);depcheck(dep,'declval')
    syms=run('declval-undefined',['nm','-C','--undefined-only',obj]);assert 'declval<int>' in syms,syms
    exe=d/'declval.app';run('declval-link',[*base,'--linker=cxclinker',obj,'-o',exe],None);assert not exe.exists() and b'declval' in (d/'declval-link.stderr').read_bytes()
    refused=d/'declval-strict.obj';proof=d/'declval-strict.safety.jsonl';run('declval-strict',[*base,'--strict','--safety-report='+str(proof),'-c',fixture/'declval-runtime.cpp','-o',refused],1)
    rows=[json.loads(x) for x in proof.read_text().splitlines()];assert not refused.exists() and not next(x for x in rows if x['kind']=='summary')['accepted'] and any(x.get('code')=='CXN0001' and x.get('unsupported') for x in rows)
    seen['declval-strict']['report']=rows;save()
print('S40 actual declval boundary',len(seen),'observations PASS')
