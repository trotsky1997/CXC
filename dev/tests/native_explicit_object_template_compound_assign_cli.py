# SPDX-License-Identifier: Apache-2.0
"""Remaining explicit-object compound assignment tokens, one native test each."""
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
    # All cases use positive, representable operands; divisors are nonzero
    # and shift count is smaller than the promoted integer width.
    cases = (
        ('sub', '-=', 11), ('mul', '*=', 26), ('div', '/=', 6),
        ('mod', '%=', 1), ('and', '&=', 0), ('or', '|=', 15),
        ('xor', '^=', 15), ('shl', '<<=', 52), ('shr', '>>=', 3),
    )
    with TemporaryDirectory() as tmp:
        d = Path(tmp)
        for name, op, expected in cases:
            source = d / (name + '.cpp')
            source.write_text("""
struct Value {
    int n;
    template<class T,class U> constexpr int operator@OP@(this T self,U rhs) {
        self.n @OP@ rhs; return self.n;
    }
};
struct Ref {
    int n;
    template<class T,class U> requires __is_same(U,int)
    constexpr int operator@OP@(this T&& self,U rhs) {
        self.n @OP@ rhs; return self.n;
    }
};
constexpr int rhs(int& order){order=order*10+1;return 2;}
constexpr Ref& lhs(Ref&r,int& order){order=order*10+2;return r;}
constexpr bool check(){
    Value v{13}; Ref r{13}; int order=0;
    int a=v @OP@ 2;
    int b=lhs(r,order) @OP@ rhs(order);
    return a==@EXPECTED@ && v.n==13 && b==@EXPECTED@ && r.n==@EXPECTED@ && order==12;
}
static_assert(check());
struct Tracked{
    int n; int* copies; int* deaths;
    Tracked(int x,int*c,int*d):n(x),copies(c),deaths(d){}
    Tracked(const Tracked&s):n(s.n),copies(s.copies),deaths(s.deaths){++*copies;}
    ~Tracked(){++*deaths;}
    template<class T,class U> int operator@OP@(this T self,U rhs){
        self.n @OP@ rhs;return self.n;
    }
};
extern "C" int test_compound(){
    int order=0,copies=0,deaths=0;
    Tracked v(13,&copies,&deaths); Ref r{13};
    int a=v @OP@ 2;
    int b=lhs(r,order) @OP@ rhs(order);
    return a==@EXPECTED@ && v.n==13 && copies==1 && deaths==1 &&
        b==@EXPECTED@ && r.n==@EXPECTED@ && order==12 ? 0:1;
}
""".replace('@OP@', op).replace('@EXPECTED@', str(expected)), encoding='ascii')
            obj = d / (name + '.o')
            result = subprocess.run(profile + ['--target=linux', '-c', str(source), '-o', str(obj)],
                                    text=True, capture_output=True)
            assert result.returncode == 0, (name, result.stderr + result.stdout)
            harness = d / 'harness.cpp'
            harness.write_text('extern "C" int test_compound();\nint main(){return test_compound();}\n', encoding='ascii')
            executable = d / (name + '-run')
            subprocess.run([str(args.elf_host_linker.resolve()), str(harness), str(obj), '-o', str(executable)],
                           check=True, timeout=60)
            subprocess.run([str(executable)], check=True, timeout=20)
            for invalid in (
                'struct S{template<class T,class U> requires __is_same(U,int) int operator@OP@(this T&& self,U);}; int f(S&s){return s @OP@ 2L;}',
                'struct S{template<class T,class U> int operator@OP@(this T self,U);}; int f(S&s){return s @OP@ 2.0;}',
                'struct S{template<class T,class U> int operator@OP@(this T self,U&);}; int f(S&s,int&i){return s @OP@ i;}',
            ):
                source.write_text(invalid.replace('@OP@', op), encoding='ascii')
                result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(source)],
                                        text=True, capture_output=True)
                assert result.returncode != 0, (name, invalid, result.stdout)
            print(name, 'PASS', flush=True)
        invalid = d / 'unsupported.cpp'
        for text in (
            'struct S{template<class T,class U> int operator=(this T self,U rhs);};',
            'struct S{template<class T,class U> int operator+(this T self,U rhs);};',
            'struct S{template<class T,class U> int get(this T self,U rhs);};',
        ):
            invalid.write_text(text, encoding='ascii')
            result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(invalid)], text=True, capture_output=True)
            assert result.returncode != 0, (text, result.stdout)


if __name__ == '__main__':
    main()
