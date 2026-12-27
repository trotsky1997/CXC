#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Strict actual whole-provider function source progression."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--cx-root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);cx=a.cx_root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
fixture=Path(__file__).resolve().parent/'fixtures/native_expected_return'
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23',
      '--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding',
      '-fno-exceptions','-nostdinc','-nostdinc++','-O0','-I',cx/'src/runtime']
seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
def run(name,args,rc):
    argv=list(map(str,args));t=time.monotonic_ns();v=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={'argv':argv,'rc':v.returncode,'elapsedNs':time.monotonic_ns()-t}
    (d/(name+'.stdout')).write_bytes(v.stdout);(d/(name+'.stderr')).write_bytes(v.stderr);save()
    assert v.returncode==rc,(name,v.returncode,v.stderr)
keys=('expectedProviderUnexpectedPrimaries','expectedProviderUnexpectedGuides','expectedProviderUnexpectedSelections','expectedProviderPrimaryDeclarations','expectedProviderPrimaryConstraints','expectedProviderVoidForwardObserved','expectedProviderVoidForwardDeclarations','expectedProviderDeclarationAliases','expectedProviderAliasPrototypes','expectedProviderIdentityAssertions','expectedProviderLayoutObjects','expectedProviderLayoutQueries','expectedProviderSourceFunctions','expectedProviderSourceReturns','expectedProviderSourceErrors','expectedProviderSourceValues')
generic='template declaration outside native basic concrete function proof'
for name,expected in {'provider': (1, 1, 2, 1, 2, 1, 1, 2, 2, 1, 1, 6, 3, 3, 2, 1), 'duplicate-layout-object': (1, 1, 2, 1, 2, 1, 1, 2, 2, 1, 1, 6, 0, 0, 0, 0), 'wrong-layout-order': (1, 1, 2, 1, 2, 1, 1, 2, 2, 1, 0, 0, 0, 0, 0, 0), 'duplicate-identity-assert': (1, 1, 2, 1, 2, 1, 1, 2, 2, 1, 1, 6, 0, 0, 0, 0), 'duplicate-task-alias': (1, 1, 2, 1, 2, 1, 1, 2, 2, 1, 1, 6, 0, 0, 0, 0), 'void-demand': (1, 1, 2, 1, 2, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0), 'wrong-constructor-tag': (0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0), 'extra-constructor-body': (0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0), 'provider-whole-extra-statement': (0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)}.items():
    obj=d/(name+'.strict.o');safety=d/(name+'.safety.jsonl')
    run('strict-'+name,[*base,'--strict','--safety-report='+str(safety),'-c',fixture/(name+'.cpp'),'-o',obj],1)
    assert not obj.exists()
    rows=[json.loads(x) for x in safety.read_text().splitlines()]
    q=next(x for x in rows if x['kind']=='summary')
    seen['strict-'+name]['report']=rows;save()
    assert not q['accepted'] and q['objectBytes']==0 and not q['validatedLowIR'] and not q['validatedMachine'] and not q['validatedABI'] and not q['validatedObject'],q
    assert tuple(q[k] for k in keys)==expected,(name,{k:q[k] for k in keys},expected)
    refusals=[x for x in rows if x.get('message')==generic]
    unexpected=[x for x in refusals if x.get('file','').endswith('/cx/native_unexpected.hpp')]
    assert sorted(x['line'] for x in unexpected)==([] if name in ('provider','void-demand','duplicate-task-alias','duplicate-identity-assert','duplicate-layout-object','wrong-layout-order') else [11,19]),rows
    if name in ('provider','void-demand','duplicate-task-alias','duplicate-identity-assert','duplicate-layout-object','wrong-layout-order'):
        assert sorted(x['line'] for x in refusals if x.get('file','').endswith('/cx/native_expected_primary.hpp'))==([50] if name=='void-demand' else []),rows
        assert q['expectedReturnSourceEnrollments']==3 and q['expectedSourcePending']==3,q
        global_refusals=[x for x in rows if x.get('message')=='global object outside native scalar scope']
        layout_pending=[x for x in rows if x.get('message')=='expected provider layout object source checked; physical data/ABI proof remains unsupported']
        assert len(layout_pending)==expected[-6],rows
        if name in ('wrong-layout-order','void-demand'):assert len(global_refusals)==1,rows
        elif name=='duplicate-layout-object':assert len(global_refusals)==1 and global_refusals[0]['file'].endswith('/duplicate-layout-object.cpp'),rows
        else:assert not global_refusals,rows
        runtime_refusals=[x for x in rows if x.get('message')=='function result/arity outside native scalar scope']
        if name=='provider':
            assert not runtime_refusals,rows
            assert not any(x.get('message') in ('return result does not match actual function result type','native scalar scope requires a proved direct scalar operand','native scalar conversion sequence is not proved safe') for x in rows),rows
            assert len([x for x in rows if x.get('message')=='expected return source enrolled; lifetime, physical and ABI proof remain unsupported'])==3,rows
            assert len([x for x in rows if x.get('kind')=='diagnostic'])==4,rows
        else:assert runtime_refusals,rows
        aliases=[x for x in rows if x.get('message')=='type alias outside the checked native scalar type identity']
        if name in ('provider','duplicate-task-alias','duplicate-identity-assert','duplicate-layout-object','wrong-layout-order'):
            assert not any(x.get('file','').endswith('/cxrt.hpp') for x in aliases),rows
            assert not any(x.get('message')=='expected provider declaration-only aliases/prototypes reconciliation failed' for x in rows),rows
            if name!='duplicate-task-alias':assert not aliases,rows
            else:assert any(x.get('file','').endswith('/duplicate-task-alias.cpp') for x in aliases),rows
        else:assert any(x.get('file','').endswith('/cxrt.hpp') for x in aliases),rows
        identity_refusals=[x for x in rows if x.get('message')=='declaration outside native scalar scope']
        if name!='void-demand':
            assert not any(x.get('file','').endswith('/provider.cpp') and x.get('line')==3 for x in identity_refusals),rows
            assert any(x.get('file','').endswith('/duplicate-identity-assert.cpp') and x.get('line')==3 for x in identity_refusals)==(name=='duplicate-identity-assert'),rows
        else:assert any(x.get('file','').endswith('/provider.cpp') and x.get('line')==3 for x in identity_refusals),rows
    else:
        if name=='provider-whole-extra-statement':
            assert q['expectedReturnSourceEnrollments']==3 and q['expectedSourcePending']==3,q
            assert any(x.get('message')=='function result/arity outside native scalar scope' for x in rows),rows
        else:assert q['expectedReturnSourceEnrollments']==0 and q['expectedSourcePending']==0,q
# A real contradictory assertion is rejected by the semantic producer,
# before any scoped Strict source observation or physical transaction.
name='contradictory-identity-assert';obj=d/(name+'.strict.o');diag=d/(name+'.diagnostics.json')
run('strict-'+name,[*base,'--strict','--diagnostic-facts='+str(diag),'-c',fixture/(name+'.cpp'),'-o',obj],1)
assert not obj.exists()
q=json.loads(diag.read_text());seen['strict-'+name]['diagnostics']=q;save()
assert q['complete'] and not q['accepted'] and len(q['diagnostics'])==1,q
assert q['diagnostics'][0]['stage']=='semantic' and q['diagnostics'][0]['message']=='static assertion failed' and q['diagnostics'][0]['location']['line']==3,q
print('Actual whole provider function source checked; mandatory layout/return physical lifetime ABI pending findings and all negatives refused, no artifacts.')
