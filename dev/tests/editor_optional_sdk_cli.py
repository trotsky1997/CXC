# SPDX-License-Identifier: Apache-2.0
"""Acceptance test for native CXC editor facts from actual SDK <optional>."""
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
    parser.add_argument('--include', action='append', default=[], type=Path,
                        help='Additional actual SDK include directory (repeatable)')
    parser.add_argument('--posix-2008', action='store_true',
                        help='Explicit Linux SDK POSIX 2008 feature profile (not default native behavior)')
    args = parser.parse_args()
    if not (args.cxx_include / 'optional').is_file():
        parser.error('--cxx-include must contain the actual SDK <optional>')
    if not (args.target_include / 'bits/c++config.h').is_file():
        parser.error('--target-include must contain the SDK bits/c++config.h')

    source = """#include <optional>
namespace foreign { template<class T> struct optional { T value() const; }; }
int empty() { return std::optional<int>{}.value(); }
int null_value() { return std::optional<int>{std::nullopt}.value(); }
int engaged() { return std::optional<int>{42}.value(); }
int other() { return foreign::optional<int>{}.value(); }
"""
    with TemporaryDirectory() as tmp:
        path = Path(tmp) / 'optional-sdk.cpp'
        path.write_text(source, encoding='ascii')
        command = [str(args.compiler.resolve()), "emit", "editor-facts", '--backend=native', '--compile-device=cpu',
                   '-std=c++29',
                   *(['-D_POSIX_C_SOURCE=200809L'] if args.posix_2008 else []),
                   '-I' + str(args.cxx_include.resolve()),
                   '-I' + str(args.target_include.resolve()),
                   *('-I' + str(include.resolve()) for include in args.include),
                    str(path)]
        run = subprocess.run(command, text=True, stdout=subprocess.PIPE)
        if run.returncode:
            raise SystemExit(run.returncode)
        report = json.loads(run.stdout)
        assert report['format'] == 'cxc.editor-facts.v1'
        proven = []
        for entry in report['observations']:
            fact = entry.get('optionalValueAccess', {})
            if fact.get('state') != 'disengaged-temporary':
                continue
            member = fact['member']
            assert member['extent'] == 'byte-range', member
            where = member['range']
            proven.append((where['beginByte'], where['endByte']))
        starts = [source.index('.value()', source.index('int ' + fn + '()')) + 1
                  for fn in ('empty', 'null_value')]
        assert sorted(proven) == [(s, s + len('value')) for s in starts], proven


if __name__ == '__main__':
    main()
