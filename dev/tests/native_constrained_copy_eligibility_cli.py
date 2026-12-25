# SPDX-License-Identifier: Apache-2.0
"""C++20 constrained special-member eligibility for trivially-copyable traits."""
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
        src = d/'eligibility.cpp'
        src.write_text("""
template<bool B> struct Copy {
    int n;
    Copy()=default;
    Copy(const Copy&)=default;
    Copy(const Copy& c) requires B : n(c.n+1) {}
};
template<bool B> struct Reverse {
    int n;
    Reverse()=default;
    Reverse(const Reverse& c) requires B : n(c.n+2) {}
    Reverse(const Reverse&)=default;
};
template<class T> concept Base = sizeof(T)>0;
template<class T> concept Stronger = Base<T> && (sizeof(T)==4);
template<class T> struct Ranked {
    int n;
    Ranked()=default;
    Ranked(const Ranked& c) requires Base<T> : n(c.n+3) {}
    Ranked(const Ranked&) requires Stronger<T> = default;
};
template<bool B> struct Distinct {
    int n;
    Distinct()=default;
    Distinct(const Distinct&)=default;
    Distinct(Distinct& c) requires B : n(c.n+4) {}
};
template<bool B> struct Deleted {
    Deleted()=default;
    Deleted(const Deleted&)=default;
    Deleted(const Deleted&) requires B = delete;
    Deleted& operator=(const Deleted&)=delete;
};
static_assert(__is_trivially_copyable(Copy<false>));
static_assert(!__is_trivially_copyable(Copy<true>));
static_assert(__is_trivially_copyable(Reverse<false>));
static_assert(!__is_trivially_copyable(Reverse<true>));
static_assert(__is_trivially_copyable(Ranked<int>));
static_assert(!__is_trivially_copyable(Ranked<long>));
static_assert(__is_trivially_copyable(Distinct<false>));
static_assert(!__is_trivially_copyable(Distinct<true>));
static_assert(__is_trivially_copyable(Deleted<false>));
static_assert(!__is_trivially_copyable(Deleted<true>));
// The trivially-copyable property considers the other copy/move kinds
// as well; test the same eligibility rule on that property, not ABI.
template<bool B> struct Move {
    int n;
    Move()=default;
    Move(Move&&)=default;
    Move(Move&& c) requires B : n(c.n+1) {}
};
template<bool B> struct CopyAssign {
    int n;
    CopyAssign& operator=(const CopyAssign&)=default;
    CopyAssign& operator=(const CopyAssign& x) requires B {n=x.n+1;return *this;}
};
template<bool B> struct MoveAssign {
    int n;
    MoveAssign& operator=(MoveAssign&&)=default;
    MoveAssign& operator=(MoveAssign&& x) requires B {n=x.n+1;return *this;}
};
static_assert(__is_trivially_copyable(Move<false>));
static_assert(!__is_trivially_copyable(Move<true>));
static_assert(__is_trivially_copyable(CopyAssign<false>));
static_assert(!__is_trivially_copyable(CopyAssign<true>));
static_assert(__is_trivially_copyable(MoveAssign<false>));
static_assert(!__is_trivially_copyable(MoveAssign<true>));
extern "C" int actual_copy(int x) {
    Copy<false> a; a.n=x; Copy<false> ac(a);
    Copy<true> b; b.n=x; Copy<true> bc(b);
    Reverse<false> c; c.n=x; Reverse<false> cc(c);
    Reverse<true> d; d.n=x; Reverse<true> dc(d);
    Ranked<int> e; e.n=x; Ranked<int> ec(e);
    Ranked<long> f; f.n=x; Ranked<long> fc(f);
    Distinct<false> g; g.n=x; Distinct<false> gc(g);
    Distinct<true> h; h.n=x; Distinct<true> hc(h);
    return ac.n+bc.n+cc.n+dc.n+ec.n+fc.n+gc.n+hc.n;
}
""", encoding='ascii')
        obj = d/'eligibility.o'
        result = subprocess.run(profile + ['-c', str(src), '-o', str(obj)], text=True,
                                capture_output=True, timeout=120)
        assert result.returncode == 0, result.stderr + result.stdout
        harness = d/'host.cpp'
        harness.write_text('extern "C" int actual_copy(int);\n'
                           'int main(){return actual_copy(3)==34 && actual_copy(-1)==2?0:1;}\n',
                           encoding='ascii')
        exe = d/'copy'
        subprocess.run([str(args.elf_host_linker.resolve()), str(harness), str(obj), '-o', str(exe)],
                       check=True, timeout=60)
        subprocess.run([str(exe)], check=True, timeout=20)
        bad = d/'deleted.cpp'
        bad.write_text("""
template<bool B> struct Deleted {
    Deleted()=default;
    Deleted(const Deleted&)=default;
    Deleted(const Deleted&) requires B = delete;
    Deleted& operator=(const Deleted&)=delete;
};
void invalid() {Deleted<true> a; Deleted<true> b(a);}
""", encoding='ascii')
        failure = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)], text=True,
                                 capture_output=True, timeout=120)
        assert failure.returncode != 0 and 'deleted' in failure.stderr, failure.stderr


if __name__ == '__main__':
    main()
