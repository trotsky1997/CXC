# SPDX-License-Identifier: Apache-2.0
"""Real native preprocessing dependencies: conditional/generated/search/system."""
import argparse
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    a=p.parse_args()
    compiler=str(a.compiler.resolve())
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        def write(name, text):
            f=d/name
            f.parent.mkdir(parents=True,exist_ok=True)
            f.write_text(text)
        write('main.cpp', '''#include "generated.h"
#include "generated.h"
#if PICK
#include "active.h"
#else
#include "inactive.h"
#endif
#include <chosen.h>
#include <system.h>
int main() { return gen+selected+branch+sys; }
''')
        write('generated.h','#pragma once\n#include "leaf1.h"\ninline constexpr int gen=leaf;\n')
        write('leaf1.h','inline constexpr int leaf=1;\n')
        write('leaf2.h','inline constexpr int leaf=2;\n')
        write('active.h','inline constexpr int branch=3;\n')
        write('inactive.h','inline constexpr int branch=4;\n')
        write('first/chosen.h','inline constexpr int selected=5;\n')
        write('second/chosen.h','inline constexpr int selected=6;\n')
        write('system/system.h','#include "system-child.h"\ninline constexpr int sys=child;\n')
        write('system/system-child.h','inline constexpr int child=7;\n')
        profile=[compiler,'--backend=native','--compile-device=cpu','--target=linux']
        def run(flags, pick=1, reverse=False, ok=True):
            search=['-Isecond','-Ifirst'] if reverse else ['-Ifirst','-Isecond']
            r=subprocess.run(profile+search+['-isystem','system',f'-DPICK={pick}']+flags+['main.cpp'],
                             cwd=d,capture_output=True,text=True,timeout=40)
            assert (r.returncode==0)==ok,(flags,r.returncode,r.stdout,r.stderr)
            return r
        def rule(raw, target, expected, phony=False):
            # Paths contain no whitespace; only -MQ target intentionally contains a space.
            lines=raw.replace('\\\n',' ').splitlines()
            assert lines and lines[0].startswith(target+':'),raw
            actual=[Path(x).as_posix() for x in lines[0][len(target)+1:].split()]
            # Resolve absolute or relative emitted paths to the private fixture root.
            paths=[(d/x).resolve().relative_to(d).as_posix() for x in actual]
            assert len(paths)==len(set(paths)),raw
            assert set(paths)==set(expected),(paths,expected,raw)
            if phony:
                got={(d/line[:-1]).resolve().relative_to(d).as_posix() for line in lines[1:]}
                assert len(lines[1:])==len(got) and got==set(expected)-{'main.cpp'},raw
            else:
                assert len(lines)==1,raw
        common=['main.cpp','generated.h','leaf1.h','active.h','first/chosen.h']
        systems=['system/system.h','system/system-child.h']
        rule(run(['-M']).stdout,'main.o',common+systems)
        rule(run(['-MM','-MQ','a b.o','-MP']).stdout,r'a\ b.o',common,True)
        assert not (d/'main.o').exists(), 'dependency-only unexpectedly wrote object'
        write('generated.h','#pragma once\n#include "leaf2.h"\ninline constexpr int gen=leaf;\n')
        changed=['main.cpp','generated.h','leaf2.h','inactive.h','second/chosen.h']
        rule(run(['-M'],pick=0,reverse=True).stdout,'main.o',changed+systems)
        run(['-MMD','-MF','actual.d','-c','-o','actual.o'],pick=0,reverse=True)
        rule((d/'actual.d').read_text(),'actual.o',changed)
        assert (d/'actual.o').read_bytes()[:4]==b'\x7fELF','expected actual object'
        write('generated.h','#include "absent-generated-leaf.h"\n')
        failure=run(['-MM'],ok=False)
        assert 'generated.h:1:2: include file not found' in failure.stderr, failure.stderr
        assert not failure.stdout.strip(),failure.stdout
        print('NATIVE_DEPENDENCY_HEADER_SELECTION_PASS')
if __name__=='__main__':
    main()
