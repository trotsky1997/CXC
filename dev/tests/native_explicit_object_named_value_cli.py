# SPDX-License-Identifier: Apache-2.0
"""Named deduced by-value receiver copy initialization and lifetime."""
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
        source = d / 'value.cpp'
        source.write_text("""
struct Plain {
    int n;
    template<class T> constexpr int alter(this T self) { static_assert(__is_same(T,Plain)); self.n += 7; return self.n; }
};
constexpr bool check() {
    Plain p{4};
    return p.alter() == 11 && p.n == 4 && Plain{8}.alter() == 15 && static_cast<const Plain&>(p).alter()==11;
}
static_assert(check());
struct Tracked {
    int n;
    int* copies;
    int* deaths;
    Tracked(int n, int* c, int* d): n(n), copies(c), deaths(d) {}
    Tracked(const Tracked& src): n(src.n), copies(src.copies), deaths(src.deaths) { ++*copies; }
    ~Tracked(){ ++*deaths; }
    template<class T> int alter(this T self) { static_assert(__is_same(T,Tracked)); self.n += 7; return self.n; }
};
extern "C" int test_value(int x) {
    int copies=0, deaths=0;
    Tracked original(x, &copies, &deaths);
    int result = original.alter();
    if (result != x+7 || original.n != x || copies != 1 || deaths != 1) return 1;
    return 0;
}
""", encoding='ascii')
        obj = d / 'value.o'
        proc = subprocess.run(profile + ['--compile-device=cpu', '--target=linux', '-c',
                                         str(source), '-o', str(obj)], text=True, capture_output=True)
        assert proc.returncode == 0, proc.stderr + proc.stdout
        harness = d / 'harness.cpp'
        harness.write_text('extern "C" int test_value(int);\n'
                           'int main(){return test_value(5);}\n', encoding='ascii')
        executable = d / 'value'
        subprocess.run([str(args.elf_host_linker.resolve()), str(harness), str(obj),
                        '-o', str(executable)], check=True, timeout=60)
        subprocess.run([str(executable)], check=True, timeout=20)
        for name, invalid in {
            'arrow': 'struct S { template<class T> int f(this T self); }; int g(S* s){return s->f();}',
            'implicit': 'struct S { template<class T> int f(this T self); int g(){return f();} };',
            'deleted_copy': 'struct S { S(); S(const S&)=delete; template<class T> int f(this T self); }; int g(S& s){return s.f();}',
        }.items():
            file = d / (name + '.cpp')
            file.write_text(invalid, encoding='ascii')
            result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(file)],
                                    text=True, capture_output=True)
            assert result.returncode != 0, (name, result.stdout)


    print('NATIVE_EXPLICIT_OBJECT_NAMED_VALUE_PASS')

if __name__ == '__main__':
    main()
