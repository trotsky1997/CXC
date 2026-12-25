# SPDX-License-Identifier: Apache-2.0
"""Target binary32/binary64/x87 or binary128 numeric trait predefines."""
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
        source = d / 'numeric.cpp'
        for target, machine, mantissa, digits, roundtrip in (
            ('linux', 62, 64, 18, 21), ('aarch64-linux-gnu', 183, 113, 33, 36),
        ):
            source.write_text("""
#if !defined(__FLT_MANT_DIG__) || !defined(__DBL_MANT_DIG__) || !defined(__LDBL_MANT_DIG__)
#error "floating precision macros absent"
#endif
#if __FLT_MANT_DIG__ != 24 || __DBL_MANT_DIG__ != 53 || __LDBL_MANT_DIG__ != @MANTISSA@
#error "incorrect target binary format"
#endif
static_assert(__is_same(decltype(__FLT_MANT_DIG__), int));
static_assert(__is_same(decltype(__DBL_DIG__), int));
static_assert(__is_same(decltype(__LDBL_MAX_10_EXP__), int));
static_assert(sizeof(float)==4 && sizeof(double)==8 && sizeof(long double)==16);
static_assert(__FLT_DIG__==6 && __DBL_DIG__==15 && __LDBL_DIG__==@DIGITS@);
static_assert(__FLT_MAX_10_EXP__==38 && __DBL_MAX_10_EXP__==308 && __LDBL_MAX_10_EXP__==4932);
template<class T> struct Traits {
    static const int max_digits10 = 2 + (__is_same(T,float) ? __FLT_MANT_DIG__ :
            __is_same(T,double) ? __DBL_MANT_DIG__ : __LDBL_MANT_DIG__) * 643L/2136;
};
static_assert(Traits<float>::max_digits10==9 && Traits<double>::max_digits10==17 &&
              Traits<long double>::max_digits10==@ROUNDTRIP@);
extern "C" int target_precision(){return Traits<long double>::max_digits10;}
""".replace('@MANTISSA@', str(mantissa)).replace('@DIGITS@', str(digits))
                   .replace('@ROUNDTRIP@', str(roundtrip)), encoding='ascii')
            artifact = d / (target + '.o')
            result = subprocess.run(profile + ['--target=' + target, '-c', str(source), '-o', str(artifact)],
                                    text=True, capture_output=True)
            assert result.returncode == 0, result.stderr + result.stdout
            data = artifact.read_bytes()
            assert data[:6] == b'\x7fELF\x02\x01' and struct.unpack_from('<H', data, 18)[0] == machine
            invalid = d / 'invalid.cpp'
            invalid.write_text('static_assert(__LDBL_MANT_DIG__ == %d);\n' % (113 if mantissa == 64 else 64),
                               encoding='ascii')
            result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], '--target=' + target, str(invalid)],
                                    text=True, capture_output=True)
            assert result.returncode != 0 and 'static assertion' in result.stderr


if __name__ == '__main__':
    main()
