# SPDX-License-Identifier: Apache-2.0
"""C++20 prospective destructor selection, triviality and actual cleanup."""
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
        src = d/'prospective.cpp'
        src.write_text("""
extern "C" int observed;
template<bool B> struct D {
    ~D() = default;
    ~D() requires B { ++observed; }
};
template<bool B> struct Reverse {
    ~Reverse() requires B { observed += 2; }
    ~Reverse() = default;
};
template<class T> concept Base = sizeof(T)>0;
template<class T> concept Stronger = Base<T> && (sizeof(T)==4);
template<class T> struct Ranked {
    ~Ranked() requires Base<T> { observed += 4; }
    ~Ranked() requires Stronger<T> = default;
};
static_assert(__is_trivially_destructible(D<false>));
static_assert(!__is_trivially_destructible(D<true>));
static_assert(__is_destructible(D<false>) && __is_destructible(D<true>));
static_assert(__is_trivially_destructible(Reverse<false>));
static_assert(!__is_trivially_destructible(Reverse<true>));
static_assert(__is_trivially_destructible(Ranked<int>));
static_assert(!__is_trivially_destructible(Ranked<long>));
extern "C" void exercise() {
    D<false> a; D<true> b;
    Reverse<false> c; Reverse<true> d;
    Ranked<int> e; Ranked<long> f;
}
""", encoding='ascii')
        obj = d/'prospective.o'
        result = subprocess.run(profile + ['-c', str(src), '-o', str(obj)], text=True,
                                capture_output=True, timeout=120)
        assert result.returncode == 0, result.stderr + result.stdout
        harness = d/'host.cpp'
        harness.write_text('extern "C" void exercise();\nextern "C" { int observed=0; }\n'
                           'int main(){exercise(); if(observed!=7)return 1; exercise();return observed==14?0:2;}\n',
                           encoding='ascii')
        exe = d/'prospective'
        subprocess.run([str(args.elf_host_linker.resolve()), str(harness), str(obj), '-o', str(exe)],
                       check=True, timeout=60)
        subprocess.run([str(exe)], check=True, timeout=20)
        negatives = {
            'no_viable': ("""
template<bool B> struct D { ~D() requires B {} };
static_assert(sizeof(D<false>)>0);
""", 'no viable prospective destructor'),
            'ambiguous': ("""
template<class T> concept One = sizeof(T)>0;
template<class T> concept Two = sizeof(T)>0;
template<class T> struct D { ~D() requires One<T> {} ~D() requires Two<T> {} };
static_assert(sizeof(D<int>)>0);
""", 'ambiguous prospective destructors'),
            'deleted_winner': ("""
template<bool B> struct D { ~D()=default; ~D() requires B = delete; };
static_assert(__is_destructible(D<false>));
static_assert(!__is_destructible(D<true>));
void invalid() { D<true> d; }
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
