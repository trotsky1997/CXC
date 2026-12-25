# SPDX-License-Identifier: Apache-2.0
"""Advertise only actually implemented native C++23 temporary-binding traits."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', required=True, type=Path)
    args = parser.parse_args()
    with TemporaryDirectory() as tmp:
        source = Path(tmp) / 'traits.cpp'
        source.write_text("""
#if !__has_builtin(__reference_constructs_from_temporary) || !__has_builtin(__reference_converts_from_temporary)
#error "supported temporary reference traits not advertised"
#endif
#if __has_builtin(__builtin_cxc_absent_probe_for_test)
#error "unknown builtin advertised"
#endif
static_assert(__reference_constructs_from_temporary(const int&, int));
static_assert(!__reference_constructs_from_temporary(const int&, int&));
static_assert(!__reference_constructs_from_temporary(const int&, int&&));
static_assert(__reference_converts_from_temporary(const long&, int&));
static_assert(!__reference_converts_from_temporary(int&, int));
static_assert(!__reference_constructs_from_temporary(int, int));
static_assert(!__reference_converts_from_temporary(const int&, void));
struct S {};
static_assert(__reference_constructs_from_temporary(const S&, S));
static_assert(!__reference_converts_from_temporary(const S&, S&));
struct Exp { explicit operator int() const { return 1; } };
static_assert(__reference_constructs_from_temporary(const int&, Exp));
static_assert(!__reference_converts_from_temporary(const int&, Exp));
template<class T, class U>
constexpr bool constructs = __reference_constructs_from_temporary(T, U);
static_assert(constructs<const int&, int>);
static_assert(!constructs<const int&, int&>);
""", encoding='ascii')
        profile = [str(args.compiler.resolve()), '--backend=native', '--compile-device=cpu']
        for standard in ('c++23', 'c++29'):
            result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], '-std=' + standard, str(source)],
                                    text=True, capture_output=True)
            assert result.returncode == 0, result.stderr + result.stdout
        source.write_text("""
#if __has_builtin(__reference_constructs_from_temporary) || __has_builtin(__reference_converts_from_temporary)
#error "C++23 trait probe advertised before C++23"
#endif
int older_edition;
""", encoding='ascii')
        result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], '-std=c++20', str(source)],
                                text=True, capture_output=True)
        assert result.returncode == 0, result.stderr + result.stdout


if __name__ == '__main__':
    main()
