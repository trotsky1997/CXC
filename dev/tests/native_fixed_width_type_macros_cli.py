# SPDX-License-Identifier: Apache-2.0
"""Native Linux fixed-width type macro roles use exact target types."""
import argparse
from pathlib import Path
import struct
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', required=True, type=Path)
    args = parser.parse_args()
    profile = [str(args.compiler.resolve()), '--backend=native', '--compile-device=cpu', '-std=c++23']
    with TemporaryDirectory() as tmp:
        d = Path(tmp)
        source = d / 'fixed.cpp'
        source.write_text("""
#if !defined(__INT16_TYPE__) || !defined(__UINT16_TYPE__) || !defined(__INT32_TYPE__) || !defined(__UINT32_TYPE__) || !defined(__INT64_TYPE__) || !defined(__UINT64_TYPE__)
#error "fixed-width target type roles missing"
#endif
using I16=__INT16_TYPE__; using U16=__UINT16_TYPE__;
using I32=__INT32_TYPE__; using U32=__UINT32_TYPE__;
using I64=__INT64_TYPE__; using U64=__UINT64_TYPE__;
static_assert(__is_same(I16,short) && __is_same(U16,unsigned short));
static_assert(__is_same(I32,int) && __is_same(U32,unsigned int));
static_assert(__is_same(I64,long) && __is_same(U64,unsigned long));
static_assert(sizeof(I16)==2 && sizeof(U16)==2 && sizeof(I32)==4 && sizeof(U32)==4);
static_assert(sizeof(I64)==8 && sizeof(U64)==8);
static_assert(__is_same(decltype(I16{1}),short) && __is_same(decltype(U16{1}),unsigned short));
static_assert(__is_same(decltype(I32{1}),int) && __is_same(decltype(U32{1}),unsigned int));
static_assert(__is_same(decltype(I64{1}),long) && __is_same(decltype(U64{1}),unsigned long));
static_assert(I16{-1}<0 && U16{65535}>0);
static_assert(I32{-1}<0 && U32{4294967295U}>0);
static_assert(I64{-1}<0 && U64{18446744073709551615UL}>0);
extern "C" I64 role_probe(U16 x,U32 y){return static_cast<I64>(x)+static_cast<I64>(y);}
""", encoding='ascii')
        for target, machine in (('linux', 62), ('aarch64-linux-gnu', 183)):
            artifact = d / (target + '.o')
            result = subprocess.run(profile + ['--target=' + target, '-c', str(source), '-o', str(artifact)],
                                    text=True, capture_output=True)
            assert result.returncode == 0, result.stderr + result.stdout
            data = artifact.read_bytes()
            assert data[:6] == b'\x7fELF\x02\x01' and struct.unpack_from('<H', data, 18)[0] == machine
            invalid = d / 'invalid.cpp'
            invalid.write_text('using I=__INT64_TYPE__; static_assert(__is_same(I,long long));\n', encoding='ascii')
            result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], '--target=' + target, str(invalid)],
                                    text=True, capture_output=True)
            assert result.returncode != 0 and 'static assertion' in result.stderr


if __name__ == '__main__':
    main()
