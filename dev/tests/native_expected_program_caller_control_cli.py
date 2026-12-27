#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
import argparse,json
from native_formal_action_receipt import ActionLedger
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--cx-root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);cx=a.cx_root.resolve(strict=True);d=a.directory.resolve()
if not __debug__: raise RuntimeError("actual gate assertions must be enabled")
ledger=ActionLedger(d)
fixture=Path(__file__).resolve().parent/'fixtures/native_expected_return'
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23',
      '--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding',
      '-fno-exceptions','-nostdinc','-nostdinc++','-O0','-I',cx/'src/runtime','-flto=full']
seen={}
def run(label,consumer):
    obj=d/(label+'.o');report=d/(label+'.json')
    argv=list(map(str,[*base,'--emit-program-facts='+str(report),'-c',fixture/'provider.cpp',fixture/consumer,'-o',obj]))
    action=ledger.run(label,argv,inputs=[root/'sysroot',cx/'src/runtime',
                                       fixture/'provider.cpp',fixture/consumer],
                      outputs=[obj,report],expected_rc=0)
    item={k:action[k] for k in ('argv','rc','elapsedNs')}
    seen[label]=item
    (d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
    item.update(objectBytes=obj.stat().st_size,reportBytes=report.stat().st_size)
    j=json.loads(report.read_text());assert j['schema']=='cxc.lowir-program-facts.v1' and j['ok']
    return j,item
def verify():
    j,item=run('physical-positive','consumer.cpp');providers,caller=j['siteObservations']
    assert caller['normalRegions']['observed'] and caller['callerMemory']['observed'] and not j['complete']
    assert not providers['lexicalLocals'] and providers['lexicalObserved']==0 and not providers['lexicalComplete']
    rows=caller['lexicalLocals'];assert len(rows)==4 and caller['lexicalObserved']==4 and caller['lexicalComplete'],rows
    assert {r['slot'] for r in rows}=={0,1,2,3} and sorted(r['ordinal'] for r in rows)==[0,1,2,3]
    owners={x['slot']:x for x in caller['normalRegions']['owners']}
    for r in rows:
        o=owners[r['slot']]
        assert r['observed'] and r['sourceIdentity'] and r['destructorChecks']==3 and len(r['destructorSymbols'])==3
        assert r['last']==o['providerCall'] and r['callee']==o['provider'] and r['startBlock']==r['endBlock']
        assert r['cleanupFirst']==r['cleanupBefore']==r['cleanupAfter']==0
        assert not r['destroyed'] and not r['returnedLocal'] and not r['staticOrReference']
    assert all(f['localInitialization']['status']=='unsupported' for f in j['functions'])
    main=next(f for f in j['functions'] if f['symbol']==rows[0]['caller'])
    assert sum(e['mayUnwind'] for e in main['callEffects'])==4
    handoff=caller['normalHandoff']
    assert handoff['observed'] and handoff['failure'] is None,handoff
    assert tuple(handoff[k] for k in ('providerClosures','providerDestructorChecks','ownerCount','callerDestructorChecks','regionCount','readCount'))==(3,11,4,12,10,6),handoff
    assert not providers['normalHandoff']['observed']
    for x in handoff['owners']:
        o=owners[x['slot']];r=next(z for z in rows if z['slot']==x['slot'])
        assert x['ordinal']==r['ordinal'] and x['provider']==o['provider'] and x['providerCall']==o['providerCall']==r['last']
        assert x['providerReturn']==o['providerReturn'] and x['lastStore']==o['writes'][-1]['instruction']
        assert x['regions']==len(o['writes']) and x['reads']+1==x['regions']
    effect=caller['normalCallEffectReconciliation']
    assert effect['observed'] and effect['failure'] is None,effect
    assert tuple(effect[k] for k in ('definitions','leafDefinitions','calls','localMayUnwind','localExceptionSites','projectedNoUnwind','unknownDeclarations','withoutLocalHandlers'))==(5,4,8,4,4,8,8,8),effect
    assert not providers['normalCallEffectReconciliation']['observed']
    actual_calls={x['instruction']:x for x in main['callEffects']}
    for row in effect['rows']:
        o=owners[row['slot']]
        assert row['call']==(o['providerCall'] if row['provider'] else o['tagCall'])
        assert row['callee']==(o['provider'] if row['provider'] else o['tagAccessor'])
        assert row['localMayUnwind']==actual_calls[row['call']]['mayUnwind']==row['provider']
        assert not row['projectedMayUnwind'] and row['unknownDeclaration']
    assert len(j['callEffectCoverage'])==8 and all(not x['mayUnwind'] for x in j['callEffectCoverage'])
    assert len(j['unwindCalls'])==8 and all(x['boundary']==0 and not x['conflictingDeclarations'] for x in j['unwindCalls'])
    abi=j['selectedCallerAbi']
    assert abi['sealed'] and abi['observed'] and abi['sealFailure'] is None and abi['firstParameterFailure'] is None and abi['failure'] is None,abi
    assert (abi['calls'],abi['providerCalls'],abi['tagCalls'],abi['registerArguments'],abi['stackBytes'])==(8,4,4,12,0),abi
    assert abi['caller']==rows[0]['caller'] and len({x['mirInstruction'] for x in abi['rows']})==8
    expected_calls={r['call']:r for r in effect['rows']}
    for x in abi['rows']:
        e=expected_calls[x['call']];assert x['slot']==e['slot'] and x['callee']==e['callee'] and x['provider']==e['provider']
        assert x['stackBytes']==0 and x['returnParts']==(0 if x['provider'] else 1)
        p0=x['firstParameter'];assert p0=={'pointerBytes':8,'pass':1 if x['provider'] else 0,'alias':2 if x['provider'] else 0,'classes':0,'objectBytes':24,'defaultShape':True},x
        if x['provider']:
            val=next(v['value'] for v in j['directCallConstants'] if v['instruction']==x['call'] and v['ordinal']==1)
            assert x['valueBits']==val and x['resultTemp'] is None
        else: assert x['resultTemp'] is not None
    physical=j['physicalCallerAbi']
    assert physical['observed'] and physical['failure'] is None,physical
    assert tuple(physical[k] for k in ('genericFunctions','frameBytes','owners','calls','registerArguments','stackArguments','reads','tagTests','callRelocations'))==(5,96,4,8,12,0,6,4,8),physical
    assert physical['callerBytes']==212 and physical['tagBytes']==10 and physical['tagInstructions']==5,physical
    assert {x['slot'] for x in physical['slots']}=={0,1,2,3} and {x['frameOffset'] for x in physical['slots']}=={-24,-48,-72,-96},physical
    control=j['normalCallerScalarControl']
    assert control['sealed'] and control['observed'] and control['sealFailure'] is None and control['failure'] is None,control
    assert tuple(control[k] for k in ('hypotheses','lowirNodes','machineNodes','predicates','events','returns'))==(1024,71,33,10,14,5),control
    item['normalCallerScalarControl']=control;item['physicalCallerAbi']=physical;item['selectedCallerAbi']=abi;item['normalCallEffectReconciliation']=effect;item['normalHandoff']=handoff;item['lexicalLocals']=rows;(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
    ledger.observe('physical-positive','observed','bounded hypothetical normal caller control; generic proof pending')
    # These genuine prior source controls still compile ordinary; neither
    # executes an unguarded or wrong-polarity program.
    for label,source in [('unguarded','unguarded-caller.cpp'),('wrong-guard','wrong-guard-caller.cpp')]:
        j,item=run(label,source);u=j['siteObservations'][1]
        assert not u['reads'] and not u['lexicalLocals'] and u['lexicalObserved']==0 and not u['lexicalComplete']
        assert not u['normalHandoff']['observed'] and not u['normalHandoff']['owners'] and u['normalHandoff']['ownerCount']==0
        assert not u['normalCallEffectReconciliation']['observed'] and u['normalCallEffectReconciliation']['calls']==0
        assert not j['selectedCallerAbi']['sealed'] and not j['selectedCallerAbi']['observed'] and j['selectedCallerAbi']['calls']==0 and j['selectedCallerAbi']['firstParameterFailure'] is None
        assert not j['physicalCallerAbi']['observed'] and j['physicalCallerAbi']['calls']==0
        control=j['normalCallerScalarControl']
        assert not control['sealed'] and not control['observed'] and control['hypotheses']==control['lowirNodes']==control['machineNodes']==control['predicates']==control['events']==control['returns']==0,control
        item['normalCallerScalarControl']=control;item['physicalCallerAbi']=j['physicalCallerAbi'];item['selectedCallerAbi']=j['selectedCallerAbi'];item['normalCallEffectReconciliation']=u['normalCallEffectReconciliation'];item['normalHandoff']=u['normalHandoff'];item['lexicalObserved']=u['lexicalObserved'];(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
        ledger.observe(label,'observed','actual no-control-seal ordinary control')
    print('Actual bounded normal caller scalar/control LowIR-machine equivalence observations; generic local/exception/Strict admission unchanged.')

try:
    verify()
except Exception as exc:
    for label,row in ledger.actions.items():
        if row['status']=='executed':
            ledger.observe(label,'observer-failed',str(exc))
    raise
