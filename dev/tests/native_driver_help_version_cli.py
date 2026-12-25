# SPDX-License-Identifier: Apache-2.0
"""Native CXC P0.5 help/version, selected CPU plan and invalid runtime."""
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
        (d/'bad.cpp').write_text('int malformed( {\n')
        before={x.name for x in d.iterdir()}
        compiler=str(a.compiler.resolve())
        def run(*args):
            r=subprocess.run([compiler,*args],cwd=d,capture_output=True,text=True,timeout=20)
            assert {x.name for x in d.iterdir()}==before,(args,'query created output')
            return r
        common=('--backend=native','--compile-device=cpu')
        top=run('--help')
        assert top.returncode==0,top.stderr
        for name in ('Usage: cxc','cxc plan','cxc emit','cxc interpret','--version','--print-plan'):
            assert name in top.stdout,(name,top.stdout)
        group=run('help','emit')
        alternate=run('emit','--help')
        assert group.returncode==alternate.returncode==0,(group.stderr,alternate.stderr)
        assert group.stdout==alternate.stdout and 'Usage: cxc emit' in group.stdout
        for name in ('ast','types','semantics','editor-facts','lowir'):
            assert name in group.stdout,group.stdout
        print_version=run(*common,'--version')
        version=run(*common,'--version','--json')
        assert print_version.returncode==version.returncode==0,(print_version.stderr,version.stderr)
        doc=json.loads(version.stdout)
        assert doc['schema']=='cxc.driver.v1' and doc['driver']=='cxc',doc
        assert doc['version'] and doc['version'] in print_version.stdout,doc
        assert doc['backend']=='native' and doc['available'] is True,doc
        assert doc['compileDeviceRequested']=='cpu' and doc['compileDevicePath']=='native-cpu',doc
        assert doc['compileDeviceStages']==[] and doc['conformance']=='partial',doc
        query=run('plan',*common,'-c','bad.cpp','-o','never.o','--json')
        assert query.returncode==0,query.stderr
        plan=json.loads(query.stdout)
        assert plan['schema']==doc['schema'] and plan['backend']=='native',plan
        assert plan['compileDeviceRequested']=='cpu' and plan['compileDevicePath']=='native-cpu',plan
        assert plan['linker'] is None and plan['argv'][-4:]==['-c','bad.cpp','-o','never.o'],plan
        # Actual compile control: the invalid source would fail if the plan had compiled.
        actual=run(*common,'-fsyntax-only','bad.cpp')
        assert actual.returncode!=0 and actual.stderr,actual
        rejected=run(*common,'--runtime=shared','-c','bad.cpp','-o','never.o')
        assert rejected.returncode!=0 and '--runtime requires the hosted backend' in rejected.stderr,rejected
        print('NATIVE_DRIVER_HELP_VERSION_CPU_PLAN_PASS')
if __name__=='__main__':
    main()
