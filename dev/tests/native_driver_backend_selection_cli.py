# SPDX-License-Identifier: Apache-2.0
"""P0.6 additive backend selection metadata, no compilation or execution."""
import argparse
import json
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    a=p.parse_args()
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        (d/'bad.cpp').write_text('int broken( {\n')
        before={f.name for f in d.iterdir()}
        def run(*flags):
            r=subprocess.run([str(a.compiler.resolve()),*flags],cwd=d,capture_output=True,text=True,timeout=30)
            assert {f.name for f in d.iterdir()}==before,flags
            return r
        def doc(*flags):
            r=run(*flags,'--json')
            assert r.returncode==0,(flags,r.stderr,r.stdout)
            value=json.loads(r.stdout)
            assert value['schema']=='cxc.driver.v1',value
            return value
        def select(value, requested, selected, origin, reason):
            assert value['backendSelection']==dict(requested=requested,selected=selected,
                                                  origin=origin,reason=reason),value
            assert value['backend']==selected,value
        tail=('-c','bad.cpp','-o','never.o')
        explicit=doc('plan','--backend=native',*tail)
        select(explicit,'native','native','explicit','explicit-backend')
        assert explicit==doc('--print-plan','--backend=native',*tail)
        assert explicit['argv'][-4:]==list(tail)
        auto=doc('plan','--backend=auto',*tail)
        if auto['gnuDriver'] is None:
            select(auto,'auto','native','sdk-default','hosted-backend-unavailable')
        else:
            select(auto,'auto','gcc','sdk-default','hosted-sdk-default')
        retired=run('plan','--backend=gnu',*tail,'--json')
        assert retired.returncode==2 and json.loads(retired.stdout)['schema']=='cxc.error.v1'
        # A native action requires native even when auto would prefer hosted.
        action=doc('emit','ast','--print-plan','--backend=auto','bad.cpp','-o','never.ast')
        select(action,'auto','native','action-requirement','native-action-required')
        explicit_action=doc('emit','ast','--print-plan','--backend=native','bad.cpp','-o','never.ast')
        select(explicit_action,'native','native','explicit','explicit-backend')
        version=doc('--version','--backend=native')
        select(version,'native','native','explicit','explicit-backend')
        rejected=run('plan','--backend=invalid',*tail,'--json')
        assert rejected.returncode!=0 and json.loads(rejected.stdout)['schema']=='cxc.error.v1',rejected
        rejected=run('plan','--backend')
        assert rejected.returncode!=0 and 'missing --backend value' in rejected.stderr,rejected
        print('NATIVE_DRIVER_BACKEND_SELECTION_PASS')
if __name__=='__main__':
    main()
