# SPDX-License-Identifier: Apache-2.0
"""P0848R3 implicit copy eligibility of enclosing objects at the call boundary."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES = """
template<bool B> struct M {
    int n;
    M(int x):n(x){}
    M(const M&) requires B = default;
    M(const M&)=delete;
};
template<bool B> struct Outer {
    M<B> m;
    Outer(int x):m(x){}
};
"""
FUNCTIONS = """
extern "C" int accept(Outer<false>);
extern "C" Outer<false> make(int);
extern "C" int control(Outer<true>);
extern "C" Outer<true> make_control(int);
"""

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux','-std=c++20']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'call.cpp'
        src.write_text(CLASSES+"""
static_assert(!__is_constructible(Outer<false>,const Outer<false>&));
static_assert(__is_trivially_constructible(Outer<true>,const Outer<true>&));
extern "C" int accept(Outer<false> o){return o.m.n;}
extern "C" Outer<false> make(int n){return Outer<false>(n);}
extern "C" int control(Outer<true> o){return o.m.n;}
extern "C" Outer<true> make_control(int n){return Outer<true>(n);}
""",encoding='ascii')
        ir=d/'call.lowir'
        r=subprocess.run([profile[0], "emit", "lowir", *profile[1:], str(src), '-o', str(ir)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        def sig(name):
            return next(l for l in ir.read_text().splitlines() if l.startswith('function @'+name+'('))
        assert 'pass=by_address' in sig('accept'),sig('accept')
        assert 'pass=indirect_result' in sig('make') and '-> void' in sig('make'),sig('make')
        assert 'obj<4x4>' in sig('control') and 'pass=by_address' not in sig('control'),sig('control')
        assert '-> obj<4x4>' in sig('make_control'),sig('make_control')
        # Keep the class ABI entirely native. The host compiler in this
        # environment sends the implicitly noncopyable specialization
        # directly, unlike the Itanium ABI classification checked above.
        obj=d/'call.o'
        subprocess.run(profile+['-c',str(src),'-o',str(obj)],check=True,timeout=120)
        caller=d/'caller.cpp'
        caller.write_text(CLASSES+FUNCTIONS+"""
extern "C" int exercise(){
    auto x = make(3);
    auto y = make_control(4);
    return x.m.n==3 && y.m.n==4 && accept(Outer<false>(5))==5 &&
           accept(make(6))==6 && control(y)==4 ? 0 : 1;
}
""",encoding='ascii')
        co=d/'caller.o'
        subprocess.run(profile+['-c',str(caller),'-o',str(co)],check=True,timeout=120)
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise();\nint main(){return exercise();}\n',encoding='ascii')
        exe=d/'call'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),str(co),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(CLASSES+'void bad(const Outer<false>& x){Outer<false> y(x);}\n',encoding='ascii')
        r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and 'deleted' in r.stderr,r.stderr
        print('INHERITED_ELIGIBLE_COPY_CALL_PASS')
if __name__=='__main__':
    main()
