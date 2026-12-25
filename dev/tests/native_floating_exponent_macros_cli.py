# SPDX-License-Identifier: Apache-2.0
"""Native target exponent limits and long-double format discrimination."""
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
        for target, machine, mantissa, expected_format in (
            ('linux', 62, 64, 1), ('aarch64-linux-gnu', 183, 113, 3),
        ):
            src.write_text("""
#if !defined(__FLT_MIN_EXP__) || !defined(__FLT_MAX_EXP__) || !defined(__FLT_MIN_10_EXP__) || !defined(__DBL_MIN_EXP__) || !defined(__DBL_MAX_EXP__) || !defined(__DBL_MIN_10_EXP__) || !defined(__LDBL_MIN_EXP__) || !defined(__LDBL_MAX_EXP__) || !defined(__LDBL_MIN_10_EXP__)
#error "target exponent macros absent"
#endif
#if __FLT_MIN_EXP__ != -125 || __FLT_MAX_EXP__ != 128 || __DBL_MIN_EXP__ != -1021 || __DBL_MAX_EXP__ != 1024 || __LDBL_MIN_EXP__ != -16381 || __LDBL_MAX_EXP__ != 16384
#error "target binary exponent mismatch"
#endif
static_assert(__FLT_MIN_10_EXP__ == -37 && __FLT_MAX_10_EXP__ == 38);
static_assert(__DBL_MIN_10_EXP__ == -307 && __DBL_MAX_10_EXP__ == 308);
static_assert(__LDBL_MIN_10_EXP__ == -4931 && __LDBL_MAX_10_EXP__ == 4932);
static_assert(__is_same(decltype(__LDBL_MIN_EXP__), int));
static_assert(__is_same(decltype(__FLT_MAX_EXP__), int));
static_assert(sizeof(float)==4 && sizeof(double)==8 && sizeof(long double)==16);
static_assert(__LDBL_MANT_DIG__ == @MANTISSA@);
enum FpFmt { X86_80bit = 1, M68k_80bit = 2, Binary128 = 3 };
template<typename T> consteval FpFmt fp_fmt() {
#if __LDBL_MANT_DIG__ == 64
    if constexpr (__is_same(T, long double))
        return __LDBL_MIN_EXP__ == -16381 ? X86_80bit : M68k_80bit;
#endif
    return Binary128;
}
static_assert(fp_fmt<long double>() == @FORMAT@);
extern "C" int fp_format() { return fp_fmt<long double>(); }
""".replace('@MANTISSA@', str(mantissa)).replace('@FORMAT@', str(expected_format)), encoding='ascii')
            obj = d / (target + '.o')
            result = subprocess.run(profile + ['--target=' + target, '-c', str(src), '-o', str(obj)],
                                    text=True, capture_output=True)
            assert result.returncode == 0, result.stderr + result.stdout
            data = obj.read_bytes()
            assert data[:6] == b'\x7fELF\x02\x01' and struct.unpack_from('<H', data, 18)[0] == machine
            src.write_text('static_assert(__LDBL_MIN_EXP__ == -16382);\n', encoding='ascii')
            result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], '--target=' + target, str(src)],
                                    text=True, capture_output=True)
            assert result.returncode != 0 and 'static assertion' in result.stderr, result.stderr


if __name__ == '__main__':
    main()
