# SPDX-License-Identifier: Apache-2.0
"""C++23 native static subscript: bounded single-index syntax and normal ABI."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', required=True, type=Path)
    parser.add_argument('--elf-host-linker', required=True, type=Path)
    args = parser.parse_args()
    with TemporaryDirectory() as tmp:
        d = Path(tmp)
        source = d / 'subscript.cpp'
        source.write_text("""
struct S {
    static constexpr int operator[](int n){ return n+1; }
    static constexpr int operator[](int n,int m){ return n+m; }
};
struct T {
    template<class I> static constexpr I operator[](I n){return n;}
};
constexpr S lhs(int& order){order=order*10+1;return {};}
constexpr int index(int& order){order=order*10+2;return 3;}
constexpr bool check(){
    int order=0;
    int (*p)(int)=&S::operator[];
    return lhs(order)[index(order)]==4 && order==12 &&
        S::operator[](4,5)==9 && p(3)==4 && T{}[7L]==7L;
}
static_assert(check());
extern "C" int subscript_test(int x){
    int order=0;
    int y=lhs(order)[index(order)];
    int (*p)(int)=&S::operator[];
    return order==12 && y==4 && p(x)==x+1 && T{}[x]==x && S::operator[](x,1)==x+1 ? 0:1;
}
""", encoding='ascii')
        profile = [str(args.compiler.resolve()), '--backend=native', '--compile-device=cpu']
        obj = d / 'subscript.o'
        result = subprocess.run(profile + ['-std=c++23', '--target=linux', '-c', str(source), '-o', str(obj)],
                                text=True, capture_output=True)
        assert result.returncode == 0, result.stderr + result.stdout
        harness = d / 'harness.cpp'
        harness.write_text('extern "C" int subscript_test(int);\nint main(){return subscript_test(7);}\n', encoding='ascii')
        executable = d / 'subscript'
        subprocess.run([str(args.elf_host_linker.resolve()), str(harness), str(obj), '-o', str(executable)],
                       check=True, timeout=60)
        subprocess.run([str(executable)], check=True, timeout=20)
        for standard, invalid in (
            ('c++20', 'struct S{static int operator[](int);};'),
            ('c++23', 'struct S{static int operator[](int) const;};'),
            ('c++23', 'struct S{static virtual int operator[](int);};'),
            ('c++23', 'int operator[](int);'),
            ('c++23', 'struct S{static int operator[](int,int);}; int f(S s){return s[1,2,3];}'),
        ):
            source.write_text(invalid, encoding='ascii')
            result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], '-std='+standard, str(source)],
                                    text=True, capture_output=True)
            assert result.returncode != 0, (invalid, result.stdout)


if __name__ == '__main__':
    main()
