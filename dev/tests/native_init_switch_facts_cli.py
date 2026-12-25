# SPDX-License-Identifier: Apache-2.0
"""Native advisory local-slot initialization across switch CFG edges. Never executes probe."""
import argparse
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler',required=True,type=Path)
    args=parser.parse_args()
    source=Path(__file__).resolve().parent/'fixtures/03b-init-switch/probe.cpp'
    with TemporaryDirectory() as tmp:
        facts=Path(tmp)/'switch.json'
        run=subprocess.run([str(args.compiler.resolve()),'--backend=native','--compile-device=cpu',
                            '-std=c++23','-fsyntax-only','--compile-facts',str(facts),str(source)],
                           cwd=tmp,text=True,capture_output=True,timeout=60)
        assert run.returncode==0,run.stderr+run.stdout
        report=json.loads(facts.read_text())
        assert report['factsSchema']=='cxc.lowir-facts.v1'
        functions={f['name']:f for f in report['functions']}
        lines=source.read_text().splitlines()
        for name in ('switch_clean','switch_shared'):
            positive=functions[name]['localInitialization']
            assert positive['status']=='computed' and positive['advisory'],positive
            assert positive['diagnostics']==[],positive
        for name,label in [('switch_missing','missing-default'),('switch_case_missing','missing-case')]:
            negative=functions[name]['localInitialization']
            expected=next(i for i,line in enumerate(lines,1) if label in line)
            assert negative['status']=='computed' and negative['advisory'],negative
            assert any(d.get('slotName')=='value' and d.get('line')==expected for d in negative['diagnostics']),negative
        unknown=functions['unknown_address']['localInitialization']
        assert unknown['status']=='unsupported' and unknown['advisory'],unknown
        print('native switch initialization: both-branch/default coverage, missing default and unsupported indirect access passed')


if __name__=='__main__':
    main()
