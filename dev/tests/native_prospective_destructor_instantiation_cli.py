# SPDX-License-Identifier: Apache-2.0
"""P0848R3 explicit prospective destructor instantiation selection."""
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
        named = d/'named.cpp'
        named.write_text("""
extern "C" void wrong();
extern "C" void strong();
extern "C" void weak();
template<bool B> struct D {
    ~D() { weak(); }
    ~D() requires B { strong(); }
};
template<bool B> struct R {
    ~R() requires B { wrong(); }
    ~R() { weak(); }
};
template<bool B> struct S {
    ~S() { wrong(); }
    ~S() requires B { strong(); }
};
template<bool B> struct T {
    ~T() requires B { strong(); }
    ~T() { wrong(); }
};
template D<true>::~D();
template T<true>::~T();
template R<false>::~R();
template S<true>::~S();
""", encoding='ascii')
        ir = d/'named.lowir'
        result = subprocess.run([profile[0], "emit", "lowir", *profile[1:], str(named), '-o', str(ir)],
                                capture_output=True, text=True, timeout=120)
        assert result.returncode == 0, result.stderr
        content = ir.read_text()
        assert content.count('call void @strong()') == 3, content
        assert content.count('call void @weak()') == 1, content
        assert 'call void @wrong()' not in content, content
        source = d/'class.cpp'
        source.write_text("""
extern "C" int observed;
template<bool B> struct D {
    ~D() { static_assert(!B); observed+=1; }
    ~D() requires B { observed+=2; }
};
template<bool B> struct R {
    ~R() requires B { static_assert(B); observed+=4; }
    ~R() { observed+=8; }
};
template struct D<true>;
template struct R<false>;
extern "C" void exercise() { D<true> d; R<false> r; }
""", encoding='ascii')
        obj = d/'class.o'
        result = subprocess.run(profile + ['-c', str(source), '-o', str(obj)],
                                capture_output=True, text=True, timeout=120)
        assert result.returncode == 0, result.stderr
        host = d/'host.cpp'
        host.write_text('extern "C" void exercise();\nextern "C" { int observed=0; }\n'
                        'int main(){exercise(); return observed==10?0:1;}\n', encoding='ascii')
        exe = d/'class'
        subprocess.run([str(args.elf_host_linker.resolve()), str(host), str(obj), '-o', str(exe)],
                       check=True, timeout=60)
        subprocess.run([str(exe)], check=True, timeout=20)
        bad = d/'bad.cpp'
        bad.write_text("""
template<bool B> struct D { ~D() { static_assert(B); } ~D() requires B {} };
template struct D<false>;
""", encoding='ascii')
        result = subprocess.run([profile[0], "emit", "lowir", *profile[1:], str(bad), '-o', str(d/'bad.lowir')],
                                capture_output=True, text=True, timeout=120)
        assert result.returncode != 0 and 'static assertion failed' in result.stderr, result.stderr


if __name__ == '__main__':
    main()
