#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected node-owning set, shared AVL and physical ownership evidence."""
import argparse,collections,json,re,shutil,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True);p.add_argument('--installed',action='store_true');p.add_argument('--resume-from',type=Path)
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
dev=Path(__file__).resolve().parent.parent;sdk=dev.parent/'sdk';fixtures=dev/'tests/fixtures/native_selected_set'
memory=root/'sysroot/usr/lib/cxc/freestanding-memory'
headers={memory/'include/set',memory/'include/cx/native_set.hpp',memory/'include/cx/native_map.hpp',memory/'include/cx/linked_container.hpp'}
overlay=d/'source-headers';flags=[]
if a.resume_from:
    assert not a.installed
    retained=a.resume_from.resolve(strict=True);assert retained!=d
    overlay=retained/'source-headers';assert (overlay/'set').is_file() and (overlay/'cx/native_set.hpp').is_file()
    flags=['-I',overlay]
elif a.installed:assert all(x.is_file() for x in headers)
else:
    (overlay/'cx').mkdir(parents=True)
    shutil.copy2(sdk/'native-minimal/freestanding-memory/include/set',overlay/'set')
    shutil.copy2(sdk/'runtime/include/cx/native_set.hpp',overlay/'cx/native_set.hpp')
    flags=['-I',overlay]
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23','--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding','-O0','-nostdinc','-nostdinc++']
seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def run(name,argv,rc=0):
    argv=list(map(str,argv));begin=time.monotonic_ns();r=subprocess.run(argv,cwd=d,capture_output=True,timeout=90)
    seen[name]={'argv':argv,'rc':r.returncode,'elapsedNs':time.monotonic_ns()-begin}
    (d/(name+'.stdout')).write_bytes(r.stdout);(d/(name+'.stderr')).write_bytes(r.stderr);save()
    if r.returncode!=rc:raise RuntimeError((name,r.returncode,r.stderr.decode(errors='replace')))
    return r.stdout.decode(errors='replace')
if a.resume_from:
    previous=json.loads((retained/'observations.json').read_text())
    assert set(previous)=={'compile','link','target','const_key','foreign_allocator'}
    for name in ('compile','link'):
        assert previous[name]['rc']==0 and previous[name]['argv'][0]==str(root/'bin/cxc')
    dep=json.loads((retained/'set.dependencies.json').read_text())
    assert dep['accepted'] and dep['complete'] and dep['objectBytes']==(retained/'set.obj').stat().st_size==previous['compile']['objectBytes']
    proof=json.loads((retained/'actual-set.link.json').read_text())['proof']
    assert previous['link']['proof']==proof and proof['accepted'] and proof['validatedInputs'] and proof['validatedImage']
    assert proof['sdkMemoryMembersDecoded']==proof['sdkMemoryMembersSelected']==1 and (retained/'actual-set').stat().st_size==proof['executableBytes']
    assert previous['target']['rc']==42 and previous['target']['argv'][-1]==str(retained/'actual-set')
    out=(retained/'target.stdout').read_text();trace=retained/'target.trace'
    seen['retainedTarget']={'receipt':str(retained),'originalActions':len(previous),'rc':42}
    target_record='retainedTarget'
else:
    obj=d/'set.obj';deps=d/'set.dependencies.json'
    run('compile',[*base,*flags,'--dependency-facts='+str(deps),'-c',fixtures/'main.cpp','-o',obj])
    facts=json.loads(deps.read_text());assert facts['accepted'] and facts['complete'] and facts['objectBytes']==obj.stat().st_size
    paths={Path(row['path']).resolve(strict=True)for row in facts['inputs']}
    assert {memory/'include/cx/native_map.hpp',memory/'include/cx/linked_container.hpp'}<=paths
    if a.installed:
        assert headers<=paths and all(x.is_relative_to(root/'sysroot') or x.is_relative_to(fixtures)for x in paths)
    else:assert {overlay/'set',overlay/'cx/native_set.hpp'}<=paths
    seen['compile']['objectBytes']=obj.stat().st_size;seen['compile']['inputPaths']=sorted(map(str,paths));save()
    exe=d/'actual-set';facts=d/'actual-set.link.json'
    run('link',[*base,'--linker=cxclinker','--link-facts',facts,obj,'-o',exe])
    proof=json.loads(facts.read_text())['proof'];assert proof['accepted'] and proof['validatedInputs'] and proof['validatedImage']
    assert proof['sdkMemoryMembersDecoded']==proof['sdkMemoryMembersSelected']==1
    seen['link']['proof']=proof;save()
    trace=d/'target.trace'
    out=run('target',['strace','-qq','-e','trace=mmap,munmap,write','-o',trace,exe],42)
    target_record='target'
m=re.fullmatch(r'SET_WORK actions=(\d+) comparisons=(\d+) peak=(\d+) constructed=(\d+) destroyed=(\d+)\n',out)
assert m,out
actions,comparisons,peak,constructed,destroyed=map(int,m.groups())
assert actions==164 and comparisons>0 and 0<peak<=16 and constructed==destroyed==9
maps=collections.Counter();unmaps=collections.Counter();writes=0
for line in trace.read_text().splitlines():
    if line.startswith('write('):writes+=1
    m=re.search(r'\bmmap\([^,]+,\s*(\d+),.*\)\s+=\s+(0x[0-9a-f]+)',line)
    if m:maps[(m.group(2),int(m.group(1)))]+=1
    m=re.search(r'\bmunmap\((0x[0-9a-f]+),\s*(\d+)\)\s+=\s+0',line)
    if m:unmaps[(m.group(1),int(m.group(2)))]+=1
seen[target_record].update(actions=actions,comparisons=comparisons,peak=peak,constructed=constructed,destroyed=destroyed,
                      maps=sum(maps.values()),unmaps=sum(unmaps.values()),matched=maps==unmaps,writes=writes);save()
assert maps==unmaps and sum(maps.values())>0,(maps,unmaps)
if not a.installed:
    expected={
        'const_key':str(fixtures/'const_key.cpp')+':3:38: assignment to something that is not a modifiable lvalue',
        'foreign_allocator':str(overlay/'cx/native_set.hpp')+':18:5: static assertion failed',
    }
    for name,diagnostic in expected.items():
        if a.resume_from:
            assert previous[name]['rc']==1 and previous[name]['argv'][0]==str(root/'bin/cxc')
            assert not (retained/(name+'.obj')).exists() and diagnostic in (retained/(name+'.stderr')).read_text()
        else:
            obj=d/(name+'.obj');run(name,[*base,*flags,'-c',fixtures/(name+'.cpp'),'-o',obj],1)
            assert not obj.exists() and diagnostic in (d/(name+'.stderr')).read_text()
    if a.resume_from:seen['retainedNegatives']={'const_key':1,'foreign_allocator':1};save()
    obj=d/'strict.obj';safety=d/'strict.safety.jsonl'
    run('strict',[*base,*flags,'--strict','--safety-report='+str(safety),'-c',fixtures/'strict.cpp','-o',obj],1);assert not obj.exists()
    rows=list(map(json.loads,safety.read_text().splitlines()))
    assert not next(x for x in rows if x['kind']=='summary')['accepted'] and any(x.get('code')=='CXN0001' for x in rows)
    seen['strict']['report']=rows;save()
print('Actual Native ordered key-only set PASS installed='+str(a.installed))
