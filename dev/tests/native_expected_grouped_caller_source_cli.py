#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual grouped caller source role refusal controls."""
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
declarations=('StorageDeclarations','StorageMembers','UnexpectedPrimaries','UnexpectedGuides','UnexpectedSelections',
    'PrimaryDeclarations','PrimaryConstraints','VoidForwardObserved','VoidForwardDeclarations','DeclarationAliases','AliasPrototypes')
full=(1,2,1,1,0,1,2,1,1,2,2)
def run(name,first,role,decl,status,failure):
    obj=d/(name+'.o');safety=d/(name+'.safety.jsonl');ownership=d/(name+'.ownership.json')
    argv=list(map(str,[*base,'--safety-report='+str(safety),'--ownership-facts='+str(ownership),
                       '-c',fixture/first,fixture/'provider.cpp','-o',obj]))
    t=time.monotonic_ns();v=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={'argv':argv,'rc':v.returncode,'elapsedNs':time.monotonic_ns()-t}
    (d/(name+'.stdout')).write_bytes(v.stdout);(d/(name+'.stderr')).write_bytes(v.stderr);save()
    assert v.returncode==1 and not obj.exists() and not ownership.exists(),(name,v.returncode,v.stderr)
    rows=[json.loads(x) for x in safety.read_text().splitlines()];q=next(x for x in rows if x['kind']=='summary')
    seen[name]['report']=rows;save()
    assert not q['accepted'] and q['objectBytes']==0 and not any(q[x] for x in ('validatedLowIR','validatedMachine','validatedObject','validatedABI')),q
    assert tuple(q[k] for k in keys)==role,(name,{k:q[k] for k in keys})
    assert tuple(q[k] for k in runtime)==(0,)*len(runtime),q
    assert tuple(q['groupedExpectedCaller'+k] for k in declarations)==decl,q
    assert q['groupedExpectedCallerSourceStatus']==status and q['groupedExpectedCallerSourceFailure']==failure,q
    assert not q['groupedExpectedCallerSourceDemandObserved'] and not any(q['groupedExpectedCallerSource'+k] for k in ('Functions','Owners','Guards','Reads','Returns')),q
    assert not q['groupedExpectedDiagnosticCollectionProviderPending'] and not q['groupedExpectedDiagnosticCollectionCallerAttempted'],q
    diags=[x for x in rows if x['kind']=='diagnostic']
    assert not any(Path(x['file']).name=='provider.cpp' for x in diags),diags
    return diags
# Caller first only: no provider replay; both original unsafe guards fail the
# actual full projection plan and cannot request the new source role.
for name,first in [('unguarded','unguarded-caller.cpp'),('wrong-guard','wrong-guard-caller.cpp')]:
    run(name,first,(0,0,0,0,0,0,0),(0,)*len(declarations),'not-applicable','no-caller-source-role')
extra=run('extra-definition','caller-extra-definition.cpp',(0,1,1,2,1,2,16),full,'refused','whole-source-definition-coverage')
assert any(x['message']=='whole-source-definition-coverage' for x in extra),extra
print('Actual grouped caller no-plan and extra source definition refusals; no provider replay or artifacts.')
