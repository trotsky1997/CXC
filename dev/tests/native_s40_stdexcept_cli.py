#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual Native stdexcept ownership, typed exceptions and physical counts."""
import argparse,collections,json,re,shutil,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True);p.add_argument('--positive-only',action='store_true');p.add_argument('--installed',action='store_true',help='only affected installed consumers; prior direct provider and negatives retained')
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
dev=Path(__file__).resolve().parent.parent;sdk=dev.parent/'sdk';fixtures=dev/'tests/fixtures/native_stdexcept'
# Only the new, not yet packaged headers are explicit source material.
# All existing string/allocator/exception/placement headers come from
# the existing matching actual selected SDK, not a shadow source tree.
selected=root/'sysroot/usr/lib/cxc/freestanding-stdexcept'
overlay=d/'source-headers'
include_flags=[]
if a.installed:
    header_paths={selected/'include/stdexcept',selected/'include/cx/native_stdexcept.hpp',
                  selected/'include/cx/native_stdexcept_abi.hpp'}
    assert all(path.is_file() for path in header_paths)
    assert (selected/'libcxrt-stdexcept.a').is_file()
else:
    (overlay/'cx').mkdir(parents=True)
    shutil.copy2(sdk/'native-minimal/freestanding-stdexcept/include/stdexcept',overlay/'stdexcept')
    shutil.copy2(sdk/'runtime/include/cx/native_stdexcept.hpp',overlay/'cx/native_stdexcept.hpp')
    shutil.copy2(sdk/'runtime/include/cx/native_stdexcept_abi.hpp',overlay/'cx/native_stdexcept_abi.hpp')
    include_flags=['-I',overlay]
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23','--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding','-O0','-nostdinc','-nostdinc++']
seen={}
def write():
    (d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def run(name,argv,rc=0):
    argv=list(map(str,argv));start=time.monotonic_ns();r=subprocess.run(argv,cwd=d,capture_output=True,timeout=60)
    seen[name]={'argv':argv,'rc':r.returncode,'elapsedNs':time.monotonic_ns()-start}
    (d/(name+'.stdout')).write_bytes(r.stdout);(d/(name+'.stderr')).write_bytes(r.stderr);write()
    if r.returncode!=rc:raise RuntimeError((name,r.returncode,r.stderr.decode(errors='replace')))
    return r.stdout.decode(errors='replace')
def compile(name,source):
    obj=d/(name+'.obj')
    dep=d/(name+'.dependencies.json')
    dep_flags=['--dependency-facts='+str(dep)] if a.installed else []
    run(name,[*base,*include_flags,*dep_flags,'-c',source,'-o',obj])
    if a.installed:
        facts=json.loads(dep.read_text())
        assert facts['accepted'] and facts['complete'] and facts['objectBytes']==obj.stat().st_size
        paths={Path(row['path']).resolve(strict=True) for row in facts['inputs']}
        assert header_paths <= paths
        assert all(path.is_relative_to(root/'sysroot') or path.is_relative_to(fixtures) for path in paths)
        seen[name]['installedInputs']=sorted(map(str,paths))
    seen[name]['objectBytes']=obj.stat().st_size;write()
    assert obj.stat().st_size>0
    return obj
def link(name,objs):
    exe=d/name;facts=d/(name+'.link.json')
    run(name+'-link',[*base,'--linker=cxclinker','--link-facts',facts,*objs,'-o',exe])
    proof=json.loads(facts.read_text())['proof']
    assert proof['accepted'] and proof['validatedInputs'] and proof['validatedImage']
    if a.installed:
        assert proof['sdkStdexceptArchive']==str(selected/'libcxrt-stdexcept.a')
        assert proof['sdkStdexceptMembersDecoded']==proof['sdkStdexceptMembersSelected']==1
    seen[name+'-link']['proof']=proof;write()
    return exe
providers=[]
if not a.installed:
    provider=compile('provider',sdk/'runtime/native_stdexcept.cpp')
    dis=run('provider-machine',['objdump','-dr',provider])
    assert re.search(r'lock\s+cmpxchg',dis) and re.search(r'lock\s+xadd',dis),'missing actual strong-count atomic material'
    syms=run('provider-symbols',['nm','-C',provider])
    assert 'std::basic_string<' not in syms, 'implementation-only provider still emits string code'
    assert all(name in syms for name in ('std::runtime_error::what() const','std::logic_error::what() const','typeinfo for std::length_error','typeinfo for std::invalid_argument','cppgm_builtin_operator_new_array','cppgm_builtin_operator_delete_array','__cxa_throw')),syms
    providers=[provider]
thrower=compile('thrower',fixtures/'thrower.cpp')
main=compile('consumer',fixtures/'main.cpp')
exe=link('actual-stdexcept',[*providers,thrower,main]);run('typed-target',[exe],42)
owner=compile('owner',fixtures/'owner.cpp');owner_exe=link('actual-owner',[*providers,owner])
trace=d/'actual-owner.trace'
run('owner-target',['strace','-qq','-e','trace=mmap,munmap','-o',trace,owner_exe],42)
maps=collections.Counter();unmaps=collections.Counter()
for line in trace.read_text().splitlines():
    m=re.search(r'\bmmap\([^,]+,\s*(\d+),.*\)\s+=\s+(0x[0-9a-f]+)',line)
    if m:maps[(m.group(2),int(m.group(1)))]+=1
    m=re.search(r'\bmunmap\((0x[0-9a-f]+),\s*(\d+)\)\s+=\s+0',line)
    if m:unmaps[(m.group(1),int(m.group(2)))]+=1
seen['owner-target']['maps']=[{'address':k[0],'bytes':k[1],'count':v} for k,v in maps.items()]
seen['owner-target']['unmaps']=[{'address':k[0],'bytes':k[1],'count':v} for k,v in unmaps.items()];write()
assert sum(maps.values())==sum(unmaps.values())==2 and maps==unmaps,(maps,unmaps)
if not a.positive_only and not a.installed:
    obj=d/'unsupported.obj'
    run('unsupported',[*base,'-I',overlay,'-c',fixtures/'unsupported.cpp','-o',obj],1);assert not obj.exists()
    obj=d/'strict.obj';safety=d/'strict.safety.jsonl'
    run('strict',[*base,'-I',overlay,'--strict','--safety-report='+str(safety),'-c',fixtures/'strict.cpp','-o',obj],1);assert not obj.exists()
    rows=list(map(json.loads,safety.read_text().splitlines()))
    assert not next(x for x in rows if x['kind']=='summary')['accepted'] and any(x.get('code')=='CXN0001' for x in rows)
    seen['strict']['report']=rows;write()
print('Actual Native selected stdexcept provider, typed catch, exact copy/last release PASS (refusals only if requested)')
