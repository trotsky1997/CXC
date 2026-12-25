# SPDX-License-Identifier: Apache-2.0
"""CWG2518/P2593R1 false static assertions in uninstantiated templates."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
template<class T> struct Unsupported {
    static_assert(false,"unsupported primary");
};
template<> struct Unsupported<int> {int n;};
template<class T> constexpr int only_int(T n) {
    if constexpr(__is_same(T,int)) return n+1;
    else static_assert(false,"unsupported branch");
}
template<class T> constexpr int never_call() {
    static_assert(2+2==5,"unsupported function");
    return 0;
}
"""
BODY="""
static_assert(only_int(2)==3);
static_assert(Unsupported<int>{4}.n==4);
extern "C" int exercise(int n) {
    Unsupported<int> v{n};
    return only_int(v.n)==n+1 ? 0:1;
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
        src=d/'deferred-assert.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'deferred-assert.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [('primary','Unsupported<long> bad;'),('branch','auto bad=only_int(3L);'),('function','auto bad=never_call<int>();'),('outside','static_assert(false,"outside");')]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'static assertion' in r.stderr,(name,r.stderr)
        print('NATIVE_TEMPLATE_STATIC_ASSERT_FALSE_PASS')
if __name__=='__main__':
    main()
