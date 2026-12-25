# SPDX-License-Identifier: Apache-2.0
"""Native copy lifetime local range identity facts; no execution of source."""
import argparse
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler',required=True,type=Path)
    args=parser.parse_args()
    source=Path(__file__).resolve().parent/'fixtures/03b-copy-range/probe.cpp'
    with TemporaryDirectory() as tmp:
        facts=Path(tmp)/'copy.json'
        run=subprocess.run([str(args.compiler.resolve()),'--backend=native','--compile-device=cpu',
                            '-std=c++23','-fsyntax-only','--compile-facts',str(facts),str(source)],
                           cwd=tmp,text=True,capture_output=True,timeout=60)
        assert run.returncode==0,run.stderr+run.stdout
        report=json.loads(facts.read_text())
        assert report['factsSchema']=='cxc.lowir-facts.v1'
        fs={f['name']:f for f in report['functions']}
        for name,src,dst,equal in [('disjoint_fields',0,32,False),('identical_field',32,32,True)]:
            rows=[r for r in fs[name]['copyLifetimeEffects'] if r.get('sameSlot') is True]
            assert len(rows)==1,(name,rows)
            r=rows[0]
            assert r.get('sameRange') is equal,(name,r)
            assert r['sourceRange'].get('offset')==src and r['destinationRange'].get('offset')==dst,(name,r)
            assert r['sourceRange'].get('bytes')==32 and r['destinationRange'].get('bytes')==32,(name,r)
        rows=[r for r in fs['dynamic_field']['copyLifetimeEffects'] if r.get('sameSlot') is True]
        assert len(rows)==1,rows
        r=rows[0]
        assert r['sourceRange'].get('offset')==0,r
        assert 'offset' not in r['destinationRange'] and 'sameRange' not in r,r
        print('native copy lifetime ranges: disjoint, identical and dynamic-unknown field identities passed')


if __name__=='__main__':
    main()
