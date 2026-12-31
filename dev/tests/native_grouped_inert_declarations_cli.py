#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Independent grouped declaration-only shape and unchanged scalar control."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser()
for key in ('root','cx-root','directory'):p.add_argument('--'+key,type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);cx=a.cx_root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
fixture=Path(__file__).resolve().parent/'fixtures/native_expected_return'
scalar=cx/'tests/fixtures/s20-native-summaries/cross'
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23',
      '--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding',
      '-nostdinc','-nostdinc++','-O0','-I',cx/'src/runtime','--strict','--strict-program']
keys=('groupedIndependentRecordDeclarations','groupedIndependentRecordFields','groupedIndependentRecordBytes',
      'groupedInertTemplateDeclarations','groupedInertAliasDeclarations')
selected=('groupedExpectedProviderDeclarationWitnesses','groupedExpectedCallerDeclarationWitnesses',
          'groupedExpectedEnumDeclarations','groupedExpectedRecordDeclarations')
runtime=('enumDeclarationChecks','enumEnumeratorChecks','enumParameterChecks','wideRecordLayoutChecks',
         'wideRecordLifetimeChecks','wideRecordEnumFields','wideRecordU64Fields','wideRecordReads','wideRecordWrites')
seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def run(name,first,second,expected,rc):
    obj=d/(name+'.o');safety=d/(name+'.safety.jsonl');ownership=d/(name+'.ownership.json')
    argv=list(map(str,[*base,'--safety-report='+str(safety),'--ownership-facts='+str(ownership),'-c',first,second,'-o',obj]))
    t=time.monotonic_ns();v=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={'argv':argv,'rc':v.returncode,'elapsedNs':time.monotonic_ns()-t}
    (d/(name+'.stdout')).write_bytes(v.stdout);(d/(name+'.stderr')).write_bytes(v.stderr);save()
    assert v.returncode==rc,(name,v.returncode,v.stderr)
    rows=[json.loads(x) for x in safety.read_text().splitlines()];q=next(x for x in rows if x['kind']=='summary')
    seen[name]['report']=rows;save()
    assert tuple(q[k] for k in keys)==expected,(name,{k:q[k] for k in keys})
    assert tuple(q[k] for k in selected)==(0,)*len(selected) and tuple(q[k] for k in runtime)==(0,)*len(runtime),q
    diags=[x for x in rows if x['kind']=='diagnostic']
    if rc:
        assert not obj.exists() and not ownership.exists() and not q['accepted'] and q['objectBytes']==0,q
        assert not any(q[x] for x in ('validatedLowIR','validatedMachine','validatedObject','validatedABI')),q
        assert any(x['message']=='grouped inert declaration-only observation; runtime and full Program proof remain unsupported' for x in diags),diags
    else:
        assert obj.is_file() and ownership.is_file() and q['accepted'] and not diags,q
        assert q['objectBytes']==obj.stat().st_size and all(q[x] for x in ('validatedLowIR','validatedMachine','validatedObject','validatedABI')),q
        owned=json.loads(ownership.read_text());assert owned['accepted'] and owned['sources']==[str(first),str(second)],owned
        seen[name]['objectBytes']=obj.stat().st_size;seen[name]['ownershipBytes']=ownership.stat().st_size;save()
    return diags
msgs=run('independent',fixture/'grouped-inert-independent.cpp',fixture/'grouped-inert-support.cpp',(1,4,32,0,0),1)
assert any('global object outside native scalar scope' in x['message'] for x in msgs),msgs
assert not any('class declaration outside checked fixed scalar-field' in x['message'] for x in msgs),msgs
msgs=run('malformed',fixture/'grouped-inert-malformed.cpp',fixture/'grouped-inert-support.cpp',(0,0,0,1,0),1)
assert any('class declaration outside checked fixed scalar-field' in x['message'] for x in msgs),msgs
assert any('template declaration outside native basic concrete function proof' in x['message'] for x in msgs),msgs
assert any('global object outside native scalar scope' in x['message'] for x in msgs),msgs
run('unchanged-scalar',scalar/'provider.cpp',scalar/'main.cpp',(0,0,0,0,0),0)
print('Actual independent declaration-only/runtime refusal and unchanged grouped scalar acceptance; no target.')
