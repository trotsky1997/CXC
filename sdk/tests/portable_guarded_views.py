#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Focused Portable bounds tests; rejected cases are compiled and never run."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import time


def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--cxc', type=Path, required=True)
    ap.add_argument('--work', type=Path, required=True)
    ap.add_argument('--json', type=Path, required=True)
    ap.add_argument('--baseline-cxc', type=Path)
    ap.add_argument('--core-text', type=Path,
                    help='optional immutable actual Core header: extract its detail namespace byte-for-byte')
    args = ap.parse_args()
    args.work.mkdir(parents=True)
    root = args.work.resolve()
    cxc = args.cxc.resolve(strict=True)
    flags = ['-std=c++29', '-fmodules', '-freflection', '-fcontracts',
             '-fcontract-evaluation-semantic=enforce', '-fpattern-matching', '--portable']
    records, pins = [], {}
    crash = re.compile(r'internal compiler error|segmentation fault|access violation|'
                       r'please submit a full bug report|stack dump', re.I)

    def call(label, compiler, argv, reject=False, runtime=False):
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
        started = time.monotonic()
        proc = subprocess.run(list(map(str, argv)), cwd=root, env=env, capture_output=True,
                              text=True, errors='replace', timeout=120)
        output = proc.stdout + proc.stderr
        ok = (proc.returncode == 1 if reject else proc.returncode == 0) and not crash.search(output)
        if reject:
            ok = ok and '[CX3003]' in output
        row = dict(label=label, argv=list(map(str, argv)), cwd=str(root), exitCode=proc.returncode,
                   stdout=proc.stdout, stderr=proc.stderr, expectedRejection=reject, runtime=runtime,
                   passed=bool(ok), seconds=time.monotonic() - started)
        records.append(row)
        return row

    helpers = 'constexpr bool bits(unsigned char b) noexcept {return (b & 0xC0u)==0x80u;}\n'
    positives = {
        'direct_control': ('if(i<s.size())return s[i];return 0;', '"abc", 1', "'b'"),
        'snapshot_remaining': ('const auto n=s.size();if(i>=n)return 0;'
                               'if(n-i<std::size_t{2})return 0;return s[i+std::size_t{1}];',
                               '"abc", 1', "'c'"),
        'snapshot_scalar_loop': ('const auto n=s.size();while(i<n){auto c=s[i];'
                                'if(bits(static_cast<unsigned char>(c)))return c;++i;}return 0;',
                                '"abc", 0', '0'),
    }
    negatives = {
        'unguarded': 'return s[i];',
        'index_mutated': 'const auto n=s.size();if(i<n){++i;return s[i];}return 0;',
        'view_mutated': 'const auto n=s.size();if(i<n){s={};return s[i];}return 0;',
        'snapshot_mutated_before_guard': 'auto n=s.size();n=100;if(i<n)return s[i];return 0;',
        'wrong_offset': 'const auto n=s.size();if(i>=n)return 0;if(n-i<2)return 0;return s[i+2];',
        'subtraction_without_prior_guard': 'const auto n=s.size();if(n-i>=2)return s[i+1];return 0;',
        'different_receiver': 'const auto n=s.size();if(i<n)return other[i];return 0;',
        'overflowing_guard': 'const auto n=s.size();if(i+1<n)return s[i+1];return 0;',
        'unknown_call': 'const auto n=s.size();if(i<n){opaque();return s[i];}return 0;',
        'narrow_index_arithmetic': ('unsigned narrow=static_cast<unsigned>(i);'
                                   'if(narrow<s.size())return s[narrow+1u];return 0;'),
    }
    for name, (body, values, expected) in positives.items():
        source = root / (name + '.cpp')
        source.write_text('#include <string_view>\n' + helpers +
                          'char check(std::string_view s,std::size_t i){' + body + '}\n'
                          'int main(){return check(' + values + ')==' + expected + '?0:1;}\n')
        exe = root / (name + ('.exe' if os.name == 'nt' else '.out'))
        row = call(name, cxc, [cxc, *flags, source, '-o', exe])
        if row['passed']:
            call(name + '-run', cxc, [exe], runtime=True)
        if args.baseline_cxc and name != 'direct_control':
            old = args.baseline_cxc.resolve(strict=True)
            call(name + '-baseline-red', old, [old, *flags, '-fsyntax-only', source], reject=True)
    for name, body in negatives.items():
        source = root / (name + '.cpp')
        source.write_text('#include <string_view>\nextern void opaque();\n'
                          'char check(std::string_view s,std::size_t i,std::string_view other){'
                          + body + '}\n')
        call(name, cxc, [cxc, *flags, '-fsyntax-only', source], reject=True)
    core = None
    if args.core_text:
        original = args.core_text.resolve(strict=True)
        data = original.read_bytes()
        first = data.index(b'namespace detail {\n')
        last = data.index(b'\n} // namespace detail', first) + len(b'\n} // namespace detail')
        segment = data[first:last]
        source = root / 'actual_core_utf8.cpp'
        program = b'''\n}\nint main(){
 std::string_view valid="A\\xc2\\xa2\\xe2\\x82\\xac\\xf0\\x9f\\x98\\x80";
 if(cx::detail::find_first_invalid_utf8(valid)!=valid.size())return 1;
 std::string_view truncated="A\\xe2\\x82";
 if(cx::detail::find_first_invalid_utf8(truncated)!=1)return 2;
 std::string_view invalid="A\\xc0\\x80";
 if(cx::detail::find_first_invalid_utf8(invalid)!=1)return 3;
 return 0;
}\n'''
        prefix = b'#include <cstddef>\n#include <string_view>\nnamespace cx {\n'
        source.write_bytes(prefix + segment + program)
        assert source.read_bytes()[len(prefix):len(prefix) + len(segment)] == segment
        core = dict(header=str(original), headerSha256=digest(original),
                    startByte=first, endByteExclusive=last, extractedSha256=hashlib.sha256(segment).hexdigest(),
                    source=str(source), sourceSha256=digest(source),
                    scope='Exact unchanged Core detail namespace only. Full TextView header includes additional unsupported member receivers and minimum-of-two-view bounds.')
        exe = root / ('actual-core-utf8' + ('.exe' if os.name == 'nt' else '.out'))
        row = call('actual-core-utf8', cxc, [cxc, *flags, '-I', original.parent.parent.parent, source, '-o', exe])
        if row['passed']:
            call('actual-core-utf8-run', cxc, [exe], runtime=True)
        if args.baseline_cxc:
            old = args.baseline_cxc.resolve(strict=True)
            old_row = call('actual-core-utf8-baseline-red', old, [old, *flags, '-fsyntax-only', source], reject=True)
            old_row['boundsDiagnosticCount'] = old_row['stderr'].count('[CX3003]')
            old_row['passed'] = old_row['passed'] and old_row['boundsDiagnosticCount'] == 7
    assert all(digest(Path(p)) == value for p, value in pins.items())
    report = dict(format='cxc-portable-guarded-views/1', ok=all(row['passed'] for row in records),
                  pins=pins, flags=flags, records=records, core=core,
                  compileCalls=sum(not row['runtime'] for row in records),
                  runtimeCalls=sum(row['runtime'] for row in records),
                  negativeProgramsExecuted=0, wholeEngineRebuild=False)
    args.json.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({k: report[k] for k in ('ok', 'compileCalls', 'runtimeCalls')}))
    raise SystemExit(0 if report['ok'] else 1)


if __name__ == '__main__':
    main()
