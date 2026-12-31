#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual grouped preopt candidate refusal and changed ordinary evaluator controls."""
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
def strict_run(name,caller,disabled,attempted):
    obj=d/(name+'.o');safety=d/(name+'.safety.jsonl');ownership=d/(name+'.ownership.json')
    extra=['-fno-exceptions'] if disabled else []
    v=do(name,[*base,*extra,'--safety-report='+str(safety),'--ownership-facts='+str(ownership),
               '-c',fixture/'provider.cpp',fixture/caller,'-o',obj])
    assert v.returncode==1 and not obj.exists() and not ownership.exists(),(name,v.returncode,v.stderr)
    rows=[json.loads(x) for x in safety.read_text().splitlines()];q=next(x for x in rows if x['kind']=='summary')
    seen[name]['report']=rows;save()
    assert not q['accepted'] and q['objectBytes']==0 and not any(q[x] for x in ('validatedLowIR','validatedMachine','validatedObject','validatedABI')),q
    assert q['groupedExpectedProviderSourceStatus']=='verified-pending' and q['groupedExpectedProviderSourcePendingRows']==4,q
    assert all(q['groupedExpectedDiagnosticCollection'+k] for k in ('ProviderPending','CallerAttempted','CallerSourceChecked')),q
    assert q['groupedExpectedCandidateAttempted']==attempted and q['groupedExpectedCandidateProviderCaptured']==attempted,q
    assert not any(q['groupedExpectedCandidate'+k] for k in ('CallerCaptured','BridgeObserved','PreoptObserved','Owners','Reads','Calls')),q
    assert q['groupedExpectedDiagnosticCollectionLoweredUnits']==int(attempted),q
    if attempted:
        assert q['groupedExpectedCandidateProviderDefinitions']==3 and q['groupedExpectedCandidateFailure']=='no-caller-source-role',q
        assert q['groupedExpectedCallerSourceStatus']=='not-applicable',q
    else:
        assert q['groupedExpectedCandidateFailure']=='no-candidate' and q['groupedExpectedCallerSourceStatus']=='verified-pending',q
        assert q['groupedExpectedCallerSourcePendingRows']==3,q
        assert len([x for x in rows if x['kind']=='diagnostic'])==7,rows
strict_run('default-source-only','consumer.cpp',False,False)
strict_run('wrong-guard-no-eh','wrong-guard-caller.cpp',True,True)
# The existing ordinary observation now consumes the same extracted typed
# evaluator. This one changed-route positive verifies the original shape,
# not a separate claim of Strict or target execution.
obj=d/'ordinary.o';report=d/'ordinary.json'
ordinary=[x for x in base if x not in ('--strict','--strict-program')]
v=do('ordinary',[*ordinary,'-fno-exceptions','-flto=full','--emit-program-facts='+str(report),
                 '-c',fixture/'provider.cpp',fixture/'consumer.cpp','-o',obj])
assert v.returncode==0 and obj.stat().st_size and report.stat().st_size,(v.returncode,v.stderr)
q=json.loads(report.read_text());f=q['formalProof']
assert f['status']=='observed' and not f['finalAdmission'],f
assert [x['state'] for x in f['obligations']]==['observed']*9+['pending'],f
assert q['siteObservations'][1]['guardGraphReuse']=={'graphBuilds':1,'guardChecks':6,'reuse':5},q['siteObservations'][1]
seen['ordinary']['proof']=f;seen['ordinary']['reportBytes']=report.stat().st_size;save()
print('Actual changed ordinary evaluator, default source-only and explicit no-EH candidate discard; no Strict output or target.')
