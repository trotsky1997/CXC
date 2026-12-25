# SPDX-License-Identifier: Apache-2.0
"""Deduced explicit receiver += with integral RHS and ordered evaluation."""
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
        source = d / 'assign.cpp'
        source.write_text("""
struct Value {
    int n;
    template<class T,class U> constexpr int operator+=(this T self,U rhs){self.n+=rhs;return self.n;}
};
struct Ref {
    int n;
    template<class T,class U> requires __is_same(U,int)
    constexpr int operator+=(this T&& self,U rhs){self.n+=rhs;return self.n;}
    template<class T,class U> requires __is_same(U,long)
    constexpr int operator+=(this T&& self,U rhs){self.n+=rhs*2;return self.n;}
};
constexpr Ref& lhs(Ref& r,int& order){order=order*10+2;return r;}
constexpr int rhs(int& order){order=order*10+1;return 3;}
constexpr bool check(){
    Value v{4}; Ref r{5}; int order=0;
    int a=v+=3;
    int b=lhs(r,order)+=rhs(order);
    int c=r+=2L;
    return a==7 && v.n==4 && b==8 && c==12 && r.n==12 && order==12;
}
static_assert(check());
struct Tracked {
    int n; int* copies; int* deaths;
    Tracked(int x,int*c,int*d):n(x),copies(c),deaths(d){}
    Tracked(const Tracked&s):n(s.n),copies(s.copies),deaths(s.deaths){++*copies;}
    ~Tracked(){++*deaths;}
    template<class T,class U> int operator+=(this T self,U rhs){self.n+=rhs;return self.n;}
};
extern "C" int test_add_assign(int x){
    int order=0,copies=0,deaths=0;
    Ref r{x}; Tracked v(x,&copies,&deaths);
    int a=lhs(r,order)+=rhs(order);
    int b=v+=7;
    return a==x+3 && order==12 && r.n==x+3 &&
        b==x+7 && v.n==x && copies==1 && deaths==1 ? 0:1;
}
""", encoding='ascii')
        obj = d / 'assign.o'
        result = subprocess.run(profile + ['--target=linux', '-c', str(source), '-o', str(obj)],
                                text=True, capture_output=True)
        assert result.returncode == 0, result.stderr + result.stdout
        harness = d / 'harness.cpp'
        harness.write_text('extern "C" int test_add_assign(int);\nint main(){return test_add_assign(7);}\n',
                           encoding='ascii')
        executable = d / 'assign'
        subprocess.run([str(args.elf_host_linker.resolve()), str(harness), str(obj), '-o', str(executable)],
                       check=True, timeout=60)
        subprocess.run([str(executable)], check=True, timeout=20)
        for invalid in (
            'struct S{ template<class T,class U> requires __is_same(U,int) int operator+=(this T&& self,U); }; int f(S&s){return s+=1L;}',
            'struct S{ template<class T,class U> int operator+=(this T self,U); }; int f(S&s){return s+=1.0;}',
            'struct R{}; struct S{ template<class T,class U> int operator+=(this T&& self,U); }; int f(S&s,R r){return s+=r;}',
            'struct S{ template<class T,class U> int operator+=(this T self,U&); }; int f(S&s,int&i){return s+=i;}',
            'struct S{ template<class T,class U> int operator+(this T self,U); };',
            'struct S{ template<class T> int operator+=(this T self); };',
        ):
            source.write_text(invalid, encoding='ascii')
            result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(source)],
                                    text=True, capture_output=True)
            assert result.returncode != 0, (invalid, result.stdout)


if __name__ == '__main__':
    main()
