#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected-source finite classification and checked sine, no Hosted libm."""
import argparse,json,re,shutil,subprocess,sys,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True);p.add_argument('--installed',action='store_true',help='affected installed bounded math positive only; prior reference/provider/negative raw retained')
p.add_argument('--runner',type=Path,help='same-path wrapper for the compiler and x86-64 targets')
p.add_argument('--objdump',default='objdump',help='objdump-compatible x86-64 disassembler')
a=p.parse_args();root=a.root.resolve(strict=True);out=a.directory.resolve();out.mkdir(parents=True,exist_ok=True)
dev=Path(__file__).resolve().parent.parent;sdk=dev.parent/'sdk';fixtures=dev/'tests/fixtures/native_bounded_math'
overlay=out/'source-headers';includes=[]
selected=root/'sysroot/usr/lib/cxc/freestanding-headers/include'
if a.installed:
    required={selected/'cmath',selected/'cx/native_floating_classification.hpp',
              selected/'cx/native_bounded_sine.hpp',selected/'cx/math_trig_reduction.hpp'}
    assert all(path.is_file() for path in required)
else:
    (overlay/'cx').mkdir(parents=True)
    shutil.copy2(sdk/'native-minimal/freestanding-headers/include/cmath',overlay/'cmath')
    for name in ('native_floating_classification.hpp','math_sqrt.hpp','math_scale.hpp','basic_math.hpp','math_roundeven.hpp','math_reduced_trig.hpp','math_power_extended.hpp','native_bounded_sine.hpp','math_trig_reduction.hpp','math_trig.hpp','math_binary.hpp'):
        shutil.copy2(sdk/'runtime/include/cx'/name,overlay/'cx'/name)
    includes=['-I',overlay]
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23','--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding','-O0','-nostdinc','-nostdinc++']
seen={}
def write():(out/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def run(name,argv,rc=0):
    if a.runner and (Path(argv[0])==base[0] or Path(argv[0]).parent==out):
        argv=[a.runner.resolve(strict=True),*argv]
    argv=list(map(str,argv));start=time.monotonic_ns();r=subprocess.run(argv,cwd=out,capture_output=True,timeout=60)
    seen[name]={'argv':argv,'rc':r.returncode,'elapsedNs':time.monotonic_ns()-start}
    (out/(name+'.stdout')).write_bytes(r.stdout);(out/(name+'.stderr')).write_bytes(r.stderr);write()
    assert r.returncode==rc,(name,r.returncode,r.stderr)
    return r.stdout.decode(errors='replace')
def compile(name,source):
    obj=out/(name+'.obj')
    dep=out/(name+'.dependencies.json')
    depflags=['--dependency-facts='+str(dep)] if a.installed else []
    run(name,[*base,*includes,*depflags,'-c',source,'-o',obj])
    if a.installed:
        d=json.loads(dep.read_text());assert d['accepted'] and d['complete'] and d['objectBytes']==obj.stat().st_size
        paths={Path(row['path']).resolve(strict=True) for row in d['inputs']}
        assert required <= paths
        assert all(path.is_relative_to(root/'sysroot') or path.is_relative_to(fixtures) for path in paths)
        seen[name]['installedInputs']=sorted(map(str,paths))
    seen[name]['objectBytes']=obj.stat().st_size;write();return obj
def link(name,objects):
    exe=out/name;facts=out/(name+'.link.json')
    run(name+'-link',[*base,'--linker=cxclinker','--link-facts',facts,*objects,'-o',exe])
    j=json.loads(facts.read_text())['proof'];assert j['accepted'] and j['validatedInputs'] and j['validatedImage']
    seen[name+'-link']['proof']=j;write();run(name+'-target',[exe],42)
if not a.installed:
    ref=run('independent-reference',[sys.executable,dev/'tests/native_s40_bounded_math_reference.py'])
    assert ref==(fixtures/'reference_cases.hpp').read_text()
obj=compile('bounded-math',fixtures/'main.cpp')
symbols=run('bounded-math-symbols',['nm','-u',obj])
assert not re.search(r'\b(?:sin|sinf|sinl|cos|cosf|cosl|isnan|isinf|isfinite)\b',symbols),symbols
dis=run('bounded-math-physical',[a.objdump,'-dr',obj])
assert re.search(r'\b(?:fldt|fstpt|faddp|fmulp|fdivp)\b',dis), 'actual x87 material absent'
link('bounded-math-run',[obj])
if a.installed:
    print('Actual selected installed bounded math positive PASS; prior independent reference, old shared provider and negatives retained')
    raise SystemExit(0)
provider=compile('old-trig-provider',sdk/'runtime/math_trig.cpp')
consumer=compile('old-trig-consumer',fixtures/'old_trig.cpp')
link('old-trig-run',[provider,consumer])
obj=out/'unsupported.obj'
# Keep the original source and check the headers-only boundary. The
# combined runtime now provides the full-range sine and cosine family.
headers=[str(flag).replace('--sdk-component=freestanding-runtime','--sdk-component=freestanding-headers') for flag in base]
diag=out/'unsupported.diag.json'
run('unsupported',[*headers,'-I',overlay,'--diagnostic-facts='+str(diag),'-c',fixtures/'unsupported.cpp','-o',obj],1)
assert not obj.exists()
first=json.loads(diag.read_text())['diagnostics'][0]
assert first['stage']=='semantic' and first['message']=='undeclared name' and Path(first['location']['file'])==fixtures/'unsupported.cpp',first
obj=out/'strict.obj';safety=out/'strict.safety.jsonl'
run('strict',[*base,'-I',overlay,'--strict','--safety-report='+str(safety),'-c',fixtures/'strict.cpp','-o',obj],1);assert not obj.exists()
rows=list(map(json.loads,safety.read_text().splitlines()))
assert not next(x for x in rows if x['kind']=='summary')['accepted'] and any(x.get('code')=='CXN0001' for x in rows)
seen['strict']['report']=rows;write()
print('Actual Native finite classification, certified/bounded sine, original shared provider and refusals PASS')
