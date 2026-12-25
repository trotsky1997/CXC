# SPDX-License-Identifier: Apache-2.0
"""Advisory initialization across direct numeric by-value calls. Never executes probe."""
import argparse
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler',required=True,type=Path)
    args=parser.parse_args()
    source=Path(__file__).resolve().parent/'fixtures/03b-init-call/probe.cpp'
    with TemporaryDirectory() as tmp:
        facts=Path(tmp)/'call.json'
        run=subprocess.run([str(args.compiler.resolve()),'--backend=native','--compile-device=cpu',
                            '-std=c++23','-fsyntax-only','--compile-facts',str(facts),str(source)],
                           cwd=tmp,text=True,capture_output=True,timeout=60)
        assert run.returncode==0,run.stderr+run.stdout
        report=json.loads(facts.read_text())
        assert report['factsSchema']=='cxc.lowir-facts.v1'
        functions={f['name']:f for f in report['functions']}
        clean=functions['call_clean']['localInitialization']
        assert clean['status']=='computed' and clean['advisory'],clean
        assert clean['diagnostics']==[],clean
        missing=functions['call_missing']['localInitialization']
        expected=next(i for i,line in enumerate(source.read_text().splitlines(),1) if 'missing-path' in line)
        assert missing['status']=='computed' and missing['advisory'],missing
        assert any(d.get('slotName')=='value' and d.get('line')==expected for d in missing['diagnostics']),missing
        for name in ('exposed_local','pointer_argument','indirect_call','exception_path'):
            stage=functions[name]['localInitialization']
            assert stage['status']=='unsupported' and stage['advisory'],(name,stage)
        print('native numeric-call init facts: one positive, one missing-path diagnostic and four fail-closed controls passed')


if __name__=='__main__':
    main()
