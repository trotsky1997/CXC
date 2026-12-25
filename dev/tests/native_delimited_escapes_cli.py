# SPDX-License-Identifier: Apache-2.0
"""P2290R3 C++23 delimited numeric escape sequences."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES=r"""
static_assert('\x{41}'=='A' && '\o{101}'=='A');
static_assert(U'\u{1F642}'==char32_t(0x1f642));
constexpr char hex[]="\x{41}B";
constexpr char oct[]="\o{101}7";
constexpr char8_t utf8[]=u8"\u{e9}\u{1f642}";
constexpr char16_t utf16[]=u"\u{1f642}";
static_assert(sizeof(hex)==3 && hex[0]=='A' && hex[1]=='B');
static_assert(sizeof(oct)==3 && oct[0]=='A' && oct[1]=='7');
static_assert(sizeof(utf8)==7 && utf8[0]==char8_t(0xc3) &&
    utf8[1]==char8_t(0xa9) && utf8[2]==char8_t(0xf0) &&
    utf8[3]==char8_t(0x9f) && utf8[4]==char8_t(0x99) && utf8[5]==char8_t(0x82));
static_assert(sizeof(utf16)==6 && utf16[0]==char16_t(0xd83d) && utf16[1]==char16_t(0xde42));
"""
BODY="""
extern "C" int exercise(int n){
    return hex[0]+oct[1]+int(utf8[5])+n==n+65+55+130 &&
        utf16[1]==char16_t(0xde42) ? 0:1;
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
        src=d/'delimited-escapes.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'delimited-escapes.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [("empty",r"auto x='\x{}';"),("octal",r"auto x='\o{8}';"),("surrogate",r"auto x=U'\u{d800}';"),("range",r"auto x=U'\u{110000}';")]:
            bad=d/(name+'.cpp')
            bad.write_text(source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('escape' in r.stderr or 'universal character' in r.stderr or 'Unicode' in r.stderr),(name,r.stderr)
        print('NATIVE_DELIMITED_ESCAPES_PASS')
if __name__=='__main__':
    main()
