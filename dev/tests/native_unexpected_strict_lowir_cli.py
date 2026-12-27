#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--cx-root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);cx=a.cx_root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
fixture=Path(__file__).resolve().parent/'fixtures/native_unexpected_constraint/main.cpp'
negatives=cx/'tests/fixtures/s40-native-unexpected-fieldwise'
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23','--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding','-fno-exceptions','-nostdinc','-nostdinc++','-O0','-I',cx/'src/runtime']
seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def refused(name,src):
    safety=d/(name+'.safety.jsonl');obj=d/(name+'.obj')
    argv=list(map(str,[*base,'--strict','--safety-report='+str(safety),'-c',src,'-o',obj]))
    t=time.monotonic_ns();v=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={'argv':argv,'rc':v.returncode,'elapsedNs':time.monotonic_ns()-t}
    (d/(name+'.stdout')).write_bytes(v.stdout);(d/(name+'.stderr')).write_bytes(v.stderr);save()
    assert v.returncode==1 and not obj.exists(),(name,v.returncode,v.stderr)
    rows=[json.loads(x) for x in safety.read_text().splitlines()]
    seen[name]['report']=rows;save()
    s=next(x for x in rows if x['kind']=='summary')
    assert not s['accepted'] and s['objectBytes']==0 and not s['validatedMachine'] and not s['validatedABI'] and not s['validatedObject'],s
    return s,rows
s,rows=refused('source-enrollment',fixture)
expected={'unexpectedSourceGuideDeclarations':1,'unexpectedSourceGuideSelections':1,'unexpectedSourceLayouts':1,
          'unexpectedSourceConstructors':1,'unexpectedSourceGetters':1,'unexpectedSourceInitialized':1,
          'unexpectedSourceGuides':1,'unexpectedSourceDestinations':1,'unexpectedSourceReads':2,
          'unexpectedSourceDemands':2,'unexpectedSourceEnrollments':1}
for k,v in expected.items():assert s[k]==v,(k,s[k],v)
for k,v in {'unexpectedSourceRulePrimaries':1,'unexpectedSourceRuleGuides':1,'unexpectedSourceRuleAliases':2,
            'unexpectedSourceRuleOwners':1,'unexpectedSourceRuleReads':2,'enumComparisonChecks':1}.items():
    assert s[k]==v,(k,s[k],v)
diagnostics=[x for x in rows if x['kind']=='diagnostic']
assert len(diagnostics)==1 and 'LowIR and CFG witness checked; machine and ABI proof remain unsupported' in diagnostics[0].get('message',''),diagnostics
assert s['validatedLowIR'] and s['unexpectedLowirPending'],s
for k,v in {'unexpectedLowirPlans':1,'unexpectedLowirRegions':4,'unexpectedLowirLoads':2,
            'unexpectedLowirStores':2,'unexpectedLowirGetterReads':2,'unexpectedLowirCompares':2,
            'objectMemoryRegions':4,'objectFieldReads':4,'objectFieldWrites':4,'integerRuleChecks':2,'integerRuleProved':2}.items():
    assert s[k]==v,(k,s[k],v)
for name in ('mutable-access','stored-reference','reference-escape','owner-copy','uninitialized-source','padding-observation'):
    s,rows=refused(name,negatives/(name+'.cpp'))
    assert s['unexpectedSourceEnrollments']==0 and not s['validatedLowIR'] and not s['unexpectedLowirPending'] and s['unexpectedLowirPlans']==0,(name,s)
    assert all(s[k]==0 for k in ('unexpectedSourceRulePrimaries','unexpectedSourceRuleGuides','unexpectedSourceRuleAliases',
                                'unexpectedSourceRuleOwners','unexpectedSourceRuleReads')),(name,s)
print('Actual exact unexpected local LowIR/CFG witness diagnosed; machine/ABI unsupported, six controls refused.')
