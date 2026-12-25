# SPDX-License-Identifier: Apache-2.0
"""Native target signed fundamental maxima and promoted macro types."""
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
        src = d / 'limits.cpp'
        for target, machine in (('linux', 62), ('aarch64-linux-gnu', 183)):
            src.write_text("""
#if !defined(__SCHAR_MAX__) || !defined(__SHRT_MAX__) || !defined(__INT_MAX__) || !defined(__LONG_MAX__) || !defined(__LONG_LONG_MAX__)
#error "target fundamental maxima missing"
#endif
#if __SCHAR_MAX__ != 127 || __SHRT_MAX__ != 32767 || __INT_MAX__ != 2147483647 || __LONG_MAX__ != 9223372036854775807L || __LONG_LONG_MAX__ != 9223372036854775807LL
#error "target fundamental maxima incorrect"
#endif
static_assert(__is_same(decltype(__SCHAR_MAX__), int));
static_assert(__is_same(decltype(__SHRT_MAX__), int));
static_assert(__is_same(decltype(__INT_MAX__), int));
static_assert(__is_same(decltype(__LONG_MAX__), long));
static_assert(__is_same(decltype(__LONG_LONG_MAX__), long long));
static_assert(sizeof(short)==2 && sizeof(int)==4 && sizeof(long)==8 && sizeof(long long)==8);
constexpr short short_min() { return -__SHRT_MAX__ - 1; }
constexpr int int_min() { return -__INT_MAX__ - 1; }
constexpr long long_min() { return -__LONG_MAX__ - 1; }
constexpr long long llong_min() { return -__LONG_LONG_MAX__ - 1; }
static_assert(short_min() == -32768);
static_assert(int_min() == (-2147483647-1));
static_assert(long_min() == (-9223372036854775807L-1));
static_assert(llong_min() == (-9223372036854775807LL-1));
static_assert(__SHRT_MAX__ * 2U + 1 == 65535U);
static_assert(__INT_MAX__ * 2U + 1 == 4294967295U);
static_assert(__LONG_MAX__ * 2UL + 1 == 18446744073709551615UL);
static_assert(__LONG_LONG_MAX__ * 2ULL + 1 == 18446744073709551615ULL);
extern "C" short minimum_short() { return short_min(); }
""", encoding='ascii')
            obj = d / (target + '.o')
            result = subprocess.run(profile + ['--target=' + target, '-c', str(src), '-o', str(obj)],
                                    text=True, capture_output=True)
            assert result.returncode == 0, result.stderr + result.stdout
            data = obj.read_bytes()
            assert data[:6] == b'\x7fELF\x02\x01' and struct.unpack_from('<H', data, 18)[0] == machine
            src.write_text('static_assert(__is_same(decltype(__LONG_MAX__), long long));\n', encoding='ascii')
            result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], '--target=' + target, str(src)],
                                    text=True, capture_output=True)
            assert result.returncode != 0 and 'static assertion' in result.stderr, result.stderr


if __name__ == '__main__':
    main()
