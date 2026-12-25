# SPDX-License-Identifier: Apache-2.0
"""P2071R2 C++23 named universal character escapes."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES=r"""
static_assert(U'\N{LATIN CAPITAL LETTER A}'==U'A');
static_assert(U'\N{GREEK SMALL LETTER PI}'==char32_t(0x03c0));
static_assert(U'\N{SLIGHTLY SMILING FACE}'==char32_t(0x1f642));
constexpr char8_t utf8[]=u8"\N{GREEK SMALL LETTER PI}\N{SLIGHTLY SMILING FACE}";
constexpr char16_t utf16[]=u"\N{SLIGHTLY SMILING FACE}";
static_assert(sizeof(utf8)==7 && utf8[0]==char8_t(0xcf) &&
    utf8[1]==char8_t(0x80) && utf8[2]==char8_t(0xf0) &&
    utf8[3]==char8_t(0x9f) && utf8[4]==char8_t(0x99) && utf8[5]==char8_t(0x82));
static_assert(sizeof(utf16)==6 && utf16[0]==char16_t(0xd83d) && utf16[1]==char16_t(0xde42));
constexpr int \N{GREEK SMALL LETTER PI}=17;
static_assert(\u03c0==17);
"""
BODY=r"""
extern "C" int exercise(int n){
    return \u03c0+n==n+17 && utf8[5]==char8_t(0x82) &&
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
        src=d/'named-escapes.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'named-escapes.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [("empty",r"auto x=U'\N{}';"),("unknown",r"auto x=U'\N{NOT A REAL UNICODE NAME}';"),("case",r"auto x=U'\N{greek small letter pi}';")]:
            bad=d/(name+'.cpp')
            bad.write_text(source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('escape' in r.stderr or 'universal character' in r.stderr or 'Unicode' in r.stderr),(name,r.stderr)
        print('NATIVE_NAMED_UNICODE_ESCAPES_PASS')
if __name__=='__main__':
    main()
