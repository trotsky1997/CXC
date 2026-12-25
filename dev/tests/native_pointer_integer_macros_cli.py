# SPDX-License-Identifier: Apache-2.0
"""Target pointer-width integer macros: exact LP64 identities and roundtrip."""
import argparse
from pathlib import Path
import struct
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', required=True, type=Path)
    parser.add_argument('--elf-host-linker', required=True, type=Path)
    args = parser.parse_args()
    with TemporaryDirectory() as tmp:
        d = Path(tmp)
        source = d / 'abi.cpp'
        source.write_text("""
#if !defined(__UINTPTR_TYPE__) || !defined(__INTPTR_TYPE__)
#error "target pointer integer macros missing"
#endif
typedef __UINTPTR_TYPE__ uptr;
typedef __INTPTR_TYPE__ iptr;
static_assert(__is_same(uptr, unsigned long));
static_assert(__is_same(iptr, long));
static_assert(sizeof(uptr) == sizeof(void*) && sizeof(void*) == 8);
static_assert(sizeof(iptr) == sizeof(void*));
extern "C" uptr address_bits(const volatile void* p) { return reinterpret_cast<uptr>(p); }
extern "C" void* unsigned_roundtrip(void* p) {
    return reinterpret_cast<void*>(reinterpret_cast<uptr>(p));
}
extern "C" void* signed_roundtrip(void* p) {
    return reinterpret_cast<void*>(reinterpret_cast<iptr>(p));
}
""", encoding='ascii')
        profile = [str(args.compiler.resolve()), '--backend=native', '--compile-device=cpu', '-std=c++23']
        for target, machine in (('linux', 62), ('aarch64-linux-gnu', 183)):
            artifact = d / (target + '.o')
            result = subprocess.run(profile + ['--target=' + target, '-c', str(source), '-o', str(artifact)],
                                    text=True, capture_output=True)
            assert result.returncode == 0, result.stderr + result.stdout
            data = artifact.read_bytes()
            assert data[:6] == b'\x7fELF\x02\x01'
            assert struct.unpack_from('<H', data, 18)[0] == machine
            invalid = d / 'invalid.cpp'
            invalid.write_text('typedef __UINTPTR_TYPE__ U; static_assert(__is_same(U,unsigned long long));\n',
                               encoding='ascii')
            result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], '--target=' + target, str(invalid)],
                                    text=True, capture_output=True)
            assert result.returncode != 0 and 'static assertion' in result.stderr
        harness = d / 'harness.cpp'
        harness.write_text('extern "C" unsigned long address_bits(const volatile void*);\n'
                           'extern "C" void* unsigned_roundtrip(void*);\n'
                           'extern "C" void* signed_roundtrip(void*);\n'
                           'int main(){ int x=42; return unsigned_roundtrip(&x)==&x && '
                           'signed_roundtrip(&x)==&x && address_bits(&x)==reinterpret_cast<unsigned long>(&x)?0:1; }\n',
                           encoding='ascii')
        executable = d / 'runtime'
        subprocess.run([str(args.elf_host_linker.resolve()), str(harness), str(d / 'linux.o'),
                        '-o', str(executable)], check=True, timeout=60)
        subprocess.run([str(executable)], check=True, timeout=20)


if __name__ == '__main__':
    main()
