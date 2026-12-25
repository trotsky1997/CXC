# SPDX-License-Identifier: Apache-2.0
"""Target byte order macros and SDK-equivalent endian enumeration."""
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
        src = d / 'endian.cpp'
        for target, machine in (('linux', 62), ('aarch64-linux-gnu', 183)):
            src.write_text("""
#if !defined(__ORDER_LITTLE_ENDIAN__) || !defined(__ORDER_BIG_ENDIAN__) || !defined(__BYTE_ORDER__)
#error "target byte order macros absent"
#endif
#if __ORDER_LITTLE_ENDIAN__ != 1234 || __ORDER_BIG_ENDIAN__ != 4321 || __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error "target byte order mismatch"
#endif
static_assert(__is_same(decltype(__ORDER_LITTLE_ENDIAN__), int));
static_assert(__is_same(decltype(__ORDER_BIG_ENDIAN__), int));
static_assert(__is_same(decltype(__BYTE_ORDER__), int));
enum class endian {
    little = __ORDER_LITTLE_ENDIAN__,
    big = __ORDER_BIG_ENDIAN__,
    native = __BYTE_ORDER__
};
static_assert(endian::native == endian::little);
static_assert(endian::native != endian::big);
extern "C" int native_order() { return static_cast<int>(endian::native); }
""", encoding='ascii')
            obj = d / (target + '.o')
            result = subprocess.run(profile + ['--target=' + target, '-c', str(src), '-o', str(obj)],
                                    text=True, capture_output=True)
            assert result.returncode == 0, result.stderr + result.stdout
            data = obj.read_bytes()
            assert data[:6] == b'\x7fELF\x02\x01' and struct.unpack_from('<H', data, 18)[0] == machine
            src.write_text('static_assert(__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__);\n', encoding='ascii')
            result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], '--target=' + target, str(src)],
                                    text=True, capture_output=True)
            assert result.returncode != 0 and 'static assertion' in result.stderr, result.stderr


if __name__ == '__main__':
    main()
