# SPDX-License-Identifier: Apache-2.0
"""Empty no_unique_address immediate member initialization owns no bytes."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
struct Empty {consteval Empty(int) {}};
struct Host {
    unsigned char payload;
    [[no_unique_address]] Empty e;
    Host(unsigned char n):payload(n),e(3){}
};
struct Value {int n; consteval Value(int x):n(x) {}};
struct Control {
    unsigned char payload;
    [[no_unique_address]] Value member;
    Control(unsigned char n):payload(n),member(23){}
};
struct Ordinary {
    unsigned char payload;
    Empty e;
    Ordinary(unsigned char n):payload(n),e(3){}
};
"""

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux','-std=c++20']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'good.cpp'
        src.write_text(CLASSES+"""
static_assert(sizeof(Host)==1);
static_assert(sizeof(Ordinary)>=2);
extern "C" int exercise(unsigned char n) {
    Host x(n); Control y(n); Ordinary z(n);
    return x.payload==n && y.payload==n && y.member.n==23 && z.payload==n ? 0:1;
}
""",encoding='ascii')
        ir=d/'good.lowir'
        r=subprocess.run([profile[0], "emit", "lowir", *profile[1:], str(src), '-o', str(ir)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        text=ir.read_text()
        def body(name):
            return next(x for x in text.split('\nfunction @') if x.startswith(name+'('))
        assert 'copyobj 1x1' not in body('Host__Host'),body('Host__Host')
        assert 'copyobj 4x4' in body('Control__Control'),body('Control__Control')
        obj=d/'good.o'
        subprocess.run(profile+['-c',str(src),'-o',str(obj)],check=True,timeout=120)
        host=d/'host.cpp'
        host.write_text('extern "C" int exercise(unsigned char);\nint main(){return exercise(173);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(host),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(CLASSES+'struct Bad{[[no_unique_address]] Empty e; Bad(int n):e(n){}};\n',encoding='ascii')
        r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
        # Even an empty result must be evaluated as an immediate invocation.
        assert r.returncode!=0 and 'immediate subobject construction is not a constant expression' in r.stderr,r.stderr
        print('IMMEDIATE_OVERLAPPING_MEMBER_PASS')
if __name__=='__main__':
    main()
