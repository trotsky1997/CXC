# SPDX-License-Identifier: Apache-2.0
"""P0848R3 eligible copy/move constructor by-value call classification."""
import argparse
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory

CLASSES = """
template<bool B> struct W {
    int n;
    W(int x):n(x){}
    W(const W&) requires B = default;
    W(const W& rhs):n(rhs.n+1){}
};
template<bool B> struct M {
    int n;
    M(int x):n(x){}
    M(M&&) requires B = default;
    M(M&& rhs):n(rhs.n+1){}
};
template<bool B> struct Different {
    int n;
    Different(int x):n(x){}
    Different(const Different&) requires B = default;
    Different(Different& rhs):n(rhs.n+1){}
};
"""
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', required=True, type=Path)
    parser.add_argument('--elf-host-linker', required=True, type=Path)
    args=parser.parse_args()
    profile=[str(args.compiler.resolve()), '--backend=native', '--compile-device=cpu',
             '--target=linux', '-std=c++20']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'native.cpp'
        src.write_text(CLASSES+"""
extern "C" int copy_direct(W<true> w) {return w.n;}
extern "C" W<true> copy_result(int n) {return W<true>(n);}
extern "C" int copy_indirect(W<false> w) {return w.n;}
extern "C" W<false> copy_indirect_result(int n) {return W<false>(n);}
extern "C" int move_direct(M<true> w) {return w.n;}
extern "C" int move_indirect(M<false> w) {return w.n;}
extern "C" int distinct_indirect(Different<true> w) {return w.n;}
""", encoding='ascii')
        ir=d/'native.lowir'
        result=subprocess.run([profile[0], "emit", "lowir", *profile[1:], str(src), '-o', str(ir)],capture_output=True,text=True,timeout=120)
        assert result.returncode==0,result.stderr
        text=ir.read_text()
        def sig(name):
            return next(line for line in text.splitlines() if line.startswith('function @'+name+'('))
        for name in ('copy_direct','move_direct'):
            actual=sig(name)
            assert 'obj<4x4>' in actual and 'pass=by_address' not in actual, actual
        for name in ('copy_indirect','move_indirect','distinct_indirect'):
            actual=sig(name)
            assert 'pass=by_address' in actual, actual
        assert re.search(r'-> obj<4x4>',sig('copy_result')),sig('copy_result')
        assert 'pass=indirect_result' in sig('copy_indirect_result') and '-> void' in sig('copy_indirect_result'),sig('copy_indirect_result')
        # Only run host/native interop after checking the exact ABI categories.
        obj=d/'native.o'
        subprocess.run(profile+['-c',str(src),'-o',str(obj)],check=True,timeout=120)
        host=d/'host.cpp'
        host.write_text(CLASSES+"""
extern "C" int copy_direct(W<true>);
extern "C" W<true> copy_result(int);
extern "C" int copy_indirect(W<false>);
extern "C" W<false> copy_indirect_result(int);
extern "C" int move_direct(M<true>);
extern "C" int move_indirect(M<false>);
extern "C" int distinct_indirect(Different<true>);
int main() {
    W<true> a(3); W<false> b(4);
    M<true> c(5); M<false> d(6);
    Different<true> e(7);
    return copy_direct(a)==3 && copy_result(8).n==8 &&
        copy_indirect(b)==5 && copy_indirect_result(9).n==9 &&
        move_direct(static_cast<M<true>&&>(c))==5 &&
        move_indirect(static_cast<M<false>&&>(d))==7 &&
        distinct_indirect(e)==8 ? 0 : 1;
}
""",encoding='ascii')
        exe=d/'test'
        subprocess.run([str(args.elf_host_linker.resolve()),'-std=c++20',str(host),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)

if __name__=='__main__':
    main()
