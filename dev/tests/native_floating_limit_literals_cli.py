# SPDX-License-Identifier: Apache-2.0
"""Native floating limits: actual typed constants and ELF symbol representations."""
import argparse
from pathlib import Path
import struct
import subprocess
from tempfile import TemporaryDirectory


def symbol_bytes(data, name):
    # ELF64 little-endian relocatable file; locate actual symbol bytes
    # through SHT_SYMTAB, linked string table and symbol's section index.
    shoff = struct.unpack_from('<Q', data, 40)[0]
    shentsize, shnum = struct.unpack_from('<HH', data, 58)
    sections = [struct.unpack_from('<IIQQQQIIQQ', data, shoff+i*shentsize)
                for i in range(shnum)]
    for section in sections:
        if section[1] != 2:
            continue
        strings = sections[section[6]]
        names = data[strings[4]:strings[4]+strings[5]]
        for at in range(section[4], section[4]+section[5], section[9]):
            st_name, _, _, shndx, value, size = struct.unpack_from('<IBBHQQ', data, at)
            if names[st_name:names.index(b'\0', st_name)] == name.encode('ascii'):
                sec = sections[shndx]
                start = sec[4] + value - sec[3]
                return data[start:start+size]
    raise AssertionError('missing object symbol ' + name)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', required=True, type=Path)
    args = parser.parse_args()
    profile = [str(args.compiler.resolve()), '--backend=native', '--compile-device=cpu', '-std=c++23']
    with TemporaryDirectory() as tmp:
        d = Path(tmp)
        src = d / 'limits.cpp'
        for target, machine, x87 in (('linux', 62, True), ('aarch64-linux-gnu', 183, False)):
            src.write_text("""
static_assert(__is_same(decltype(__FLT_MIN__), float));
static_assert(__is_same(decltype(__FLT_MAX__), float));
static_assert(__is_same(decltype(__FLT_EPSILON__), float));
static_assert(__is_same(decltype(__FLT_DENORM_MIN__), float));
static_assert(__is_same(decltype(__DBL_MIN__), double));
static_assert(__is_same(decltype(__DBL_MAX__), double));
static_assert(__is_same(decltype(__DBL_EPSILON__), double));
static_assert(__is_same(decltype(__DBL_DENORM_MIN__), double));
static_assert(__is_same(decltype(__LDBL_MIN__), long double));
static_assert(__is_same(decltype(__LDBL_MAX__), long double));
static_assert(__is_same(decltype(__LDBL_EPSILON__), long double));
static_assert(__is_same(decltype(__LDBL_DENORM_MIN__), long double));
static_assert(__builtin_fpclassify(1,2,3,4,5,__FLT_MIN__)==3);
static_assert(__builtin_fpclassify(1,2,3,4,5,__FLT_MAX__)==3);
static_assert(__builtin_fpclassify(1,2,3,4,5,__FLT_DENORM_MIN__)==4);
static_assert(__FLT_MIN__ > __FLT_DENORM_MIN__ && 1.0F + __FLT_EPSILON__ > 1.0F);
static_assert(__builtin_fpclassify(1,2,3,4,5,__DBL_MIN__)==3);
static_assert(__builtin_fpclassify(1,2,3,4,5,__DBL_MAX__)==3);
static_assert(__builtin_fpclassify(1,2,3,4,5,__DBL_DENORM_MIN__)==4);
static_assert(__DBL_MIN__ > __DBL_DENORM_MIN__ && 1.0 + __DBL_EPSILON__ > 1.0);
static_assert(__builtin_fpclassify(1,2,3,4,5,__LDBL_MIN__)==3);
static_assert(__builtin_fpclassify(1,2,3,4,5,__LDBL_MAX__)==3);
static_assert(__builtin_fpclassify(1,2,3,4,5,__LDBL_DENORM_MIN__)==4);
static_assert(__LDBL_MIN__ > __LDBL_DENORM_MIN__ && 1.0L + __LDBL_EPSILON__ > 1.0L);
extern "C" {
float f_limits[] = {__FLT_MIN__, __FLT_MAX__, __FLT_EPSILON__, __FLT_DENORM_MIN__};
double d_limits[] = {__DBL_MIN__, __DBL_MAX__, __DBL_EPSILON__, __DBL_DENORM_MIN__};
long double ld_limits[] = {__LDBL_MIN__, __LDBL_MAX__, __LDBL_EPSILON__, __LDBL_DENORM_MIN__};
}
""", encoding='ascii')
            obj = d / (target + '.o')
            result = subprocess.run(profile + ['--target=' + target, '-c', str(src), '-o', str(obj)],
                                    text=True, capture_output=True)
            assert result.returncode == 0, result.stderr + result.stdout
            data = obj.read_bytes()
            assert data[:6] == b'\x7fELF\x02\x01' and struct.unpack_from('<H', data, 18)[0] == machine
            assert symbol_bytes(data, 'f_limits') == struct.pack('<4I', 0x00800000, 0x7f7fffff, 0x34000000, 1)
            assert symbol_bytes(data, 'd_limits') == struct.pack('<4Q', 0x0010000000000000, 0x7fefffffffffffff, 0x3cb0000000000000, 1)
            ld = symbol_bytes(data, 'ld_limits')
            assert len(ld) == 64
            if x87:
                # The 10 bytes of representation, not the six padding bytes.
                expected = [(0x8000000000000000, 0x0001), (0xffffffffffffffff, 0x7ffe),
                            (0x8000000000000000, 0x3fc0), (1, 0)]
                assert [ld[i:i+10] for i in range(0,64,16)] == [struct.pack('<QH', *v) for v in expected]
            else:
                expected = [(0, 0x0001000000000000), (0xffffffffffffffff, 0x7ffeffffffffffff),
                            (0, 0x3f8f000000000000), (1, 0)]
                assert ld == b''.join(struct.pack('<QQ', *v) for v in expected)
            src.write_text('static_assert(__FLT_MIN__ == __FLT_DENORM_MIN__);\n', encoding='ascii')
            result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], '--target=' + target, str(src)],
                                    text=True, capture_output=True)
            assert result.returncode != 0 and 'static assertion' in result.stderr, result.stderr


if __name__ == '__main__':
    main()
