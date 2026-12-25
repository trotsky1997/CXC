# SPDX-License-Identifier: Apache-2.0
"""C++23 static call operators: normal ABI and object-expression evaluation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', required=True, type=Path)
    parser.add_argument('--elf-host-linker', required=True, type=Path)
    args = parser.parse_args()
    profile = [str(args.compiler.resolve()), '--backend=native', '--compile-device=cpu']
    with TemporaryDirectory() as tmp:
        d = Path(tmp)
        source = d / 'static_call.cpp'
        source.write_text("""
struct Add {
    static constexpr int operator()(int n) { return n + 1; }
};
struct Identity {
    template<class T> static constexpr T&& operator()(T&& x) {
        return static_cast<T&&>(x);
    }
};
constexpr Add produce(int& side) { ++side; return {}; }
constexpr bool check() {
    int side=0;
    int x=2;
    int (*p)(int)=&Add::operator();
    return produce(side)(x)==3 && side==1 &&
           Add::operator()(x)==3 && p(x)==3 &&
           &Identity{}(x)==&x && Identity{}(4)==4;
}
static_assert(check());
extern "C" int call_static(int x) {
    int side=0;
    int (*p)(int)=&Add::operator();
    int y=produce(side)(x);
    if (side!=1 || &Identity{}(x)!=&x) return 1;
    if (y!=x+1 || p(x)!=x+1 || Add::operator()(x)!=x+1) return 2;
    return 0;
}
""", encoding='ascii')
        obj = d / 'static.o'
        result = subprocess.run(profile + ['-std=c++23', '--target=linux', '-c', str(source), '-o', str(obj)],
                                text=True, capture_output=True)
        assert result.returncode == 0, result.stderr + result.stdout
        harness = d / 'harness.cpp'
        harness.write_text('extern "C" int call_static(int);\nint main(){ return call_static(7); }\n',
                           encoding='ascii')
        executable = d / 'static'
        subprocess.run([str(args.elf_host_linker.resolve()), str(harness), str(obj), '-o', str(executable)],
                       check=True, timeout=60)
        subprocess.run([str(executable)], check=True, timeout=20)
        for standard, invalid in (
            ('c++20', 'struct S { static int operator()(int); };'),
            ('c++23', 'struct S { static int operator+(S,S); };'),
            ('c++23', 'struct S { static int operator()(int) const; };'),
            ('c++23', 'struct S { static int operator()(int) &; };'),
            ('c++23', 'struct S { static virtual int operator()(int); };'),
            ('c++23', 'int operator()(int);'),
        ):
            source.write_text(invalid, encoding='ascii')
            result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], '-std=' + standard, str(source)],
                                    text=True, capture_output=True)
            assert result.returncode != 0, (standard, invalid, result.stdout)


if __name__ == '__main__':
    main()
