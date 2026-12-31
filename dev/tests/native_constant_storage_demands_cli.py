#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual ordinary Native physical ODR controls after exact constant-bound omission."""
import argparse,json,re,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
dev=Path(__file__).resolve().parent.parent;source=dev/'tests/fixtures/native_constant_storage_demands/main.cpp'
header=root/'sysroot/usr/lib/cxc/freestanding-headers/include/cx/value_identity_patterns.hpp';assert header.is_file()
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23','--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-headers','-ffreestanding','-O0']
seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def run(name,args,rc=0):
    args=list(map(str,args));start=time.monotonic_ns();r=subprocess.run(args,cwd=d,capture_output=True,timeout=90)
    seen[name]={'argv':args,'rc':r.returncode,'elapsedNs':time.monotonic_ns()-start};save()
    (d/(name+'.stdout')).write_bytes(r.stdout);(d/(name+'.stderr')).write_bytes(r.stderr)
    assert r.returncode==rc,(name,r.returncode,r.stderr);return r.stdout.decode(errors='replace')
for index,case in enumerate(('address-before','address-after','reference-after','explicit-after','address-in-bound'),1):
    obj=d/(case+'.obj');dep=d/(case+'.dependencies.json')
    run(case+'-compile',[*base,'-DCASE='+str(index),'--dependency-facts='+str(dep),'-c',source,'-o',obj])
    facts=json.loads(dep.read_text());assert facts['accepted'] and facts['complete']
    assert header.resolve() in {Path(x['path']).resolve(strict=True) for x in facts['inputs']}
    symbols=run(case+'-symbols',['readelf','-Ws',obj]);symbol='_ZN2cx2rt17integral_constantIiLi4EE5valueE'
    found=[line for line in symbols.splitlines() if line.rstrip().endswith(symbol)]
    assert len(found)==1 and re.search(r'\b4\s+OBJECT\s+WEAK\s+DEFAULT\s+\d+\s+',found[0]),(case,found)
    if index<=3:
        rel=run(case+'-relocations',['readelf','-Wr',obj]);assert symbol in rel,(case,rel)
    exe=d/(case+'.app');link=d/(case+'.link.json')
    run(case+'-link',[*base,'--linker=cxclinker','--link-facts',link,obj,'-o',exe]);proof=json.loads(link.read_text())['proof']
    assert proof['accepted'] and proof['validatedInputs'] and proof['validatedImage'];seen[case+'-link']['proof']=proof;save()
    run(case+'-target',[exe],42)
print('S40 actual ordinary Native retained constexpr storage controls:',len(seen),'observations PASS')
