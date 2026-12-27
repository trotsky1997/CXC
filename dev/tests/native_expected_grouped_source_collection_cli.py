#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual grouped source-only diagnostic collection controls."""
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
collection=('ProviderPending','CallerAttempted','CallerSourceChecked','LoweredUnits')
pending_messages=(
    'grouped expected provider whole-source role verified; physical, ABI, initialization and full Program proof remain unsupported',
    'expected provider layout object source checked; physical data/ABI proof remains unsupported',
    'grouped expected declaration-only observation; runtime and full Program proof remain unsupported',
    'grouped inert declaration-only observation; runtime and full Program proof remain unsupported')
def run(name,first,expected,role,pending_rows,status):
    obj=d/(name+'.o');safety=d/(name+'.safety.jsonl');ownership=d/(name+'.ownership.json')
    second=fixture/'malformed-collection-caller.cpp'
    argv=list(map(str,[*base,'--safety-report='+str(safety),'--ownership-facts='+str(ownership),
                       '-c',fixture/first,second,'-o',obj]))
    t=time.monotonic_ns();v=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={'argv':argv,'rc':v.returncode,'elapsedNs':time.monotonic_ns()-t}
    (d/(name+'.stdout')).write_bytes(v.stdout);(d/(name+'.stderr')).write_bytes(v.stderr);save()
    assert v.returncode==1 and not obj.exists() and not ownership.exists(),(name,v.returncode,v.stderr)
    rows=[json.loads(x) for x in safety.read_text().splitlines()];q=next(x for x in rows if x['kind']=='summary')
    seen[name]['report']=rows;save()
    assert not q['accepted'] and q['objectBytes']==0 and not any(q[x] for x in ('validatedLowIR','validatedMachine','validatedObject','validatedABI')),q
    assert tuple(q[k] for k in keys)==role,(name,{k:q[k] for k in keys})
    assert tuple(q[k] for k in runtime)==(0,)*len(runtime),q
    assert tuple(q['groupedExpectedDiagnosticCollection'+k] for k in collection)==expected,q
    assert q['groupedExpectedProviderSourcePendingRows']==pending_rows and q['groupedExpectedProviderSourceStatus']==status,q
    diags=[x for x in rows if x['kind']=='diagnostic']
    if expected[1]:
        assert b'malformed-collection-caller.cpp' in v.stderr,(name,v.stderr)
        assert tuple(x['message'] for x in diags[:4])==pending_messages,diags
        assert len(diags)==5 and diags[4]['message']=='grouped expected caller source collection incomplete',diags
        assert Path(diags[4]['file']).name==second.name,diags
        assert q['groupedExpectedProviderSourceDemandObserved'] and q['groupedExpectedProviderSourceFailure'] is None,q
    else:
        assert b'malformed-collection-caller.cpp' not in v.stderr,(name,v.stderr)
        assert not any(Path(x['file']).name==second.name for x in diags),diags
    return diags
no=run('no-plan','provider-whole-extra-statement.cpp',(False,False,False,0),(0,0,0,0,0,0,0),0,'not-applicable')
assert Path(no[0]['file']).name=='dispatch_error.hpp' and no[0]['line']==6,no
rev=run('caller-first','consumer.cpp',(False,False,False,0),(0,1,1,2,1,2,16),0,'not-applicable')
assert not any('whole-source role verified' in x['message'] for x in rev),rev
run('malformed-second','provider.cpp',(True,True,False,0),(1,0,1,2,1,2,16),4,'verified-pending')
print('Actual grouped source-only pending collection: no-plan/caller-first stop; actual malformed second attempted but source checker incomplete.')
