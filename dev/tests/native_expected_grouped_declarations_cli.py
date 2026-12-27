#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual grouped source declaration-only witnesses; no Strict artifacts."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser()
for key in ('root','cx-root','directory'):p.add_argument('--'+key,type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);cx=a.cx_root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
fixture=Path(__file__).resolve().parent/'fixtures/native_expected_return'
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23',
      '--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding',
      '-nostdinc','-nostdinc++','-O0','-I',cx/'src/runtime','--strict','--strict-program']
seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
keys=('groupedExpectedProviderDeclarationWitnesses','groupedExpectedCallerDeclarationWitnesses',
      'groupedExpectedEnumDeclarations','groupedExpectedEnumEnumerators','groupedExpectedRecordDeclarations',
      'groupedExpectedRecordFields','groupedExpectedRecordBytes')
runtime=('enumDeclarationChecks','enumEnumeratorChecks','enumParameterChecks','enumAbiParameterChecks',
         'enumArgumentChecks','enumComparisonChecks','enumLowirComparisons','wideRecordLayoutChecks',
         'wideRecordLifetimeChecks','wideRecordEnumFields','wideRecordU64Fields','wideRecordReads','wideRecordWrites')
def run(name,first,second,expected):
    obj=d/(name+'.o');safety=d/(name+'.safety.jsonl');ownership=d/(name+'.ownership.json')
    argv=list(map(str,[*base,'--safety-report='+str(safety),'--ownership-facts='+str(ownership),
                       '-c',fixture/first,fixture/second,'-o',obj]))
    t=time.monotonic_ns();v=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={'argv':argv,'rc':v.returncode,'elapsedNs':time.monotonic_ns()-t}
    (d/(name+'.stdout')).write_bytes(v.stdout);(d/(name+'.stderr')).write_bytes(v.stderr);save()
    assert v.returncode==1 and not obj.exists() and not ownership.exists(),(name,v.returncode,v.stderr)
    rows=[json.loads(x) for x in safety.read_text().splitlines()];q=next(x for x in rows if x['kind']=='summary')
    seen[name]['report']=rows;save()
    assert not q['accepted'] and q['objectBytes']==0 and not any(q[x] for x in ('validatedLowIR','validatedMachine','validatedObject','validatedABI')),q
    assert tuple(q[k] for k in keys)==expected,(name,{k:q[k] for k in keys})
    assert tuple(q[k] for k in runtime)==(0,)*len(runtime),(name,{k:q[k] for k in runtime})
    assert tuple(q[k] for k in ('groupedIndependentRecordDeclarations','groupedIndependentRecordFields',
        'groupedIndependentRecordBytes'))==(1,4,32),q
    assert q['groupedInertTemplateDeclarations']>0,q
    diags=[x for x in rows if x['kind']=='diagnostic']
    assert diags and all(x['unsupported'] for x in diags if x['code']=='CXN0001')
    if expected[0] or expected[1]:
        assert not any(Path(x['file']).name=='dispatch_error.hpp' and x['line'] in (6,7) for x in diags),diags
        assert not any(Path(x['file']).name=='dispatch_limits.hpp' and x['line']==6 for x in diags),diags
        assert any(x['message']=='grouped expected declaration-only observation; runtime and full Program proof remain unsupported' for x in diags)
    else:
        assert Path(diags[0]['file']).name=='dispatch_error.hpp' and diags[0]['line']==6 and 'enumeration outside checked' in diags[0]['message'],diags[0]
        assert not any('grouped expected declaration-only observation' in x['message'] for x in diags)
    return diags
# Genuine public original provider-first positive is run separately via
# cx strict check; these are distinct actual controls, not a duplicate.
run('caller-first','consumer.cpp','provider.cpp',(0,1,1,2,1,2,16))
run('provider-no-plan','provider-whole-extra-statement.cpp','consumer.cpp',(0,0,0,0,0,0,0))
diags=run('provider-unrelated','provider-unrelated-enum.cpp','consumer.cpp',(1,0,1,2,1,2,16))
assert any(Path(x['file']).name=='provider-unrelated-enum.cpp' and 'enumeration outside checked' in x['message'] for x in diags),diags
print('Actual grouped selected caller/declaration and distinct refusal controls; no runtime/Strict artifacts.')
