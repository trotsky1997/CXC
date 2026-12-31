#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual grouped private machine barrier early-refusal controls."""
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
def do(name,args):
    argv=list(map(str,args));t=time.monotonic_ns();v=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={'argv':argv,'rc':v.returncode,'elapsedNs':time.monotonic_ns()-t}
    (d/(name+'.stdout')).write_bytes(v.stdout);(d/(name+'.stderr')).write_bytes(v.stderr);save()
    return v
def run(name,provider,caller,captured):
    obj=d/(name+'.o');safety=d/(name+'.safety.jsonl');ownership=d/(name+'.ownership.json')
    v=do(name,[*base,'-fno-exceptions','--safety-report='+str(safety),'--ownership-facts='+str(ownership),
               '-c',fixture/provider,fixture/caller,'-o',obj])
    assert v.returncode==1 and not obj.exists() and not ownership.exists(),(name,v.returncode,v.stderr)
    rows=[json.loads(x) for x in safety.read_text().splitlines()];q=next(x for x in rows if x['kind']=='summary')
    seen[name]['report']=rows;save()
    assert not q['accepted'] and q['objectBytes']==0 and not any(q[x] for x in ('validatedLowIR','validatedMachine','validatedObject','validatedABI')),q
    assert q['groupedExpectedCandidateAttempted']==captured and q['groupedExpectedCandidateProviderCaptured']==captured,q
    assert not any(q['groupedExpectedCandidate'+k] for k in ('CallerCaptured','BridgeObserved','PreoptObserved',
          'MachineAttempted','MachineCompleted','MachineAbiFunctions','MachineAbiCalls','MachineAbiParameters','MachineAbiReturns',
          'MachineRegisterArguments','MachineStackArguments','MachineStackArgumentBytes','MachineProviderOwnEntries',
          'MachineMirInstructions','MachineRetained','MachinePruned')),q
    assert q['groupedExpectedCandidateMachineFailure']=='no-candidate-machine',q
    assert q['groupedExpectedDiagnosticCollectionLoweredUnits']==int(captured),q
    if captured:
        assert q['groupedExpectedCandidateFailure']=='no-caller-source-role',q
    else:
        assert not q['groupedExpectedDiagnosticCollectionCallerAttempted'],q
run('no-provider-plan','provider-whole-extra-statement.cpp','consumer.cpp',False)
run('wrong-guard-no-eh','provider.cpp','wrong-guard-caller.cpp',True)
print('Actual explicit grouped source and guard refusals stop before private machine attempt; no artifacts.')
