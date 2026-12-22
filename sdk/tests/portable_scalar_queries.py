#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Focused complete-AST scalar queries; rejected controls are never run."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import time


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--cxc', type=Path, required=True)
    ap.add_argument('--work', type=Path, required=True)
    ap.add_argument('--json', type=Path, required=True)
    ap.add_argument('--baseline-cxc', type=Path)
    ap.add_argument('--owned-text', type=Path, help='optional unchanged complete owned Text header and actual factories')
    args = ap.parse_args()
    args.work.mkdir(parents=True)
    root = args.work.resolve()
    cxc = args.cxc.resolve(strict=True)
    flags = ['-std=c++29', '-fmodules', '-freflection', '-fcontracts',
             '-fcontract-evaluation-semantic=enforce', '-fpattern-matching', '--portable']
    records, pins = [], {}
    crash = re.compile(r'internal compiler error|segmentation fault|access violation|'
                       r'please submit a full bug report|stack dump', re.I)

    def call(label, compiler, argv, reject=False, runtime=False, allowed_codes=("CX3003",)):
        sdk = compiler.parent.parent
        front = list((sdk / 'libexec/gcc').glob('*/*/cc1plus' + ('.exe' if os.name == 'nt' else '')))
        assert len(front) == 1
        for p in [compiler, front[0], sdk / 'share/cxc/sdk.json']:
            pins[str(p)] = digest(p)
        env = {k: v for k, v in os.environ.items() if not k.startswith('CX_') and k not in
               ('CPATH', 'CPLUS_INCLUDE_PATH', 'C_INCLUDE_PATH', 'LIBRARY_PATH',
                'COMPILER_PATH', 'GCC_EXEC_PREFIX', 'LD_PRELOAD')}
        env.update(PATH=str(sdk / 'bin') + os.pathsep + env.get('PATH', ''),
                   SOURCE_DATE_EPOCH='1797120000', TZ='UTC', LC_ALL='C', LANG='C', NO_COLOR='1')
        if os.name == 'posix':
            env['LD_LIBRARY_PATH'] = str(sdk / 'lib64')
        start = time.monotonic()
        p = subprocess.run(list(map(str, argv)), cwd=root, env=env, capture_output=True,
                           text=True, errors='replace', timeout=120)
        output = p.stdout + p.stderr
        ok = (p.returncode == 1 if reject else p.returncode == 0) and not crash.search(output)
        if reject:
            ok = ok and any('[' + code + ']' in output for code in allowed_codes)
        row = dict(label=label, argv=list(map(str, argv)), cwd=str(root), exitCode=p.returncode,
                   stdout=p.stdout, stderr=p.stderr, expectedRejection=reject, runtime=runtime,
                   passed=bool(ok), expectedSafetyCodes=list(allowed_codes) if reject else [], seconds=time.monotonic() - start)
        records.append(row)
        return row

    # No project fixture grants itself system trust. Genuine system-origin
    # support is exercised by SDK <cstddef>; custom definitions use ordinary
    # per-case project headers, including invalid-effect controls.
    common = '#pragma once\nnamespace vendor {\nenum class Small:unsigned char{zero=0};\nenum Loose{low,high};\n'
    header_rows = {}
    definitions = {
        'fixed_enum_query': 'inline unsigned widen(Small v)noexcept{return static_cast<unsigned>(v);}',
        'no_body': 'unsigned absent(Small);',
        'global_write_same_name': 'extern unsigned state;inline unsigned to_integer(Small v){state=static_cast<unsigned>(v);return state;}',
        'const_global_read': 'extern const unsigned state;inline unsigned read_const(Small){return state;}',
        'volatile_read': 'inline unsigned read_volatile(volatile unsigned v){return v;}',
        'pointer': 'inline unsigned pointer(const unsigned* p){return p?7u:0u;}',
        'reference': 'inline unsigned reference(const unsigned& v){return v;}',
        'constexpr_arithmetic': 'constexpr int arithmetic(int x){return x+1;}',
        'narrow_fixed_enum': 'inline signed char narrow(Small v){return static_cast<signed char>(v);}',
        'unfixed_enum': 'inline int unfixed(Loose v){return static_cast<int>(v);}',
        'contract_side_effect': 'bool predicate();inline unsigned contracted(Small v)pre(predicate()){return static_cast<unsigned>(v);}',
    }
    programs = {
        'standard_byte_query': ('''#include <array>
            #include <span>
            constexpr unsigned bits(std::span<const std::byte> input){const auto n=input.size();unsigned b=0;
                for(std::size_t i=0;i<n;++i){const auto value=std::to_integer<unsigned char>(input[i]);b|=value;}return b;}
            int main(){const std::array<std::byte,3> b{std::byte{97},std::byte{98},std::byte{99}};
                return bits(b)==99?0:1;}''', False),
        'fixed_enum_query': ('''char f(std::string_view s,std::size_t i,vendor::Small v){
            const auto n=s.size();if(i<n&&vendor::widen(v)==7u)return s[i];return 0;}
            int main(){return f("abc",1,static_cast<vendor::Small>(7))=='b'?0:1;}''', False),
    }
    # A first non-constexpr template use can reach this checkpoint before
    # its specialization body has been recorded. Such a call remains opaque;
    # this is an explicit capability limit, not permission to trust a name.
    programs['unrecorded_specialization'] = ('''#include <span>
        unsigned bits(std::span<const std::byte> input){const auto n=input.size();unsigned b=0;
            for(std::size_t i=0;i<n;++i)b|=std::to_integer<unsigned char>(input[i]);return b;}
        ''', True)
    calls = {
        'no_body': 'vendor::absent(v)',
        'global_write_same_name': 'vendor::to_integer(v)',
        'volatile_read': 'vendor::read_volatile(local)',
        'pointer': 'vendor::pointer(&local)',
        'reference': 'vendor::reference(local)',
        'constexpr_arithmetic': 'vendor::arithmetic(x)',
        'narrow_fixed_enum': 'vendor::narrow(v)',
        'unfixed_enum': 'vendor::unfixed(loose)',
        'contract_side_effect': 'vendor::contracted(v)',
        'const_global_read': 'vendor::read_const(v)',
    }
    for name, expr in calls.items():
        programs[name] = ('char f(std::string_view s,std::size_t i,vendor::Small v,'
                          'vendor::Loose loose,int x){unsigned local=7;const auto n=s.size();'
                          'if(i<n){(void)' + expr + ';return s[i];}return 0;}', True)
    for name, (body, reject) in programs.items():
        source = root / (name + '.cpp')
        prefix = '#include <string_view>\n'
        if name in definitions:
            fixture = root / (name + '-query.hpp')
            fixture.write_text(common + definitions[name] + '\n}\n')
            prefix += '#include "' + fixture.name + '"\n'
            header_rows[name] = dict(path=str(fixture), sha256=digest(fixture), system=False)
        source.write_text(prefix + body + '\n')
        exe = root / (name + ('.exe' if os.name == 'nt' else '.out'))
        argv = [cxc, *flags, source, '-fsyntax-only'] if reject else [cxc, *flags, source, '-o', exe]
        codes = ('CX1016',) if name == 'global_write_same_name' else \
            ('CX3008',) if name == 'constexpr_arithmetic' else ('CX3003',)
        row = call(name, cxc, argv, reject=reject, allowed_codes=codes)
        if not reject and row['passed']:
            call(name + '-run', cxc, [exe], runtime=True)
        if not reject and args.baseline_cxc:
            old = args.baseline_cxc.resolve(strict=True)
            old_red = name != 'fixed_enum_query'
            call(name + ('-baseline-red' if old_red else '-baseline-control'), old,
                 [old, *flags, source, '-fsyntax-only'], reject=old_red)
    core = None
    if args.owned_text:
        original = args.owned_text.resolve(strict=True)
        before = digest(original)
        sources = {
            'actual_owned_bytes': '''#include <cx/core/owned_text.hpp>
                #include <array>
                int main(){const std::array<std::byte,10> data{std::byte{0x41},std::byte{0xc2},
                    std::byte{0xa2},std::byte{0xe2},std::byte{0x82},std::byte{0xac},std::byte{0xf0},
                    std::byte{0x9f},std::byte{0x98},std::byte{0x80}};
                    auto text=cx::Text::from_utf8(cx::Bytes(data));if(!text)return 1;
                    return text->code_points()==4&&text->byte_size()==10?0:2;}\n''',
            'actual_owned_string': '''#include <cx/core/owned_text.hpp>
                int main(){auto text=cx::Text::from_utf8(std::string_view(
                    "A\\xc2\\xa2\\xe2\\x82\\xac\\xf0\\x9f\\x98\\x80\\0B",12));
                    if(!text)return 1;return text->code_points()==6&&text->byte_size()==12?0:2;}\n''',
        }
        includes = ['-I', original.parent.parent.parent]
        core = dict(header=str(original), headerSha256=before, sources={},
                    scope='Complete unchanged 949a owned Text header and dependencies, normal -I. Actual Bytes/string-view factories and code_points with multi-width UTF-8 and embedded NUL. Not all APIs/inputs or a safety proof for every program.')
        for name, text in sources.items():
            source = root / (name + '.cpp')
            source.write_text(text)
            core['sources'][name] = dict(path=str(source), sha256=digest(source))
            exe = root / (name + ('.exe' if os.name == 'nt' else '.out'))
            row = call(name, cxc, [cxc, *flags, *includes, source, '-o', exe])
            if row['passed']:
                call(name + '-run', cxc, [exe], runtime=True)
            if args.baseline_cxc:
                old = args.baseline_cxc.resolve(strict=True)
                call(name + '-baseline-red', old, [old, *flags, *includes, source, '-fsyntax-only'], reject=True)
        assert digest(original) == before
    assert all(digest(Path(p)) == value for p, value in pins.items())
    report = dict(format='cxc-portable-scalar-queries/1', ok=all(row['passed'] for row in records),
                  pins=pins, flags=flags, records=records, core=core, negativeProgramsExecuted=0,
                  headerFixtures=header_rows,
                  bodyAvailabilityLimit='An unrecorded deferred specialization remains opaque; no forced instantiation or name/signature trust. Complete real owned Text definitions and the const-value byte validator are checked.',
                  compileCalls=sum(not row['runtime'] for row in records),
                  runtimeCalls=sum(row['runtime'] for row in records), wholeEngineRebuild=False)
    args.json.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({k: report[k] for k in ('ok', 'compileCalls', 'runtimeCalls')}))
    raise SystemExit(0 if report['ok'] else 1)


if __name__ == '__main__':
    main()
