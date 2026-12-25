# SPDX-License-Identifier: Apache-2.0
"""Verify target size/ptrdiff type macro contracts on native Linux LP64."""
import argparse
from pathlib import Path
import struct
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', required=True, type=Path)
    args = parser.parse_args()
    with TemporaryDirectory() as tmp:
        d = Path(tmp)
        source = d / 'abi.cpp'
        source.write_text("""
#if !defined(__SIZE_TYPE__) || !defined(__PTRDIFF_TYPE__)
#error "target ABI typedef macros are missing"
#endif
typedef __SIZE_TYPE__ sdk_size_t;
typedef __PTRDIFF_TYPE__ sdk_ptrdiff_t;
static_assert(__is_same(sdk_size_t, unsigned long));
static_assert(__is_same(sdk_ptrdiff_t, long));
static_assert(__is_same(sdk_size_t, decltype(sizeof(0))));
static_assert(__is_same(sdk_ptrdiff_t, decltype((int*)0 - (int*)0)));
static_assert(sizeof(sdk_size_t) == sizeof(void*) && sizeof(void*) == 8);
static_assert(sizeof(sdk_ptrdiff_t) == sizeof(void*));
extern "C" sdk_size_t abi_probe(sdk_ptrdiff_t x) { return static_cast<sdk_size_t>(x); }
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
            # Negative type assertion: LP64 width equality alone must not
            # permit an unsigned long long substitute for the size type.
            invalid = d / 'invalid.cpp'
            invalid.write_text('typedef __SIZE_TYPE__ S; static_assert(__is_same(S,unsigned long long));\n',
                               encoding='ascii')
            result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], '--target=' + target, str(invalid)],
                                    text=True, capture_output=True)
            assert result.returncode != 0 and 'static assertion' in result.stderr


if __name__ == '__main__':
    main()
