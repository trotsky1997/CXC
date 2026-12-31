#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected Core Native limits header source prerequisite; no Hosted."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',required=True,type=Path);p.add_argument('--directory',required=True,type=Path)
p.add_argument('--installed-positive',action='store_true',help='narrow matching installed runtime provenance; direct rejection cases already retained')
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
dev=Path(__file__).resolve().parent.parent
fixtures=dev/'tests/fixtures/native_numeric_limits'
sdk=dev.parent/'sdk'
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23','--sysroot='+str(root/'sysroot'),'-O0','-nostdinc','-nostdinc++']
includes=['-I',sdk/'native-minimal/freestanding-headers/include','-I',sdk/'runtime/include']
selected=root/'sysroot/usr/lib/cxc/freestanding-headers/include'
if a.installed_positive:
    base+=['-ffreestanding','--sdk-component=freestanding-runtime']
    includes=[]
    assert (selected/'limits').is_file() and (selected/'cx/native_numeric_limits.hpp').is_file()
seen={}
def run(name,argv,rc):
    argv=list(map(str,argv));start=time.monotonic_ns();r=subprocess.run(argv,cwd=d,capture_output=True,timeout=45)
    seen[name]={'argv':argv,'rc':r.returncode,'elapsedNs':time.monotonic_ns()-start}
    (d/(name+'.stdout')).write_bytes(r.stdout);(d/(name+'.stderr')).write_bytes(r.stderr)
    (d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
    if r.returncode!=rc:raise RuntimeError((name,r.returncode,r.stderr.decode(errors='replace')))
def positive(name,source):
    obj=d/(name+'.obj');dep=d/(name+'.d')
    run(name+'-compile',[*base,*includes,'-MD','-MF',dep,'-MT',name,'-c',fixtures/source,'-o',obj],0)
    assert obj.stat().st_size>0 and dep.is_file()
    deps=dep.read_text()
    assert 'native_numeric_limits.hpp' in deps and '/limits' in deps,(name,deps)
    if a.installed_positive:
        paths={Path(line.strip().rstrip('\\').strip()).resolve(strict=True)
               for line in deps.splitlines()[1:] if line.strip().rstrip('\\').strip()}
        assert {selected/'limits',selected/'cx/native_numeric_limits.hpp'} <= paths
        assert all(x==fixtures/source or x.is_relative_to(root/'sysroot') for x in paths)
        seen[name+'-compile']['installedInputs']=sorted(map(str,paths))
    seen[name+'-compile']['objectBytes']=obj.stat().st_size
    exe=d/name;facts=d/(name+'.link.json')
    run(name+'-link',[*base,'--linker=cxclinker','--link-facts',facts,obj,'-o',exe],0)
    proof=json.loads(facts.read_text())['proof']
    assert proof['accepted'] and proof['validatedInputs'] and proof['validatedImage']
    seen[name+'-link']['proof']=proof
    run(name+'-target',[exe],42)
positive('fundamental-limits','main.cpp')
positive('x87-limits','long_double.cpp')
if a.installed_positive:
    (d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
    print('Actual selected installed fundamental and x87 numeric limits positive PASS; direct refusals retained')
    raise SystemExit(0)
obj=d/'unsupported.obj'
run('unsupported',[*base,*includes,'-c',fixtures/'unsupported.cpp','-o',obj],1)
assert not obj.exists()
obj=d/'strict.obj';safety=d/'strict.safety.jsonl'
run('strict',[*base,*includes,'--strict','--safety-report='+str(safety),'-c',fixtures/'main.cpp','-o',obj],1)
assert not obj.exists()
rows=list(map(json.loads,safety.read_text().splitlines()))
assert not next(x for x in rows if x['kind']=='summary')['accepted'] and any(x.get('code')=='CXN0001' for x in rows)
seen['strict']['report']=rows
(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
print('Actual Native fundamental and x87 numeric limits, unsupported and Strict refusal PASS')
