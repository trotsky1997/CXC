# SPDX-License-Identifier: Apache-2.0
"""C++23 diagnostic directive #warning, nonexpanded text and policy."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

SOURCE="""
#define MARKER EXPANDED_VALUE
#warning active MARKER
#if 0
#warning hidden inactive
#error hidden error
#endif
constexpr int x=7;
static_assert(x==7);
extern "C" int exercise(int n){return n+x==n+7?0:1;}
"""

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu',
             '--target=linux','-std=c++23']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'warning.cpp'; src.write_text(SOURCE,encoding='ascii')
        obj=d/'warning.o'
        def compile_source(extra,output):
            return subprocess.run(profile+extra+['-c',str(src),'-o',str(output)],
                                  capture_output=True,text=True,timeout=120)
        r=compile_source([],obj)
        assert r.returncode==0,r.stderr
        assert 'warning: #warning active MARKER' in r.stderr,r.stderr
        assert 'EXPANDED_VALUE' not in r.stderr and 'hidden inactive' not in r.stderr,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        r=compile_source(['-Werror'],d/'error.o')
        assert r.returncode!=0 and '#warning active MARKER' in r.stderr,r.stderr
        r=compile_source(['-w'],d/'quiet.o')
        assert r.returncode==0 and '#warning active MARKER' not in r.stderr,r.stderr
        src.write_text('#error fatal MARKER\n',encoding='ascii')
        r=compile_source(['-w'],d/'fatal.o')
        assert r.returncode!=0 and '#error fatal MARKER' in r.stderr,r.stderr
        print('NATIVE_PP_WARNING_PASS')

if __name__=='__main__':
    main()
