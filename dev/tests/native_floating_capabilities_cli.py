# SPDX-License-Identifier: Apache-2.0
"""Native floating capabilities with actual constant-value classification."""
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
        src = d / 'caps.cpp'
        for target, machine, min_subnormal_exp in (('linux', 62, 16445), ('aarch64-linux-gnu', 183, 16494)):
            src.write_text("""
#if __FLT_HAS_INFINITY__ != 1 || __DBL_HAS_INFINITY__ != 1 || __LDBL_HAS_INFINITY__ != 1
#error "floating infinity flags missing or wrong"
#endif
#if __FLT_HAS_QUIET_NAN__ != 1 || __DBL_HAS_QUIET_NAN__ != 1 || __LDBL_HAS_QUIET_NAN__ != 1
#error "floating quiet NaN flags missing or wrong"
#endif
#if __FLT_HAS_DENORM__ != 1 || __DBL_HAS_DENORM__ != 1 || __LDBL_HAS_DENORM__ != 1
#error "floating subnormal flags missing or wrong"
#endif
static_assert(__is_same(decltype(__FLT_HAS_INFINITY__), int));
static_assert(__is_same(decltype(__DBL_HAS_QUIET_NAN__), int));
static_assert(__is_same(decltype(__LDBL_HAS_DENORM__), int));
// Directly exercise actual compiler builtins rather than trusting macro values.
static_assert(__builtin_isinf(__builtin_huge_valf()));
static_assert(__builtin_isinf(__builtin_huge_val()));
static_assert(__builtin_isinf(__builtin_huge_vall()));
static_assert(__builtin_isnan(__builtin_nanf("")));
static_assert(__builtin_isnan(__builtin_nan("")));
static_assert(__builtin_isnan(__builtin_nanl("")));
static_assert(__builtin_fpclassify(1,2,3,4,5,0x1p-149F)==4);
static_assert(__builtin_fpclassify(1,2,3,4,5,0x1p-1074)==4);
static_assert(__builtin_fpclassify(1,2,3,4,5,0x1p-@EXP@L)==4);
// Discriminate real subnormal classifications from zero/normal and
// exercise the same classifier on ordinary finite values.
static_assert(__builtin_fpclassify(1,2,3,4,5,0.0F)==5);
static_assert(__builtin_fpclassify(1,2,3,4,5,1.0)==3);
static_assert(__builtin_fpclassify(1,2,3,4,5,1.0L)==3);
extern "C" int capabilities() {
    return __FLT_HAS_INFINITY__ + __DBL_HAS_QUIET_NAN__ + __LDBL_HAS_DENORM__;
}
""".replace('@EXP@', str(min_subnormal_exp)), encoding='ascii')
            obj = d / (target + '.o')
            result = subprocess.run(profile + ['--target=' + target, '-c', str(src), '-o', str(obj)],
                                    text=True, capture_output=True)
            assert result.returncode == 0, result.stderr + result.stdout
            data = obj.read_bytes()
            assert data[:6] == b'\x7fELF\x02\x01' and struct.unpack_from('<H', data, 18)[0] == machine
            src.write_text('static_assert(__LDBL_HAS_DENORM__ == 0);\n', encoding='ascii')
            result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], '--target=' + target, str(src)],
                                    text=True, capture_output=True)
            assert result.returncode != 0 and 'static assertion' in result.stderr, result.stderr


if __name__ == '__main__':
    main()
