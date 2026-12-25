# SPDX-License-Identifier: Apache-2.0
"""Reference explicit-object member calls and ordinary function pointer ABI."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', required=True, type=Path)
    parser.add_argument('--elf-host-linker', required=True, type=Path)
    args = parser.parse_args()
    profile = [str(args.compiler.resolve()), '--backend=native', '-std=c++23']
    with TemporaryDirectory() as tmp:
        d = Path(tmp)
        source = d / 'concrete.cpp'
        source.write_text("""
struct S {
    int value;
    constexpr int read(this const S& self, int n) { return self.value + n; }
    constexpr int read(this S& self, int n) { return self.value + n + 10; }
    constexpr int read(this S&& self, int n) { return self.value + n + 20; }
    constexpr void write(this S& self, int n) { self.value = n; }
};
constexpr int check() {
    S s{3}; const S c{4}; s.write(5);
    int (*p)(const S&, int) = &S::read;
    return s.read(1) + c.read(2) + S{7}.read(3) + p(c, 3);
}
static_assert(check() == 59);
extern "C" int concrete(int x) {
    S s{x}; const S c{x+1}; s.write(x+2);
    int (*p)(const S&, int) = &S::read;
    return s.read(1) + c.read(2) + S{x+3}.read(3) + p(c, 3);
}
""", encoding='ascii')
        obj = d / 'concrete.o'
        proc = subprocess.run(profile + ['--compile-device=cpu', '--target=linux', '-c',
                                         str(source), '-o', str(obj)], text=True, capture_output=True)
        assert proc.returncode == 0, proc.stderr + proc.stdout
        harness = d / 'harness.cpp'
        harness.write_text('extern "C" int concrete(int);\n'
                           'int main(){return concrete(5)==66?0:1;}\n', encoding='ascii')
        executable = d / 'concrete'
        subprocess.run([str(args.elf_host_linker.resolve()), str(harness), str(obj),
                        '-o', str(executable)], check=True, timeout=60)
        subprocess.run([str(executable)], check=True, timeout=20)
        for name, invalid in {
            'non_member': 'int f(this int);',
            'wrong_object': 'struct S { int f(this int&); };',
            'template_written_argument_unimplemented': 'struct S { template<class T> int f(this T&& self,int n); };',
            'lambda_unimplemented': 'auto f = [](this auto&& self){ return 1; };',
            'static_member': 'struct S { static void f(this S&); };',
            'virtual_member': 'struct S { virtual void f(this S&); };',
            'cv_qualifier': 'struct S { void f(this S&) const; };',
            'ref_qualifier': 'struct S { void f(this S&) &; };',
            'constructor': 'struct S { S(this S&); };',
            'implicit_member_name': 'struct S { int n; int f(this S& self) { return n; } };',
            'implicit_this': 'struct S { int n; int f(this S& self) { return this->n; } };',
            'pointer_to_member': 'struct S { int f(this S&); }; int (S::*p)() = &S::f;',
        }.items():
            file = d / (name + '.cpp')
            file.write_text(invalid, encoding='ascii')
            result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(file)],
                                    text=True, capture_output=True)
            assert result.returncode != 0, (name, result.stdout)


if __name__ == '__main__':
    main()
