#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""True selected error identity, message and exception provider, not filesystem."""
import argparse,json,shutil,subprocess,time,collections,re
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True);p.add_argument('--installed',action='store_true')
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
dev=Path(__file__).resolve().parent.parent;sdk=dev.parent/'sdk';fixtures=dev/'tests/fixtures/native_system_error'
se=root/'sysroot/usr/lib/cxc/freestanding-system-error'
ex=root/'sysroot/usr/lib/cxc/freestanding-stdexcept'
st=root/'sysroot/usr/lib/cxc/freestanding-string'
headers={se/'include/system_error',se/'include/cx/native_system_error.hpp',st/'include/cx/native_char_string.hpp',
         ex/'include/stdexcept',ex/'include/cx/native_stdexcept.hpp',ex/'include/cx/native_stdexcept_abi.hpp'}
overlay=d/'source-headers';flags=[]
if a.installed:
    assert all(x.is_file() for x in headers)
    assert (se/'libcxrt-system-error.a').is_file() and (ex/'libcxrt-stdexcept.a').is_file()
else:
    (overlay/'cx').mkdir(parents=True)
    shutil.copy2(sdk/'native-minimal/freestanding-stdexcept/include/system_error',overlay/'system_error')
    for name in ('native_system_error.hpp','native_char_string.hpp'):
        shutil.copy2(sdk/'runtime/include/cx'/name,overlay/'cx'/name)
    flags=['-I',overlay]
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23','--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding','-O0','-nostdinc','-nostdinc++']
seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def run(name,argv,rc=0):
    argv=list(map(str,argv));start=time.monotonic_ns();r=subprocess.run(argv,cwd=d,capture_output=True,timeout=90)
    seen[name]={'argv':argv,'rc':r.returncode,'elapsedNs':time.monotonic_ns()-start}
    (d/(name+'.stdout')).write_bytes(r.stdout);(d/(name+'.stderr')).write_bytes(r.stderr);save()
    if r.returncode!=rc:raise RuntimeError((name,r.returncode,r.stderr.decode(errors='replace')))
    return r.stdout.decode(errors='replace')
def compile(name,source):
    obj=d/(name+'.obj');dep=d/(name+'.dependencies.json')
    run(name,[*base,*flags,'--dependency-facts='+str(dep),'-c',source,'-o',obj])
    facts=json.loads(dep.read_text());assert facts['accepted'] and facts['complete'] and facts['objectBytes']==obj.stat().st_size
    paths={Path(row['path']).resolve(strict=True) for row in facts['inputs']}
    if a.installed:
        assert headers<=paths
        assert all(path.is_relative_to(root/'sysroot') or path.is_relative_to(fixtures) for path in paths)
    seen[name]['objectBytes']=obj.stat().st_size;seen[name]['inputPaths']=sorted(map(str,paths));save()
    return obj
providers=[]
if not a.installed:
    provider=compile('provider',sdk/'runtime/native_system_error.cpp')
    syms=run('provider-elf',['readelf','-SWsrg',provider])
    assert all(x in syms for x in ('_ZSt15system_categoryv','_ZSt16generic_categoryv','_ZTISt12system_error','_ZTVSt12system_error','cx_strerror','cx_errno_location'))
    providers=[provider]
other=compile('other',fixtures/'other.cpp')
main=compile('consumer',fixtures/'main.cpp')
exe=d/'actual-system-error';facts=d/'actual-system-error.link.json'
run('link',[*base,'--linker=cxclinker','--link-facts',facts,*providers,other,main,'-o',exe])
proof=json.loads(facts.read_text())['proof'];assert proof['accepted'] and proof['validatedInputs'] and proof['validatedImage']
if a.installed:
    assert proof['sdkSystemErrorArchive']==str(se/'libcxrt-system-error.a')
    assert proof['sdkSystemErrorMembersDecoded']==proof['sdkSystemErrorMembersSelected']==1
    assert proof['sdkStdexceptArchive']==str(ex/'libcxrt-stdexcept.a')
    assert proof['sdkStdexceptMembersDecoded']==proof['sdkStdexceptMembersSelected']==1
seen['link']['proof']=proof;save()
trace=d/'target.trace';run('target',['strace','-qq','-e','trace=mmap,munmap','-o',trace,exe],42)
maps=collections.Counter();unmaps=collections.Counter()
for line in trace.read_text().splitlines():
    m=re.search(r'\bmmap\([^,]+,\s*(\d+),.*\)\s+=\s+(0x[0-9a-f]+)',line)
    if m:maps[(m.group(2),int(m.group(1)))]+=1
    m=re.search(r'\bmunmap\((0x[0-9a-f]+),\s*(\d+)\)\s+=\s+0',line)
    if m:unmaps[(m.group(1),int(m.group(2)))]+=1
seen['target']['maps']=[{'address':k[0],'bytes':k[1],'count':v}for k,v in maps.items()]
seen['target']['unmaps']=[{'address':k[0],'bytes':k[1],'count':v}for k,v in unmaps.items()]
save()
assert sum(maps.values())>0 and maps==unmaps,(maps,unmaps)
if not a.installed:
    obj=d/'strict.obj';safety=d/'strict.safety.jsonl'
    run('strict',[*base,*flags,'--strict','--safety-report='+str(safety),'-c',fixtures/'strict.cpp','-o',obj],1)
    assert not obj.exists()
    rows=list(map(json.loads,safety.read_text().splitlines()))
    assert not next(x for x in rows if x['kind']=='summary')['accepted'] and any(x.get('code')=='CXN0001' for x in rows)
    seen['strict']['report']=rows;save()
print('Actual Native finite system_error PASS installed='+str(a.installed))
