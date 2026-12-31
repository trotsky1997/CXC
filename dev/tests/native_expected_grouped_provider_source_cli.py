#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual grouped provider source role refusal controls."""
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
provider=('StorageDeclarations','StorageMembers','UnexpectedPrimaries','UnexpectedGuides','UnexpectedSelections',
          'PrimaryDeclarations','PrimaryConstraints','VoidForwardObserved','VoidForwardDeclarations',
          'DeclarationAliases','AliasPrototypes','IdentityAssertions','LayoutObjects','LayoutQueries')
legacy=provider[2:]
full=(1,2,1,1,2,1,2,1,1,2,2,1,1,6)
def run(name,first,expected,role,status,failure):
    obj=d/(name+'.o');safety=d/(name+'.safety.jsonl');ownership=d/(name+'.ownership.json')
    argv=list(map(str,[*base,'--safety-report='+str(safety),'--ownership-facts='+str(ownership),
                       '-c',fixture/first,fixture/'consumer.cpp','-o',obj]))
    t=time.monotonic_ns();v=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={'argv':argv,'rc':v.returncode,'elapsedNs':time.monotonic_ns()-t}
    (d/(name+'.stdout')).write_bytes(v.stdout);(d/(name+'.stderr')).write_bytes(v.stderr);save()
    assert v.returncode==1 and not obj.exists() and not ownership.exists(),(name,v.returncode,v.stderr)
    rows=[json.loads(x) for x in safety.read_text().splitlines()];q=next(x for x in rows if x['kind']=='summary')
    seen[name]['report']=rows;save()
    assert not q['accepted'] and q['objectBytes']==0 and not any(q[x] for x in ('validatedLowIR','validatedMachine','validatedObject','validatedABI')),q
    assert tuple(q[k] for k in keys)==role,(name,{k:q[k] for k in keys})
    assert tuple(q[k] for k in runtime)==(0,)*len(runtime),q
    assert tuple(q['groupedExpectedProvider'+k] for k in provider)==expected,(name,{k:q['groupedExpectedProvider'+k] for k in provider})
    assert not any(q['expectedProvider'+k] for k in legacy),q
    assert not any(q[k] for k in ('mixedUnionPatternChecks','mixedUnionConcreteChecks',
          'expectedProviderSourceFunctions','expectedProviderSourceReturns','expectedProviderSourceErrors','expectedProviderSourceValues')),q
    assert q['groupedExpectedProviderSourceStatus']==status and q['groupedExpectedProviderSourceFailure']==failure,q
    assert not q['groupedExpectedProviderSourceDemandObserved'] and q['groupedExpectedProviderSourceGuardTrapEdges']==0,q
    assert not any(q['groupedExpectedProviderSource'+k] for k in ('Functions','Returns','Errors','Values')),q
    diags=[x for x in rows if x['kind']=='diagnostic']
    assert any(x['message']=='function result/arity outside native scalar scope' for x in diags),diags
    return diags
# No actual selected source role.
no=run('no-plan','provider-whole-extra-statement.cpp',(0,)*len(provider),(0,0,0,0,0,0,0),
       'not-applicable','no-provider-source-role')
assert Path(no[0]['file']).name=='dispatch_error.hpp' and no[0]['line']==6,no
# Actual typed source declarations refused, so runtime closure is not tried.
wrong=run('wrong-layout','wrong-layout-order.cpp',full[:-2]+(0,0),(1,0,1,2,1,2,16),
          'refused','provider-declarations-refused')
assert any(Path(x['file']).name=='wrong-layout-order.cpp' and x['message']=='global object outside native scalar scope' for x in wrong),wrong
# Whole selected return sites still exist, but the actual source definition
# set contains an additional unrelated scalar body. No whole-role permission.
extra=run('extra-definition','provider-extra-definition.cpp',full,(1,0,1,2,1,2,16),
          'refused','whole-source-definition-coverage')
assert any(x['message']=='whole-source-definition-coverage' for x in extra),extra
print('Actual grouped source role no-plan/declaration/extra-definition refusals; no artifacts.')
