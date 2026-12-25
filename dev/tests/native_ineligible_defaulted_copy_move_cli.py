# SPDX-License-Identifier: Apache-2.0
"""C++20 noneligible defaulted copy/move member deletion."""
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
    prefix = """
template<bool B> struct CopyAssign {
    int n;
    CopyAssign& operator=(const CopyAssign&) noexcept = default;
    CopyAssign& operator=(const CopyAssign& other) requires B {n=other.n+1;return *this;}
};
template<bool B> struct MoveAssign {
    int n;
    MoveAssign& operator=(MoveAssign&&) noexcept = default;
    MoveAssign& operator=(MoveAssign&& other) requires B {n=other.n+1;return *this;}
};
template<bool B> struct Distinct {
    int n;
    Distinct& operator=(const Distinct&) noexcept = default;
    Distinct& operator=(Distinct& other) requires B {n=other.n+1;return *this;}
};
"""
    with TemporaryDirectory() as tmp:
        d = Path(tmp)
        src = d/'eligible.cpp'
        src.write_text(prefix + """
using C = CopyAssign<false>;
using M = MoveAssign<false>;
using D = Distinct<true>;
using CP = C& (C::*)(const C&) noexcept;
using MP = M& (M::*)(M&&) noexcept;
using DP = D& (D::*)(const D&) noexcept;
extern "C" int exercise_eligible() {
    CP cp=&C::operator=;
    MP mp=&M::operator=;
    DP dp=&D::operator=;
    C a; a.n=0; C b; b.n=2; (a.*cp)(b);
    M m; m.n=0; M n; n.n=4; (m.*mp)(static_cast<M&&>(n));
    D d; d.n=0; D e; e.n=6; (d.*dp)(e);
    CopyAssign<true> c1; c1.n=0; CopyAssign<true> c2; c2.n=2; c1=c2;
    MoveAssign<true> m1; m1.n=0; MoveAssign<true> m2; m2.n=4;
    using W=MoveAssign<true>;
    using WP=W& (W::*)(W&&);
    WP winner=&W::operator=;
    (m1.*winner)(static_cast<W&&>(m2));
    return a.n+m.n+d.n+c1.n+m1.n;
}
""", encoding='ascii')
        obj = d/'eligible.o'
        result = subprocess.run(profile + ['-c', str(src), '-o', str(obj)], text=True,
                                capture_output=True, timeout=120)
        assert result.returncode == 0, result.stderr + result.stdout
        host = d/'host.cpp'
        host.write_text('extern "C" int exercise_eligible();\n'
                        'int main(){return exercise_eligible()==20?0:1;}\n', encoding='ascii')
        exe = d/'eligible'
        subprocess.run([str(args.elf_host_linker.resolve()), str(host), str(obj), '-o', str(exe)],
                       check=True, timeout=60)
        subprocess.run([str(exe)], check=True, timeout=20)
        negatives = {
            'copy_address': ('using C=CopyAssign<true>; using F=C& (C::*)(const C&) noexcept; F p=&C::operator=;\n',
                             'use of a deleted function'),
            # [class.copy.assign]/7: defaulted move defined deleted is ignored
            # by overload resolution. Its throwing winner cannot match noexcept.
            'move_address': ('using M=MoveAssign<true>; using F=M& (M::*)(M&&) noexcept; F p=&M::operator=;\n',
                             'no overloaded function matches the target type'),
            # Unlike a defaulted move defined deleted, a declared-deleted
            # move remains in the overload set and is diagnosed when selected.
            'declared_deleted_move': (
                'struct E { E& operator=(E&&) noexcept = delete; E& operator=(const E&); }; '
                'using F=E& (E::*)(E&&) noexcept; F p=&E::operator=;\n',
                'use of a deleted function'),
        }
        for name, (source, diagnostic) in negatives.items():
            bad = d/(name+'.cpp')
            bad.write_text(prefix + source, encoding='ascii')
            result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)], text=True,
                                    capture_output=True, timeout=120)
            assert result.returncode != 0 and diagnostic in result.stderr, (name, result.stderr)


if __name__ == '__main__':
    main()
