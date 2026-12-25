# SPDX-License-Identifier: Apache-2.0
"""Target signed-char limit/width roles for native Linux x64 and AArch64."""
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
        source = d / 'limits.cpp'
        source.write_text("""
#if !defined(__SCHAR_MAX__) || !defined(__SCHAR_WIDTH__) || !defined(__CHAR_BIT__)
#error "signed char target limits missing"
#endif
#if __SCHAR_MAX__ != 127 || __SCHAR_WIDTH__ != 8 || __CHAR_BIT__ != 8
#error "incorrect target signed-char width or range"
#endif
static_assert(__is_same(decltype(__SCHAR_MAX__), int));
static_assert(sizeof(signed char)*__CHAR_BIT__ == __SCHAR_WIDTH__);
static_assert(__SCHAR_MAX__ == (1 << (__SCHAR_WIDTH__-1))-1);
enum class Order:signed char { equivalent=0, unordered=-__SCHAR_MAX__-1 };
static_assert(static_cast<int>(Order::unordered) == -128);
static_assert(static_cast<int>(static_cast<signed char>(__SCHAR_MAX__)) == __SCHAR_MAX__);
extern "C" int signed_char_min(){ return static_cast<int>(Order::unordered); }
""", encoding='ascii')
        for target, machine in (('linux', 62), ('aarch64-linux-gnu', 183)):
            artifact = d / (target + '.o')
            result = subprocess.run(profile + ['--target=' + target, '-c', str(source), '-o', str(artifact)],
                                    text=True, capture_output=True)
            assert result.returncode == 0, result.stderr + result.stdout
            data = artifact.read_bytes()
            assert data[:6] == b'\x7fELF\x02\x01' and struct.unpack_from('<H', data, 18)[0] == machine
            invalid = d / 'invalid.cpp'
            invalid.write_text('static_assert(__SCHAR_MAX__==255);\n', encoding='ascii')
            result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], '--target=' + target, str(invalid)],
                                    text=True, capture_output=True)
            assert result.returncode != 0 and 'static assertion' in result.stderr


if __name__ == '__main__':
    main()
