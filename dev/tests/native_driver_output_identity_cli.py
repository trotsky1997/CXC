# SPDX-License-Identifier: Apache-2.0
"""P1.11 input/output identity via owned paths, symlinks and hardlinks."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu']
    with tempfile.TemporaryDirectory() as tmp:
        d=Path(tmp)
        source=d/'owned.cpp'
        original=b'int main() { return 42; }\n'
        source.write_bytes(original)
        symlink=d/'alias-s.cpp'
        hardlink=d/'alias-h.cpp'
        symlink.symlink_to(source.name)
        hardlink.hardlink_to(source)
        initial={x.name for x in d.iterdir()}
        def preserved():
            for f in (source,symlink,hardlink):
                assert f.read_bytes()==original,f
            assert symlink.is_symlink()
            assert source.samefile(symlink) and source.samefile(hardlink)
        def run(*flags,ok=True):
            r=subprocess.run(profile+list(flags),cwd=d,capture_output=True,text=True,timeout=30)
            assert (r.returncode==0)==ok,(flags,r.returncode,r.stdout,r.stderr)
            preserved()
            return r
        # Test the production identity guard against only test-owned inputs.
        # No real project/user file is targeted.
        for mode,output in [('-c','owned.cpp'),('-E','./owned.cpp'),
                            ('-S','alias-s.cpp'),('-c','alias-h.cpp')]:
            r=run(mode,'owned.cpp','-o',output,ok=False)
            assert 'is the same as the output file' in r.stderr,r.stderr
            assert {x.name for x in d.iterdir()}==initial
        r=run('-fsyntax-only','owned.cpp','--compile-facts','alias-h.cpp','--json',ok=False)
        doc=json.loads(r.stdout)
        assert doc['schema']=='cxc.compile.v1' and doc['ok'] is False
        assert doc['exitCode']==r.returncode and 'is the same as the output file' in doc['stderr'],doc
        assert {x.name for x in d.iterdir()}==initial
        # Actual success on distinct owned output proves the command is
        # otherwise valid and does not reject all outputs.
        run('-c','owned.cpp','-o','good.o')
        assert (d/'good.o').read_bytes()[:4]==b'\x7fELF'
        r=run('-fsyntax-only','owned.cpp','--compile-facts','good.json','--json')
        assert json.loads(r.stdout)['ok'] is True
        assert json.loads((d/'good.json').read_text())['factsSchema']=='cxc.lowir-facts.v1'
        assert {x.name for x in d.iterdir()}==initial|{'good.o','good.json'}
        print('NATIVE_DRIVER_OUTPUT_IDENTITY_PASS')
if __name__=='__main__':
    main()
