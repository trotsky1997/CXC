# SPDX-License-Identifier: Apache-2.0
"""Actual P0.2 native preprocess/assembly/syntax boundaries."""
import argparse
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    a=p.parse_args()
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        (d/'local.h').write_text('#define ASSEMBLY_FACTOR 7\n')
        (d/'good.cpp').write_text('''#include "local.h"
extern "C" int stage_value(int x) { return x * ASSEMBLY_FACTOR; }
''')
        (d/'bad.cpp').write_text('extern "C" int invalid_result() { return undeclared; }\n')
        initial={x.name for x in d.iterdir()}
        profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux']
        def run(*flags,ok=True):
            r=subprocess.run(profile+list(flags),cwd=d,capture_output=True,text=True,timeout=30)
            assert (r.returncode==0)==ok,(flags,r.returncode,r.stdout,r.stderr)
            return r
        # Raw preprocessing succeeds even for a semantic error.
        text=run('-E','-P','good.cpp').stdout
        assert 'stage_value' in text and 'ASSEMBLY_FACTOR' not in text and '7' in text,text
        assert '#include' not in text,text
        assert 'undeclared' in run('-E','-P','bad.cpp').stdout
        assert {x.name for x in d.iterdir()}==initial
        # File output equivalent to stdout, and no object produced.
        run('-E','-P','good.cpp','-o','preprocessed.ii')
        assert (d/'preprocessed.ii').read_text()==text
        assert {x.name for x in d.iterdir()}==initial|{'preprocessed.ii'}
        run('-S','good.cpp','-o','generated.s')
        assembly=(d/'generated.s').read_bytes()
        assert assembly and not assembly.startswith(b'\x7fELF') and b'stage_value' in assembly,assembly
        assert {x.name for x in d.iterdir()}==initial|{'preprocessed.ii','generated.s'}
        # A real valid syntax/semantic check and negative semantic check.
        run('-fsyntax-only','good.cpp')
        bad=run('-fsyntax-only','bad.cpp',ok=False)
        assert 'undeclared name' in bad.stderr or 'undeclared' in bad.stderr,bad.stderr
        assert {x.name for x in d.iterdir()}==initial|{'preprocessed.ii','generated.s'}
        # Genuine object generation is a distinct stage, not incidental.
        run('-c','good.cpp','-o','actual.o')
        obj=(d/'actual.o').read_bytes()
        assert obj[:6]==b'\x7fELF\x02\x01' and b'stage_value\x00' in obj
        assert {x.name for x in d.iterdir()}==initial|{'preprocessed.ii','generated.s','actual.o'}
        print('NATIVE_DRIVER_STAGE_MODES_PASS')
if __name__=='__main__':
    main()
