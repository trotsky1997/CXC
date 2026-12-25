# SPDX-License-Identifier: Apache-2.0
"""C++20 constrained default-initialization and matching triviality queries."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', required=True, type=Path)
    parser.add_argument('--elf-host-linker', required=True, type=Path)
    args = parser.parse_args()
    profile = [str(args.compiler.resolve()), '--backend=native', '--compile-device=cpu',
               '--target=linux', '-std=c++20']
    with TemporaryDirectory() as tmp:
        d = Path(tmp)
        src = d/'default.cpp'
        src.write_text("""
extern "C" int observed;
template<bool B> struct D {
    int n;
    D()=default;
    D() requires B : n(7) {observed+=1;}
};
template<bool B> struct Reverse {
    int n;
    Reverse() requires B : n(8) {observed+=2;}
    Reverse()=default;
};
template<class T> concept Base = sizeof(T)>0;
template<class T> concept Stronger = Base<T> && sizeof(T)==4;
template<class T> struct Ranked {
    int n;
    Ranked() requires Base<T> : n(11) {observed+=4;}
    Ranked() requires Stronger<T> = default;
};
template<bool B> struct Fallback {
    int n;
    Fallback() requires B : n(13) {}
    template<class T=int> Fallback() : n(17) {}
};
static_assert(__is_trivial(D<false>));
static_assert(!__is_trivial(D<true>));
static_assert(__is_trivial(Reverse<false>));
static_assert(!__is_trivial(Reverse<true>));
static_assert(__is_trivial(Ranked<int>));
static_assert(!__is_trivial(Ranked<long>));
static_assert(__is_trivially_constructible(D<false>));
static_assert(!__is_trivially_constructible(D<true>));
extern "C" int exercise_defaults() {
    D<false> a; a.n=3; D<true> b;
    Reverse<false> c; c.n=4; Reverse<true> d;
    Ranked<int> e; e.n=5; Ranked<long> f;
    Fallback<false> g; Fallback<true> h;
    return a.n+b.n+c.n+d.n+e.n+f.n+g.n+h.n;
}
""", encoding='ascii')
        obj = d/'default.o'
        result = subprocess.run(profile + ['-c', str(src), '-o', str(obj)], text=True,
                                capture_output=True, timeout=120)
        assert result.returncode == 0, result.stderr + result.stdout
        host = d/'host.cpp'
        host.write_text('extern "C" int exercise_defaults();\nextern "C" {int observed=0;}\n'
                        'int main(){if(exercise_defaults()!=68 || observed!=7)return 1;'
                        'return exercise_defaults()==68 && observed==14?0:2;}\n', encoding='ascii')
        exe = d/'defaults'
        subprocess.run([str(args.elf_host_linker.resolve()), str(host), str(obj), '-o', str(exe)],
                       check=True, timeout=60)
        subprocess.run([str(exe)], check=True, timeout=20)
        negatives = {
            'no_viable': ("""
template<bool B> struct D { D() requires B {} };
void invalid(){D<false> d;}
""", 'no default constructor'),
            'ambiguous': ("""
template<class T> concept One = sizeof(T)>0;
template<class T> concept Two = sizeof(T)>0;
template<class T> struct D { D() requires One<T> {} D() requires Two<T> {} };
void invalid(){D<int> d;}
""", 'ambiguous default constructor'),
            'winner': ("""
template<bool B> struct D { D()=default; D() requires B = delete; };
void invalid(){D<true> d;}
""", 'deleted'),
        }
        for name, (text, diagnostic) in negatives.items():
            bad = d/(name+'.cpp')
            bad.write_text(text, encoding='ascii')
            result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)], text=True,
                                    capture_output=True, timeout=120)
            assert result.returncode != 0 and diagnostic in result.stderr, (name, result.stderr)


if __name__ == '__main__':
    main()
