# SPDX-License-Identifier: Apache-2.0
"""P2513R4 C++23 char8_t UTF-8 array initialization compatibility."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES=r"""
constexpr char a[]=u8"A\u{e9}";
constexpr unsigned char b[5]=u8"A\u{e9}";
constexpr char c[]={u8"A\u{e9}"};
constexpr unsigned char d[]={u8"A\u{e9}"};
constexpr char8_t control[]=u8"A\u{e9}";
static_assert(sizeof(a)==4 && sizeof(b)==5 && sizeof(c)==4 && sizeof(d)==4);
static_assert(a[0]=='A' && static_cast<unsigned char>(a[1])==0xc3 &&
    static_cast<unsigned char>(a[2])==0xa9 && a[3]==0);
static_assert(b[0]==65 && b[1]==0xc3 && b[2]==0xa9 && b[3]==0 && b[4]==0);
static_assert(static_cast<unsigned char>(c[1])==d[1] && d[1]==control[1]);
"""
BODY=r"""
extern "C" int exercise(int n){
    char local[]=u8"A\u{e9}";
    unsigned char bytes[5]=u8"A\u{e9}";
    local[0]=char(n);
    return local[0]==char(n) && static_cast<unsigned char>(local[1])==0xc3 &&
        bytes[2]==0xa9 && bytes[4]==0 && a[0]=='A' ? 0:1;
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
        src=d/'char8-array.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'char8-array.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [('signed', 'signed char a[]=u8"A";'),('too_short','unsigned char a[1]=u8"A";'),('pointer','const char* p=u8"A";')]:
            bad=d/(name+'.cpp')
            bad.write_text(source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('initializ' in r.stderr or 'conversion' in r.stderr or 'string literal' in r.stderr),(name,r.stderr)
        print('NATIVE_CHAR8_ARRAY_COMPAT_PASS')
if __name__=='__main__':
    main()
