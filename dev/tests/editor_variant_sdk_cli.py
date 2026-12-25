# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++ SDK <variant> type/member facts; no execution."""
import argparse
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', required=True, type=Path)
    parser.add_argument('--cxx-include', required=True, type=Path)
    parser.add_argument('--target-include', required=True, type=Path)
    parser.add_argument('--include', action='append', default=[], type=Path)
    args = parser.parse_args()
    if not (args.cxx_include/'variant').is_file():
        parser.error('actual SDK <variant> required')
    if not (args.target_include/'bits/c++config.h').is_file():
        parser.error('actual target SDK c++config.h required')
    profile = [str(args.compiler.resolve()), "emit", "editor-facts", '--backend=native', '--compile-device=cpu',
               '--target=linux', '-std=c++29', '-D_POSIX_C_SOURCE=200809L',
               '-I'+str(args.cxx_include.resolve()), '-I'+str(args.target_include.resolve()),
               *('-I'+str(p.resolve()) for p in args.include)]
    prefix = """#include <variant>
#ifndef __cpp_lib_variant
#error "actual SDK variant feature not enabled"
#endif
using Variant = std::variant<int, long>;
"""
    with TemporaryDirectory() as tmp:
        d = Path(tmp)
        src = d/'variant.cpp'
        text = prefix + """static_assert(std::variant_size_v<Variant> == 2);
static_assert(__is_same(std::variant_alternative_t<0, Variant>, int));
static_assert(__is_same(std::variant_alternative_t<1, Variant>, long));
static_assert(__is_same(decltype(std::get<0>(std::declval<Variant&>())), int&));
static_assert(__is_same(decltype(std::get<1>(std::declval<const Variant&>())), const long&));
auto read_variant(const Variant& result) { return result.index(); }
"""
        src.write_text(text, encoding='ascii')
        result = subprocess.run(profile + [str(src)], text=True, capture_output=True, timeout=120)
        assert result.returncode == 0, result.stderr
        report = json.loads(result.stdout)
        assert report['format'] == 'cxc.editor-facts.v1'
        start = text.index('index()', text.index('auto read_variant'))
        rows = [row for row in report['observations'] if row.get('file') == str(src)
                and row.get('extent') == 'byte-range'
                and row.get('range', {}).get('beginByte') == start
                and row.get('range', {}).get('endByte') == start+5]
        assert rows, 'actual variant member identifier observation missing'
        types = {t['id']: t for t in report['types']}
        assert any(row.get('computed') in types or row.get('declared') in types for row in rows), rows
        bad = d/'variant-invalid.cpp'
        bad.write_text(prefix + 'using Bad = std::variant_alternative_t<2, Variant>;\n', encoding='ascii')
        failure = subprocess.run(profile + [str(bad)], text=True, capture_output=True, timeout=120)
        assert failure.returncode != 0 and 'static assertion failed' in failure.stderr, failure.stderr


if __name__ == '__main__':
    main()
