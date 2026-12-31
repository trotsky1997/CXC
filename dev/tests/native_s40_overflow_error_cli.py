#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual Native selected overflow_error provider/class/catch and ownership."""
import argparse,collections,json,os,re,resource,shutil,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True);p.add_argument('--installed',action='store_true')
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
resource.setrlimit(resource.RLIMIT_CORE,(0,0))
dev=Path(__file__).resolve().parent.parent;sdk=dev.parent/'sdk';fixtures=dev/'tests/fixtures/native_overflow_error'
selected=root/'sysroot/usr/lib/cxc/freestanding-stdexcept'
sources={
    'stdexcept':sdk/'native-minimal/freestanding-stdexcept/include/stdexcept',
    'cx/native_stdexcept.hpp':sdk/'runtime/include/cx/native_stdexcept.hpp',
    'cx/native_stdexcept_abi.hpp':sdk/'runtime/include/cx/native_stdexcept_abi.hpp'}
overlay=d/'source-headers';include_flags=[]
if a.installed:
    header_paths={selected/'include'/name for name in sources}
    assert (selected/'libcxrt-stdexcept.a').is_file()
    for name,source in sources.items():assert (selected/'include'/name).read_bytes()==source.read_bytes()
else:
    (overlay/'cx').mkdir(parents=True)
    for name,source in sources.items():(overlay/name).symlink_to(source)
    header_paths={source.resolve() for source in sources.values()}
    include_flags=['-I',overlay]
driver=root/'bin/cxc'
base=[driver,'--backend=native','--target=linux','--compile-device=cpu','-std=c++23','--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding','-O0','-nostdinc','-nostdinc++']
env={**os.environ,'LC_ALL':'C','NO_COLOR':'1','PATH':str(driver.parent)}
for key in ('CX_CXX','CX_SCANNER','GCC_EXEC_PREFIX','COMPILER_PATH','CPATH','C_INCLUDE_PATH','CPLUS_INCLUDE_PATH','LIBRARY_PATH','DEPENDENCIES_OUTPUT','LD_LIBRARY_PATH'):env.pop(key,None)
tracer=Path(shutil.which('strace')).resolve(strict=True)
readelf=Path(shutil.which('readelf')).resolve(strict=True)
seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def run(name,argv,rc=0,trace_calls='execve,execveat,connect',observe=True):
    argv=list(map(str,argv));start=time.monotonic_ns()
    trace=d/(name+'.trace')
    command=[str(tracer),'-f','-qq','-e','trace='+trace_calls,'-s','8192','-o',str(trace),*argv] if observe else argv
    r=subprocess.run(command,cwd=d,env=env,capture_output=True,timeout=120)
    seen[name]={'argv':argv,'rc':r.returncode,'elapsedNs':time.monotonic_ns()-start}
    (d/(name+'.stdout')).write_bytes(r.stdout);(d/(name+'.stderr')).write_bytes(r.stderr);save()
    if observe:
        raw=trace.read_text();assert re.findall(r'execve\("([^"]+)"',raw)==[argv[0]] and 'execveat(' not in raw and 'connect(' not in raw
    assert r.returncode==rc,(name,r.returncode,r.stderr.decode(errors='replace'))
    return r.stdout.decode(errors='replace')
def compile(name,source):
    obj=d/(name+'.obj');dep=d/(name+'.dependencies.json');typed=d/(name+'.typed.json');diag=d/(name+'.diagnostic.json')
    run(name,[*base,*include_flags,'--dependency-facts='+str(dep),'--typed-facts='+str(typed),'--diagnostic-facts='+str(diag),'-c',source,'-o',obj])
    facts=json.loads(dep.read_text());semantic=json.loads(typed.read_text())
    assert facts['accepted'] and facts['complete'] and facts['objectBytes']==obj.stat().st_size and obj.read_bytes().startswith(b'\x7fELF')
    assert semantic['accepted'] and semantic['safety']=='ordinary-native'
    paths={Path(row['path']).resolve(strict=True) for row in facts['inputs']}
    assert source.resolve() in paths
    if name!='provider':assert header_paths<=paths
    if a.installed:assert all(path.is_relative_to(root/'sysroot') or path.is_relative_to(fixtures) for path in paths)
    else:assert all(path.is_relative_to(root/'sysroot') or path.is_relative_to(sdk) or path.is_relative_to(fixtures) or path.is_relative_to(overlay) for path in paths)
    seen[name]['objectBytes']=obj.stat().st_size;seen[name]['inputPaths']=sorted(map(str,paths));save()
    return obj
providers=[]
if not a.installed:
    provider=compile('provider',sdk/'runtime/native_stdexcept.cpp')
    symbols=run('provider-elf',[readelf,'-SWsrg',provider],observe=False)
    assert all(name in symbols for name in ('_ZTVSt14overflow_error','_ZTISt14overflow_error','_ZTSSt14overflow_error','_ZNSt14overflow_errorC1EPKc','_ZNSt14overflow_errorC1ERKS_','_ZNSt14overflow_erroraSERKS_','_ZNSt14overflow_errorD0Ev','_ZNSt14overflow_errorD1Ev'))
    providers=[provider]
thrower=compile('thrower',fixtures/'thrower.cpp')
main=compile('consumer',fixtures/'main.cpp')
exe=d/'actual-overflow-error';facts=d/'actual-overflow-error.link.json'
run('link',[*base,'--linker=cxclinker','--link-facts',facts,*providers,thrower,main,'-o',exe])
proof=json.loads(facts.read_text())['proof']
assert proof['accepted'] and proof['validatedInputs'] and proof['validatedImage'] and proof['executableBytes']==exe.stat().st_size
assert proof['sdkStdexceptArchive']==str(selected/'libcxrt-stdexcept.a')
assert proof['sdkStdexceptMembersDecoded']==1 and proof['sdkStdexceptMembersSelected']==(1 if a.installed else 0)
seen['link']['proof']=proof;save()
run('target',[exe],42,trace_calls='execve,execveat,connect,mmap,munmap,brk')
trace=(d/'target.trace').read_text()
assert 'brk(' not in trace and not (d/'target.stdout').read_bytes() and not (d/'target.stderr').read_bytes()
maps=collections.Counter();unmaps=collections.Counter()
for line in trace.splitlines():
    if 'mmap(' in line:
        m=re.search(r'\bmmap\([^,]+,\s*(\d+),.*\)\s+=\s+(0x[0-9a-f]+)',line);assert m,line
        maps[(m[2],int(m[1]))]+=1
    if 'munmap(' in line:
        m=re.search(r'\bmunmap\((0x[0-9a-f]+),\s*(\d+)\)\s+=\s+0',line);assert m,line
        unmaps[(m[1],int(m[2]))]+=1
seen['target']['maps']=[{'address':k[0],'bytes':k[1],'count':v}for k,v in maps.items()]
seen['target']['unmaps']=[{'address':k[0],'bytes':k[1],'count':v}for k,v in unmaps.items()]
seen['target']['outstanding']=[{'address':k[0],'bytes':k[1],'count':v}for k,v in (maps-unmaps).items()]
seen['target']['actualMappings']=sum(maps.values());seen['target']['actualReleases']=sum(unmaps.values())
save()
assert maps and maps==unmaps,(maps,unmaps)
if not a.installed:
    obj=d/'invalid.obj';diag=d/'invalid.diagnostic.json'
    run('invalid',[*base,*include_flags,'--diagnostic-facts='+str(diag),'-c',fixtures/'invalid.cpp','-o',obj],1)
    assert not obj.exists() and 'rvalue reference' in (d/'invalid.stderr').read_text()
    assert not json.loads(diag.read_text())['accepted']
    obj=d/'strict.obj';safety=d/'strict.safety.jsonl';diag=d/'strict.diagnostic.json'
    run('strict',[*base,*include_flags,'--strict','--safety-report='+str(safety),'--diagnostic-facts='+str(diag),'-c',fixtures/'strict.cpp','-o',obj],1)
    assert not obj.exists() and not json.loads(diag.read_text())['accepted']
    rows=list(map(json.loads,safety.read_text().splitlines()))
    assert not next(x for x in rows if x['kind']=='summary')['accepted'] and any(x.get('code')=='CXN0001' for x in rows)
    seen['strict']['report']=rows;save()
print('Actual Native overflow_error selected class/catch PASS, installed='+str(a.installed))
