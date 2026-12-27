#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""One host-only production NativeLinkTransactionFile rollback control."""
import argparse
import json
import os
from pathlib import Path
import sys

sys.dont_write_bytecode=True

def check(ok,detail):
    if not ok:raise AssertionError(detail)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('cxc-source','receipts'):p.add_argument('--'+k,type=Path,required=True)
    a=p.parse_args();src=a.cxc_source.resolve(strict=True)
    fixture=Path(__file__).with_name('native_grouped_expected_transaction_rollback_unit.cpp').resolve(strict=True)
    header=src/'dev/src/driver/native_link_transaction.h';harness=src/'dev/tests/native_formal_action_receipt.py'
    sys.path.insert(0,str(harness.parent))
    from native_formal_action_receipt import ActionLedger
    ledger=ActionLedger(a.receipts);d=ledger.directory
    compiler=Path('/usr/bin/g++').resolve(strict=True);tracer=Path('/usr/bin/strace').resolve(strict=True)
    app=d/'rollback-host';sandbox=d/'controlled-output';sandbox.mkdir()
    names=('combined.obj','safety.jsonl','ownership.json')
    sentinels=[sandbox/k for k in names]
    trace=d/'rollback.trace'
    os.environ.clear();os.environ.update(HOME=str(d),LC_ALL='C',NO_COLOR='1',PATH='/usr/bin:/bin')
    cmd=[compiler,'-std=c++23','-O0','-Wall','-Wextra','-pedantic','-I'+str(src/'dev/src'),fixture,'-o',app]
    row=ledger.run('host-build',cmd,inputs=[compiler,fixture,header,harness],outputs=[app],expected_rc=0,timeout=120)
    ledger.observe('host-build','observed','actual maintenance host build of exact production reversible class')
    elapsed=row['elapsedNs']
    wrapped=[tracer,'--kill-on-exit','-f','-ttt','-yy','-s','4096','-e','trace=execve,execveat,connect,rename,renameat,renameat2,link,linkat,unlink,unlinkat,rmdir',
             '-o',trace,app,sandbox]
    row=ledger.run('rollback',wrapped,inputs=[tracer,app],outputs=[trace,*sentinels],expected_rc=42,timeout=60)
    try:
        lines=(d/'rollback.stdout').read_text().splitlines()
        check(lines[-1]=='ACTUAL_GROUPED_OUTPUT_ROLLBACK_PASS' and len(lines)==8,lines)
        stage_text=[lines[i].split('=',1)[1] for i in range(3)]
        stages=list(map(Path,stage_text))
        check(len(set(stages))==3 and all(s.name=='new' and s.parent.parent==sandbox and not s.parent.exists() for s in stages),stages)
        check(lines[3]=='failure=cannot publish native link output: '+str(sentinels[2]),lines)
        expected=[b'prior-object\x00x',b'prior-safety\x00y',b'prior-ownership\x00z']
        check(set(sandbox.iterdir())==set(sentinels) and [s.read_bytes() for s in sentinels]==expected,sentinels)
        for i,path in enumerate(sentinels):
            st=path.stat();check(lines[4+i]==f'restored{i}={st.st_dev}:{st.st_ino}:{st.st_size}',lines)
        raw=trace.read_text()
        check(raw.count('execve(')==1 and 'execveat(' not in raw and 'connect(' not in raw,raw)
        for i,stage in enumerate(stage_text):
            stage_dir=stage.rsplit('/',1)[0]
            backup=stage_dir+'/previous';dest=sentinels[i]
            check(any(f'link("{dest}", "{backup}")' in x and x.rstrip().endswith('= 0') for x in raw.splitlines()),raw)
            install=[x for x in raw.splitlines() if f'rename("{stage}", "{dest}")' in x]
            check(len(install)==1 and ('ENOENT' in install[0] if i==2 else install[0].rstrip().endswith('= 0')),install)
            restores=[x for x in raw.splitlines() if f'rename("{backup}", "{dest}")' in x]
            check(len(restores)==(0 if i==2 else 1) and all(x.rstrip().endswith('= 0') for x in restores),restores)
            check(any(f'rmdir("{stage_dir}")' in x and x.rstrip().endswith('= 0') for x in raw.splitlines()),raw)
        check(any(f'unlink("{stage_text[2]}")' in x and x.rstrip().endswith('= 0') for x in raw.splitlines()),raw)
        ledger.observe('rollback','observed','actual third rename refusal after first two publications; prior inode/bytes restored and stages removed')
        (d/'rollback-observations.json').write_text(json.dumps({'maintenanceHostBuildActions':1,'testActions':1,
            'hostBuildElapsedNs':elapsed,'hostExecutableBytes':app.stat().st_size,'rollbackElapsedNs':row['elapsedNs'],
            'testExit':row['rc'],'priorSentinels':3,'publishedBeforeFailure':2,'failedPublications':1,
            'restoredPriorInodes':3,'priorBytes':[len(v) for v in expected],'stageDirectoriesRemoved':3,
            'failure':lines[3],'nativeCxcCompilerActions':0,'groupedPositiveReplay':False,'fullStrict':False},indent=2)+'\n')
        print('ACTUAL_PRODUCTION_GROUPED_TRANSACTION_ROLLBACK_PASS',flush=True)
    except Exception as ex:
        ledger.observe('rollback','observer-failed',str(ex));raise

if __name__=='__main__':main()
