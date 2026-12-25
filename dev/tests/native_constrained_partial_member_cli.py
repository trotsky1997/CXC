# SPDX-License-Identifier: Apache-2.0
"""Out-of-class constrained members of partial class specializations."""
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
               '--target=linux', '-std=c++23']
    with TemporaryDirectory() as tmp:
        d = Path(tmp)
        src = d / 'members.cpp'
        src.write_text("""
template<class T> struct C;
template<class T> struct C<T&> {
    T v;
    template<class U> requires (sizeof(U)<=sizeof(T))
    constexpr T value_or(U u) const;
};
template<class X> template<class Y> requires (sizeof(Y)<=sizeof(X))
constexpr X C<X&>::value_or(Y u) const { return v+u; }
static_assert(C<int&>{2}.value_or(short(5))==7);
template<class T> struct D;
template<class T> requires (sizeof(T)==4) struct D<T&> {
    T v;
    template<class U> requires (sizeof(U)<=sizeof(T))
    constexpr T read(U u) const;
};
template<class X> requires (sizeof(X)==4)
template<class Y> requires (sizeof(Y)<=sizeof(X))
constexpr X D<X&>::read(Y u) const { return v-u; }
static_assert(D<int&>{10}.read(short(4))==6);
extern "C" int actual_members(int n) {
    return C<int&>{n}.value_or(short(5)) + D<int&>{n}.read(short(4));
}
""", encoding='ascii')
        obj = d / 'members.o'
        result = subprocess.run(profile + ['-c', str(src), '-o', str(obj)], text=True, capture_output=True)
        assert result.returncode == 0, result.stderr + result.stdout
        harness = d / 'harness.cpp'
        harness.write_text('extern "C" int actual_members(int);\nint main(){return actual_members(8)==17?0:1;}\n',
                           encoding='ascii')
        exe = d / 'members'
        subprocess.run([str(args.elf_host_linker.resolve()), str(harness), str(obj), '-o', str(exe)],
                       check=True, timeout=60)
        subprocess.run([str(exe)], check=True, timeout=20)
        cases = {
            'wrong_outer': """
template<class T> struct D;
template<class T> requires (sizeof(T)==4) struct D<T&> {
    template<class U> requires true constexpr int read(U) const;
};
template<class T> requires (sizeof(T)==8)
template<class U> requires true constexpr int D<T&>::read(U) const {return 1;}
""",
            'wrong_inner': """
template<class T> struct C;
template<class T> struct C<T&> {
    template<class U> requires (sizeof(U)<=sizeof(T)) constexpr int read(U) const;
};
template<class T> template<class U> requires (sizeof(U)>sizeof(T))
constexpr int C<T&>::read(U) const {return 1;}
""",
            'unsatisfied_member': """
template<class T> struct C;
template<class T> struct C<T&> {
    template<class U> requires (sizeof(U)<=sizeof(T)) constexpr int read(U) const;
};
template<class T> template<class U> requires (sizeof(U)<=sizeof(T))
constexpr int C<T&>::read(U) const {return 1;}
static_assert(C<int&>{}.read(1LL)==1);
""",
        }
        for name, source in cases.items():
            bad = d / (name + '.cpp')
            bad.write_text(source, encoding='ascii')
            result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)], text=True,
                                    capture_output=True)
            assert result.returncode != 0, (name, result.stdout)


if __name__ == '__main__':
    main()
