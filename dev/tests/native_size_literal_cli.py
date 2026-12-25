# SPDX-License-Identifier: Apache-2.0
"""C++23 P0330R8 size suffix LP64 typed literals."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
using Size=decltype(sizeof(0));
static_assert(__is_same(Size,unsigned long));
static_assert(__is_same(decltype(0z),long));
static_assert(__is_same(decltype(0Z),long));
static_assert(__is_same(decltype(0uz),Size));
static_assert(__is_same(decltype(0Zu),Size));
static_assert(__is_same(decltype(0UZ),Size));
static_assert(__is_same(decltype(0zU),Size));
static_assert(__is_same(decltype(0x8000000000000000z),Size));
static_assert(__is_same(decltype(0x7fffffffffffffffz),long));
static_assert(9223372036854775807z==9223372036854775807L);
static_assert(18446744073709551615uz==18446744073709551615UL);
static_assert(0b101z==5 && 077Z==63 && 1'000uz==1000);
"""
BODY="""
extern "C" int exercise(int n){
    auto s=1z+n; auto u=2uz+static_cast<unsigned long>(n+10);
    return s==long(n)+1 && u==static_cast<unsigned long>(n+12) ? 0:1;
}
"""
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux','-std=c++23']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'size-literal.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'size-literal.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [('decimal','auto x=9223372036854775808z;'),('unsigned','auto x=18446744073709551616uz;'),('float','auto x=1.0z;'),('mixed','auto x=1lz;')]:
            bad=d/(name+'.cpp')
            bad.write_text(source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and bool(r.stderr),(name,r.stderr)
        print('NATIVE_SIZE_LITERAL_PASS')
if __name__=='__main__':
    main()
