# SPDX-License-Identifier: Apache-2.0
"""Native target plan metadata; no actual cross-target execution."""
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
        (d/'options.rsp').write_text('--target=linux\n')
        before={f.name for f in d.iterdir()}
        def run(*flags):
            r=subprocess.run([str(a.compiler.resolve()),*flags],cwd=d,capture_output=True,text=True,timeout=30)
            assert {f.name for f in d.iterdir()}==before,flags
            return r
        def doc(*flags):
            r=run('plan','--backend=native',*flags,'--json')
            assert r.returncode==0,(flags,r.stderr,r.stdout)
            v=json.loads(r.stdout)
            assert v['schema']=='cxc.driver.v1' and v['backend']=='native',v
            return v
        tail=('-c','bad.cpp','-o','never.o')
        linux=doc('--target=linux',*tail)
        assert linux['targetSelection']==dict(requested='linux',selected='linux',
                  origin='explicit',reason='native-target-parser',status='known',
                  pointerBytes=8,longBytes=8),linux
        arm=doc('--target','aarch64-linux-gnu',*tail)
        assert arm['targetSelection']==dict(requested='aarch64-linux-gnu',
                  selected='aarch64-linux-gnu',origin='explicit',
                  reason='native-target-parser',status='known',pointerBytes=8,longBytes=8),arm
        default=doc(*tail)['targetSelection']
        assert default['requested'] is None and default['origin']=='sdk-default'
        assert default['status']=='known' and default['reason']=='native-host-target'
        # The final effective target is deliberately unknown if the full
        # native parser would need to account for mode or response options.
        modified=doc('--target=linux','-m32',*tail)['targetSelection']
        assert modified['status']=='unknown' and modified['selected'] is None
        assert modified['reason']=='target-modifier-unresolved'
        opaque=doc('@options.rsp',*tail)['targetSelection']
        assert opaque['status']=='unknown' and opaque['reason']=='opaque-response-file'
        opaque_value=doc('-c','bad.cpp','-o','--target=bad-target')['targetSelection']
        assert opaque_value['requested'] is None and opaque_value['status']=='known'
        for flags in [('--target=bad-target',*tail),('--target=bad-target','--target=linux',*tail)]:
            bad=run('plan','--backend=native',*flags,'--json')
            assert bad.returncode!=0 and 'unsupported target: bad-target' in bad.stdout,bad
            assert json.loads(bad.stdout)['schema']=='cxc.error.v1',bad
        print('NATIVE_DRIVER_TARGET_SELECTION_PASS')
if __name__=='__main__':
    main()
