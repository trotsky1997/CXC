# SPDX-License-Identifier: Apache-2.0
"""P1102R2 C++23 omission of empty lambda parameter parentheses."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
constexpr auto cv=[] constexpr {return 3;};
constexpr auto noex=[] noexcept {return 4;};
constexpr auto trailing=[] -> long {return 5;};
constexpr auto both=[] constexpr noexcept -> int {return 6;};
constexpr auto immediate=[] consteval {return 7;};
static_assert(noexcept(noex()) && noexcept(both()));
static_assert(__is_same(decltype(trailing()),long));
"""
BODY="""
constexpr bool check(int n){
    auto mut=[x=n] mutable {return ++x;};
    return cv()==3 && noex()==4 && trailing()==5 && both()==6 &&
        immediate()==7 && mut()==n+1 && mut()==n+2;
}
static_assert(check(4));
extern "C" int exercise(int n){return check(n)?0:1;}
"""
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux','-std=c++23']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'omitted-parens.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'omitted-parens.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [('duplicate','auto bad=[] constexpr constexpr {return 1;};'),('immediate_combo','auto bad=[] constexpr consteval {return 1;};'),('invalid_trailing','auto bad=[] -> {return 1;};')]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('syntax error' in r.stderr or 'constexpr' in r.stderr or 'consteval' in r.stderr),(name,r.stderr)
        print('NATIVE_LAMBDA_OMITTED_PARENS_PASS')
if __name__=='__main__':
    main()
