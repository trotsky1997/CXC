#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Genuine selected finite Linux path/status consumer of existing Native providers."""
import argparse,collections,json,re,shutil,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True);p.add_argument('--installed',action='store_true')
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
dev=Path(__file__).resolve().parent.parent;sdk=dev.parent/'sdk';fixtures=dev/'tests/fixtures/native_filesystem_path'
selected=root/'sysroot/usr/lib/cxc/freestanding-fs-paths'
headers={selected/'include/filesystem',selected/'include/cx/native_filesystem.hpp',selected/'include/cx/native_filesystem_path.hpp',selected/'include/cx/filesystem_path_native.hpp',selected/'include/cx/native_shared_ptr.hpp',selected/'include/cx/native_shared_count.hpp'}
flags=[];overlay=d/'source-headers'
if a.installed:assert all(x.is_file() for x in headers)
else:
    (overlay/'cx').mkdir(parents=True);shutil.copy2(sdk/'native-minimal/freestanding-fs-paths/include/filesystem',overlay/'filesystem')
    for name in ('native_filesystem.hpp','native_filesystem_path.hpp','native_shared_ptr.hpp','native_shared_count.hpp'):
        shutil.copy2(sdk/'runtime/include/cx'/name,overlay/'cx'/name)
    flags=['-I',overlay]
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23','--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding','-O0','-nostdinc','-nostdinc++']
seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def run(name,argv,rc=0,cwd=d):
    argv=list(map(str,argv));start=time.monotonic_ns();r=subprocess.run(argv,cwd=cwd,capture_output=True,timeout=90)
    seen[name]={'argv':argv,'rc':r.returncode,'elapsedNs':time.monotonic_ns()-start,'cwd':str(cwd)}
    (d/(name+'.stdout')).write_bytes(r.stdout);(d/(name+'.stderr')).write_bytes(r.stderr);save()
    if r.returncode!=rc:raise RuntimeError((name,r.returncode,r.stderr.decode(errors='replace')))
obj=d/'main.obj';dep=d/'main.dependencies.json'
run('compile',[*base,*flags,'--dependency-facts='+str(dep),'-c',fixtures/'main.cpp','-o',obj])
facts=json.loads(dep.read_text());assert facts['accepted'] and facts['complete'] and facts['objectBytes']==obj.stat().st_size
paths={Path(row['path']).resolve(strict=True) for row in facts['inputs']}
assert selected/'include/cx/filesystem_path_native.hpp' in paths
if a.installed:
    assert headers<=paths and all(x.is_relative_to(root/'sysroot') or x.is_relative_to(fixtures) for x in paths)
else:
    assert {overlay/'filesystem',overlay/'cx/native_filesystem.hpp',overlay/'cx/native_filesystem_path.hpp',overlay/'cx/native_shared_ptr.hpp',overlay/'cx/native_shared_count.hpp'}<=paths
seen['compile']['inputPaths']=sorted(map(str,paths));seen['compile']['objectBytes']=obj.stat().st_size;save()
exe=d/'actual-filesystem-path';linkfacts=d/'actual-filesystem-path.link.json'
run('link',[*base,'--linker=cxclinker','--link-facts',linkfacts,obj,'-o',exe])
proof=json.loads(linkfacts.read_text())['proof'];assert proof['accepted'] and proof['validatedInputs'] and proof['validatedImage']
assert proof['sdkFsPathsArchive']==str(selected/'libcxrt-fs-paths.a')
assert proof['sdkFsPathsMembersDecoded']==4 and proof['sdkFsPathsMembersSelected']==2
assert proof['sdkSystemErrorMembersDecoded']==proof['sdkSystemErrorMembersSelected']==1
assert proof['sdkStdexceptMembersDecoded']==proof['sdkStdexceptMembersSelected']==1
seen['link']['proof']=proof;save()
work=d/'fixture';work.mkdir();(work/'folder').mkdir()
(work/'cx.toml').write_bytes(b'cx=true\n')
(work/'link.toml').symlink_to('cx.toml');(work/'dangling').symlink_to('missing')
trace=d/'target.trace'
run('target',['strace','-qq','-e','trace=mmap,munmap,newfstatat,getcwd,chdir,readlink,readlinkat','-o',trace,exe],42,cwd=work)
maps=collections.Counter();unmaps=collections.Counter();calls=collections.Counter()
for line in trace.read_text().splitlines():
    m=re.match(r'([a-z0-9_]+)\(',line)
    if m:calls[m.group(1)]+=1
    m=re.search(r'\bmmap\([^,]+,\s*(\d+),.*\)\s+=\s+(0x[0-9a-f]+)',line)
    if m:maps[(m.group(2),int(m.group(1)))]+=1
    m=re.search(r'\bmunmap\((0x[0-9a-f]+),\s*(\d+)\)\s+=\s+0',line)
    if m:unmaps[(m.group(1),int(m.group(2)))]+=1
seen['target']['mapCount']=sum(maps.values());seen['target']['unmapCount']=sum(unmaps.values())
seen['target']['matched']=maps==unmaps;seen['target']['syscalls']=dict(calls);save()
assert maps==unmaps and sum(maps.values())>0
assert calls['getcwd'] and calls['chdir'] and calls['newfstatat'] and calls['readlinkat']+calls['readlink']
assert (work/'cx.toml').read_bytes()==b'cx=true\n' and (work/'link.toml').is_symlink() and (work/'dangling').is_symlink()
if not a.installed:
    obj=d/'strict.obj';safety=d/'strict.safety.jsonl'
    run('strict',[*base,*flags,'--strict','--safety-report='+str(safety),'-c',fixtures/'strict.cpp','-o',obj],1);assert not obj.exists()
    rows=list(map(json.loads,safety.read_text().splitlines()))
    assert not next(x for x in rows if x['kind']=='summary')['accepted'] and any(x.get('code')=='CXN0001' for x in rows)
    seen['strict']['report']=rows;save()
print('Actual Native finite Linux filesystem path/status PASS installed='+str(a.installed))
