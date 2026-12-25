# SPDX-License-Identifier: Apache-2.0
"""Native copy-object overlap facts with fixed ranges and unknown offset. Syntax only."""
import argparse
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler',required=True,type=Path)
    args=parser.parse_args()
    source=Path(__file__).resolve().parent/'fixtures/03b-transfer-overlap/probe.cpp'
    with TemporaryDirectory() as tmp:
        facts=Path(tmp)/'transfer.json'
        run=subprocess.run([str(args.compiler.resolve()),'--backend=native','--compile-device=cpu',
                            '-std=c++23','-fsyntax-only','--compile-facts',str(facts),str(source)],
                           cwd=tmp,text=True,capture_output=True,timeout=60)
        assert run.returncode==0,run.stderr+run.stdout
        report=json.loads(facts.read_text())
        assert report['factsSchema']=='cxc.lowir-facts.v1'
        fs={f['name']:f for f in report['functions']}
        for name,src,dst,relation in [('nonadjacent_copy',0,64,1),('self_copy',32,32,2)]:
            rows=[r for r in fs[name]['memoryTransferOverlap'] if r['sameSlot']]
            assert len(rows)==1,(name,rows)
            r=rows[0]
            assert r['relation']==relation and r['policy']==1,(name,r)
            assert r.get('sourceOffset')==src and r.get('destinationOffset')==dst,(name,r)
            assert r.get('sourceBytes')==32 and r.get('destinationBytes')==32,(name,r)
        rows=[r for r in fs['indexed_copy']['memoryTransferOverlap'] if r['sameSlot']]
        assert len(rows)==1,rows
        r=rows[0]
        assert r['relation']==0 and r.get('sourceOffset')==0 and 'destinationOffset' not in r,r
        print('native transfer overlap: disjoint, same-range and unknown dynamic cases passed')


if __name__=='__main__':
    main()
