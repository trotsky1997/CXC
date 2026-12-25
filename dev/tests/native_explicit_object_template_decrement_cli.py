# SPDX-License-Identifier: Apache-2.0
"""Deduced explicit object --: prefix/postfix, value and reference ABI."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', required=True, type=Path)
    parser.add_argument('--elf-host-linker', required=True, type=Path)
    args = parser.parse_args()
    profile = [str(args.compiler.resolve()), '--backend=native', '--compile-device=cpu', '-std=c++23']
    with TemporaryDirectory() as tmp:
        d = Path(tmp)
        source = d / 'decrement.cpp'
        source.write_text("""
struct Value {
    int n;
    template<class T> constexpr int operator--(this T self) {return --self.n;}
    template<class T> constexpr int operator--(this T self,int dummy) {return self.n--+dummy*100;}
};
struct Ref {
    int n;
    template<class T> constexpr int operator--(this T&& self) {return --self.n;}
    template<class T> constexpr int operator--(this T&& self,int dummy) {return self.n--+dummy*100;}
};
constexpr bool check(){
    Value v{8}; Ref r{8};
    return --v==7 && v.n==8 && v--==8 && v.n==8 &&
        --r==7 && r.n==7 && r--==7 && r.n==6 &&
        --Ref{5}==4 && Ref{5}--==5;
}
static_assert(check());
struct Tracked {
    int n; int* copies; int* deaths;
    Tracked(int x,int* c,int* d):n(x),copies(c),deaths(d){}
    Tracked(const Tracked& s):n(s.n),copies(s.copies),deaths(s.deaths){++*copies;}
    ~Tracked(){++*deaths;}
    template<class T> int operator--(this T self){return --self.n;}
    template<class T> int operator--(this T self,int dummy){return self.n--+dummy*100;}
};
extern "C" int decrement_test(int x){
    int copies=0,deaths=0;
    Tracked v(x,&copies,&deaths);
    Ref r{x};
    int a=--v,b=v--,c=--r,d=r--;
    return a==x-1 && b==x && v.n==x && copies==2 && deaths==2 &&
        c==x-1 && d==x-1 && r.n==x-2 ? 0:1;
}
""", encoding='ascii')
        obj = d / 'decrement.o'
        result = subprocess.run(profile + ['--target=linux', '-c', str(source), '-o', str(obj)],
                                text=True, capture_output=True)
        assert result.returncode == 0, result.stderr + result.stdout
        harness = d / 'harness.cpp'
        harness.write_text('extern "C" int decrement_test(int);\nint main(){return decrement_test(7);}\n', encoding='ascii')
        executable = d / 'decrement'
        subprocess.run([str(args.elf_host_linker.resolve()), str(harness), str(obj), '-o', str(executable)],
                       check=True, timeout=60)
        subprocess.run([str(executable)], check=True, timeout=20)
        for invalid in (
            'struct S { template<class T> int operator--(this T self,long dummy); };',
            'struct S { template<class T> int operator--(this T self,int& dummy); };',
            'struct S { template<class T> int operator--(this T self,int dummy=0); };',
            'struct S { template<class T> int operator--(this T self,int,int); };',
            'struct S { template<class T> int operator+(this T self); };',
            'struct S { template<class T> int get(this T&& self,int n); };',
        ):
            source.write_text(invalid, encoding='ascii')
            result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(source)],
                                    text=True, capture_output=True)
            assert result.returncode != 0, (invalid, result.stdout)


if __name__ == '__main__':
    main()
