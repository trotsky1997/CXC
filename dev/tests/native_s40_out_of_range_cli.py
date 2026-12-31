#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual Native selected out_of_range, exact class ABI and catch ownership."""
import argparse,collections,json,re,shutil,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True);p.add_argument('--installed',action='store_true');p.add_argument('--resume-from',type=Path,help='read retained direct proof and execute only previously unreached negative controls')
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
dev=Path(__file__).resolve().parent.parent;sdk=dev.parent/'sdk';fixtures=dev/'tests/fixtures/native_out_of_range'
selected=root/'sysroot/usr/lib/cxc/freestanding-stdexcept'
header_paths={selected/'include/stdexcept',selected/'include/cx/native_stdexcept.hpp',selected/'include/cx/native_stdexcept_abi.hpp'}
overlay=d/'source-headers';include_flags=[]
if a.resume_from:
    assert not a.installed
    retained=a.resume_from.resolve(strict=True)
    assert retained!=d and retained.is_dir()
    overlay=retained/'source-headers'
    assert (overlay/'stdexcept').is_file() and (overlay/'cx/native_stdexcept.hpp').is_file() and (overlay/'cx/native_stdexcept_abi.hpp').is_file()
    include_flags=['-I',overlay]
elif a.installed:
    assert all(path.is_file() for path in header_paths) and (selected/'libcxrt-stdexcept.a').is_file()
else:
    (overlay/'cx').mkdir(parents=True)
    shutil.copy2(sdk/'native-minimal/freestanding-stdexcept/include/stdexcept',overlay/'stdexcept')
    for name in ('native_stdexcept.hpp','native_stdexcept_abi.hpp'):
        shutil.copy2(sdk/'runtime/include/cx'/name,overlay/'cx'/name)
    include_flags=['-I',overlay]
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
    run(name,[*base,*include_flags,'--dependency-facts='+str(dep),'-c',source,'-o',obj])
    facts=json.loads(dep.read_text());assert facts['accepted'] and facts['complete'] and facts['objectBytes']==obj.stat().st_size
    paths={Path(row['path']).resolve(strict=True) for row in facts['inputs']}
    if a.installed:
        assert header_paths<=paths
        assert all(path.is_relative_to(root/'sysroot') or path.is_relative_to(fixtures) for path in paths)
    seen[name]['objectBytes']=obj.stat().st_size;seen[name]['inputPaths']=sorted(map(str,paths));save()
    return obj
if a.resume_from:
    # Preserve the original receipt unchanged. Re-read exact retained
    # compile/link/target records and physical artifacts, then execute
    # only the two negative controls not reached by the first observer.
    prior=json.loads((retained/'observations.json').read_text())
    assert set(prior)=={'provider','provider-elf','thrower','consumer','link','target'}
    for key in ('provider','thrower','consumer'):
        row=prior[key];obj=retained/(key+'.obj')
        assert row['rc']==0 and row['argv'][0]==str(root/'bin/cxc') and row['objectBytes']==obj.stat().st_size
        facts=json.loads((retained/(key+'.dependencies.json')).read_text())
        assert facts['accepted'] and facts['complete'] and facts['objectBytes']==obj.stat().st_size
    assert prior['provider-elf']['rc']==0 and '_ZTISt12out_of_range' in (retained/'provider-elf.stdout').read_text()
    proof=json.loads((retained/'actual-out-of-range.link.json').read_text())['proof']
    assert prior['link']['rc']==0 and prior['link']['proof']==proof and proof['accepted'] and proof['validatedInputs'] and proof['validatedImage']
    assert (retained/'actual-out-of-range').stat().st_size==proof['executableBytes']
    assert prior['target']['rc']==42 and prior['target']['argv'][-1]==str(retained/'actual-out-of-range')
    trace=retained/'target.trace'
    seen['retainedTarget']={'receipt':str(retained),'originalActions':len(prior),'originalTargetRc':42}
    target_record='retainedTarget'
else:
    providers=[]
    if not a.installed:
        provider=compile('provider',sdk/'runtime/native_stdexcept.cpp')
        symbols=run('provider-elf',['readelf','-SWsrg',provider])
        assert all(name in symbols for name in ('_ZTVSt12out_of_range','_ZTISt12out_of_range','_ZTSSt12out_of_range','_ZNSt12out_of_rangeC1EPKc','_ZNSt12out_of_rangeC1ERKS_','_ZNSt12out_of_rangeaSERKS_','_ZNSt12out_of_rangeD0Ev','_ZNSt12out_of_rangeD1Ev'))
        providers=[provider]
    thrower=compile('thrower',fixtures/'thrower.cpp')
    main=compile('consumer',fixtures/'main.cpp')
    exe=d/'actual-out-of-range';facts=d/'actual-out-of-range.link.json'
    run('link',[*base,'--linker=cxclinker','--link-facts',facts,*providers,thrower,main,'-o',exe])
    proof=json.loads(facts.read_text())['proof']
    assert proof['accepted'] and proof['validatedInputs'] and proof['validatedImage']
    if a.installed:
        assert proof['sdkStdexceptArchive']==str(selected/'libcxrt-stdexcept.a')
        assert proof['sdkStdexceptMembersDecoded']==proof['sdkStdexceptMembersSelected']==1
    seen['link']['proof']=proof;save()
    trace=d/'target.trace'
    run('target',['strace','-qq','-e','trace=mmap,munmap','-o',trace,exe],42)
    target_record='target'
maps=collections.Counter();unmaps=collections.Counter()
for line in trace.read_text().splitlines():
    m=re.search(r'\bmmap\([^,]+,\s*(\d+),.*\)\s+=\s+(0x[0-9a-f]+)',line)
    if m:maps[(m.group(2),int(m.group(1)))]+=1
    m=re.search(r'\bmunmap\((0x[0-9a-f]+),\s*(\d+)\)\s+=\s+0',line)
    if m:unmaps[(m.group(1),int(m.group(2)))]+=1
extra=maps-unmaps
seen[target_record]['maps']=[{'address':k[0],'bytes':k[1],'count':v}for k,v in maps.items()]
seen[target_record]['unmaps']=[{'address':k[0],'bytes':k[1],'count':v}for k,v in unmaps.items()]
seen[target_record]['outstanding']=[{'address':k[0],'bytes':k[1],'count':v}for k,v in extra.items()]
save()
assert sum(maps.values())==sum(unmaps.values())==16 and maps==unmaps and not extra,(maps,unmaps)
if not a.installed:
    obj=d/'invalid.obj'
    run('invalid',[*base,*include_flags,'-c',fixtures/'invalid.cpp','-o',obj],1)
    assert not obj.exists() and 'rvalue reference' in (d/'invalid.stderr').read_text()
    obj=d/'strict.obj';safety=d/'strict.safety.jsonl'
    run('strict',[*base,*include_flags,'--strict','--safety-report='+str(safety),'-c',fixtures/'strict.cpp','-o',obj],1)
    assert not obj.exists()
    rows=list(map(json.loads,safety.read_text().splitlines()))
    assert not next(x for x in rows if x['kind']=='summary')['accepted'] and any(x.get('code')=='CXN0001' for x in rows)
    seen['strict']['report']=rows;save()
print('Actual Native out_of_range selected class/catch PASS, installed='+str(a.installed))
