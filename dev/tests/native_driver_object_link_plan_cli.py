# SPDX-License-Identifier: Apache-2.0
"""Exact P0.4 object-input link plan and P0.3 literal output routing."""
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
        (d/'good.cpp').write_text('int main() { return 42; }\n')
        profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux']
        def run(*flags):
            return subprocess.run([profile[0],*flags],cwd=d,capture_output=True,text=True,timeout=30)
        common=profile[1:]
        # Exact P0.3 literal option-valued output emits native ELF, not JSON.
        compiled=run(*common,'-c','good.cpp','-o','--json')
        assert compiled.returncode==0,compiled.stderr
        assert not compiled.stdout.startswith('{"schema":"cxc.compile.v1"'),compiled.stdout
        assert (d/'--json').read_bytes()[:6]==b'\x7fELF\x02\x01'
        # The exact P0.4 fixture uses a real object rather than a nonexistent
        # source argument; the literal output becomes the plan's input.
        (d/'--json').rename(d/'good.o')
        before={x.name for x in d.iterdir()}
        tail=['good.o','-Xlinker','--json','-lfoo','-lbar','-o','app']
        canonical=run('plan',*common,*tail,'--json')
        legacy=run('--print-plan',*common,*tail,'--json')
        assert canonical.returncode==0 and legacy.returncode==2,(canonical.stderr,legacy.stderr)
        doc=json.loads(canonical.stdout)
        assert not json.loads(legacy.stdout)["ok"]
        assert doc['schema']=='cxc.driver.v1' and doc['backend']=='native',doc
        assert doc['linker']=='native-auto' and doc['argv'][-len(tail):]==tail,doc
        assert {x.name for x in d.iterdir()}==before and not (d/'app').exists()
        # A second plan deliberately changes library order; neither fake
        # library is resolved or linked and the literal --json remains owned.
        reordered=['good.o','-lbar','-Xlinker','--json','-lfoo','-o','app']
        result=run('plan',*common,*reordered,'--json')
        assert result.returncode==0,result.stderr
        assert json.loads(result.stdout)['argv'][-len(reordered):]==reordered
        assert {x.name for x in d.iterdir()}==before
        rejected=run('plan',*common,'good.o','-Xlinker')
        assert rejected.returncode!=0 and rejected.stderr,rejected
        assert {x.name for x in d.iterdir()}==before
        print('NATIVE_DRIVER_OBJECT_LINK_PLAN_PASS')
if __name__=='__main__':
    main()
