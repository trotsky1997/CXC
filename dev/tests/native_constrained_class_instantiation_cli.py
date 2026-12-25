# SPDX-License-Identifier: Apache-2.0
"""Constrained direct non-template member explicit class instantiation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux','-std=c++20']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'good.cpp'
        src.write_text("""
extern "C" int observed;
template<bool B> struct X {
    void needs_true() requires B {static_assert(B);observed+=2;}
    void needs_false() requires (!B) {static_assert(!B);observed+=4;}
    template<class U> void never_instantiated(U) {static_assert(sizeof(U)>1);}
};
template struct X<false>;
template struct X<true>;
extern "C" void exercise(){ X<true> a; X<false> b; a.needs_true();b.needs_false(); }
""",encoding='ascii')
        ir=d/'good.lowir'
        r=subprocess.run([profile[0], "emit", "lowir", *profile[1:], str(src), '-o', str(ir)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        definitions=[line for line in ir.read_text().splitlines() if line.startswith('function @')]
        assert sum('needs_true' in line for line in definitions)==1,definitions
        assert sum('needs_false' in line for line in definitions)==1,definitions
        assert not any('never_instantiated' in line for line in definitions),definitions
        obj=d/'good.o'
        subprocess.run(profile+['-c',str(src),'-o',str(obj)],check=True,timeout=120)
        host=d/'host.cpp'
        host.write_text('extern "C" {int observed=0; void exercise();}\n'
                        'int main(){exercise();return observed==6?0:1;}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(host),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text("""
template<bool B> struct X {void bad() requires B {static_assert(!B);} };
template struct X<true>;
""",encoding='ascii')
        r=subprocess.run([profile[0], "emit", "lowir", *profile[1:], str(bad), '-o', str(d/'bad.lowir')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and 'static assertion failed' in r.stderr,r.stderr

if __name__=='__main__':
    main()
