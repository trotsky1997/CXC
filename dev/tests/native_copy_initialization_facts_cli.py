# SPDX-License-Identifier: Apache-2.0
"""Native fixed-range local copy/zero initialization observations; syntax only."""
import argparse
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler',required=True,type=Path)
    args=parser.parse_args()
    source=Path(__file__).resolve().parent/'fixtures/03b-copy-facts/probe.cpp'
    with TemporaryDirectory() as tmp:
        facts=Path(tmp)/'copy.json'
        run=subprocess.run([str(args.compiler.resolve()),'--backend=native','--compile-device=cpu',
                            '-std=c++23','-fsyntax-only','--compile-facts',str(facts),str(source)],
                           cwd=tmp,text=True,capture_output=True,timeout=60)
        assert run.returncode==0,run.stderr+run.stdout
        report=json.loads(facts.read_text())
        assert report['factsSchema']=='cxc.lowir-facts.v1'
        fs={f['name']:f for f in report['functions']}
        for name,off,size,zero,complete in (
                ('zero_local',0,32,True,True),('copy_local',0,32,False,True),
                ('copy_field',32,32,False,False)):
            rows=fs[name]['memoryInitialization']
            assert len(rows)==1,(name,rows)
            r=rows[0]
            assert r['offset']==off and r['size']==size and r['zeroInit']==zero and \
                r['completeSlot']==complete and r['sourceKnown'],(name,r)
            assert any(c['instruction']==r['instruction'] and c['extentKnown'] and
                       c['bytes']==size and c['zeroInit']==zero for c in fs[name]['memoryCopies']),(name,r)
            assert r['line']>0 and r['column']>0 and r['source'],(name,r)
        dynamic=fs['copy_dynamic']['memoryInitialization']
        assert dynamic==[] and fs['copy_dynamic']['memoryCopies'],dynamic
        print('native memory initialization observations: zero, whole copy, field offset, dynamic omission passed')


if __name__=='__main__':
    main()
