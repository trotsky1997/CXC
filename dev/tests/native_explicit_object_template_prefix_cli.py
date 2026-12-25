# SPDX-License-Identifier: Apache-2.0
"""Deduced explicit object prefix ++: same-class value/reference receiver."""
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
        source = d / 'prefix.cpp'
        source.write_text("""
struct Value {
    int n;
    template<class T> constexpr int operator++(this T self) { return ++self.n; }
};
struct Ref {
    int n;
    template<class T> constexpr int operator++(this T&& self) { return ++self.n; }
};
constexpr bool check() {
    Value v{2};
    Ref r{3};
    return ++v == 3 && v.n == 2 && ++r == 4 && r.n == 4 && ++Ref{5} == 6;
}
static_assert(check());
struct Tracked {
    int n;
    int* copies;
    int* deaths;
    Tracked(int x, int* c, int* d): n(x), copies(c), deaths(d) {}
    Tracked(const Tracked& src): n(src.n), copies(src.copies), deaths(src.deaths) { ++*copies; }
    ~Tracked() { ++*deaths; }
    template<class T> int operator++(this T self) { return ++self.n; }
};
extern "C" int prefix_test(int x) {
    int copies=0, deaths=0;
    Tracked v(x,&copies,&deaths);
    Ref r{x};
    int a=++v;
    int b=++r;
    int c=++Ref{x+1};
    return a==x+1 && v.n==x && copies==1 && deaths==1 &&
           b==x+1 && r.n==x+1 && c==x+2 ? 0:1;
}
""", encoding='ascii')
        obj = d / 'prefix.o'
        result = subprocess.run(profile + ['--target=linux', '-c', str(source), '-o', str(obj)],
                                text=True, capture_output=True)
        assert result.returncode == 0, result.stderr + result.stdout
        harness = d / 'harness.cpp'
        harness.write_text('extern "C" int prefix_test(int);\nint main(){return prefix_test(7);}\n', encoding='ascii')
        executable = d / 'prefix'
        subprocess.run([str(args.elf_host_linker.resolve()), str(harness), str(obj), '-o', str(executable)],
                       check=True, timeout=60)
        subprocess.run([str(executable)], check=True, timeout=20)
        for invalid in (
            'struct S { template<class T> int get(this T&& self,int n); };',
            'struct S { template<class T> int operator++(this T self,long); };',
            'struct S { template<class T> static int operator++(this T self); };',
            'struct S { template<class T> int operator++(this int self); };',
        ):
            source.write_text(invalid, encoding='ascii')
            result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(source)],
                                    text=True, capture_output=True)
            assert result.returncode != 0, (invalid, result.stdout)


if __name__ == '__main__':
    main()
