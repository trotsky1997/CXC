# SPDX-License-Identifier: Apache-2.0
"""Native target common floating radix and precision."""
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
        src = d / 'radix.cpp'
        for target, machine, mantissa in (('linux', 62, 64), ('aarch64-linux-gnu', 183, 113)):
            src.write_text("""
#if !defined(__FLT_RADIX__) || __FLT_RADIX__ != 2
#error "target floating radix incorrect"
#endif
static_assert(__is_same(decltype(__FLT_RADIX__), int));
static_assert(sizeof(float)==4 && sizeof(double)==8 && sizeof(long double)==16);
static_assert(__FLT_MANT_DIG__==24 && __DBL_MANT_DIG__==53 && __LDBL_MANT_DIG__==@MANTISSA@);
template<class T> struct Limits {
    static constexpr int radix = __FLT_RADIX__;
};
static_assert(Limits<float>::radix==2 && Limits<double>::radix==2 && Limits<long double>::radix==2);
// The binary spacing at 1 for the validated formats is distinct from
// their common radix. Use exact representable hexadecimal literals.
static_assert(0x1p1F == 2.0F && 0x1p1 == 2.0 && 0x1p1L == 2.0L);
extern "C" int radix() { return Limits<long double>::radix; }
""".replace('@MANTISSA@', str(mantissa)), encoding='ascii')
            obj = d / (target + '.o')
            result = subprocess.run(profile + ['--target=' + target, '-c', str(src), '-o', str(obj)],
                                    text=True, capture_output=True)
            assert result.returncode == 0, result.stderr + result.stdout
            data = obj.read_bytes()
            assert data[:6] == b'\x7fELF\x02\x01' and struct.unpack_from('<H', data, 18)[0] == machine
            src.write_text('static_assert(__FLT_RADIX__ == 10);\n', encoding='ascii')
            result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], '--target=' + target, str(src)],
                                    text=True, capture_output=True)
            assert result.returncode != 0 and 'static assertion' in result.stderr, result.stderr


if __name__ == '__main__':
    main()
