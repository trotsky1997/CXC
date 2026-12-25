# SPDX-License-Identifier: Apache-2.0
"""Bounded P1.9 native Strict/Verified unavailable policy; no execution."""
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
        source='int main() { return 42; }\n'
        (d/'good.cpp').write_text(source)
        before={f.name for f in d.iterdir()}
        native=('--backend=native','--compile-device=cpu')
        def run(*flags):
            r=subprocess.run([str(a.compiler.resolve()),*native,*flags],cwd=d,capture_output=True,text=True,timeout=30)
            assert {f.name for f in d.iterdir()}==before,flags
            assert (d/'good.cpp').read_text()==source,flags
            return r
        legacy=run('--safety=legacy','-fsyntax-only','good.cpp')
        assert legacy.returncode==0,legacy.stderr
        def reject(flags,text):
            r=run(*flags,'-c','good.cpp','-o','never.o','--json')
            assert r.returncode!=0,(flags,r.stdout)
            v=json.loads(r.stdout)
            assert v['schema']=='cxc.compile.v1' and v['ok'] is False and v['exitCode']==r.returncode,v
            assert text in v['error'],v
            assert v['diagnostics']==[] and v['factsStatus']=='driver-error',v
            return v
        unavailable='the strict C++ subset needs the CXC hosted C++ frontend'
        short=reject(('--strict',),unavailable)
        b=reject(('--safety=strict',),unavailable)
        assert short['error']==b['error']
        reject(('--verified',),unavailable)
        reject(('--safety=verified',),unavailable)
        reject(('--portable',),unavailable)
        reject(('--safety-report=never.report',),unavailable)
        reject(('--safety=legacy','--portable'),'safety options require strict or verified mode')
        # Native backend cannot validate the combined policy because it lacks
        # the hosted frontend. It rejects, but the policy-conflict diagnostic
        # is separately unproved on a hosted backend.
        reject(('--strict','--verified'),unavailable)
        reject(('--verified','--strict'),unavailable)
        print('NATIVE_STRICT_ROUTE_REJECTION_PASS')
if __name__=='__main__':
    main()
