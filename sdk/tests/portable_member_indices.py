#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Focused non-escaping local integer-member bounds; controls are compile-only."""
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
    ap.add_argument('--core-result', type=Path, help='optional unchanged actual Core result.hpp formatter')
    ap.add_argument('--owned-text', type=Path, help='optional owned_text.hpp: preserve the next unsupported diagnostics')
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
        start = time.monotonic()
        p = subprocess.run(list(map(str, argv)), cwd=root, env=env, capture_output=True,
                           text=True, errors='replace', timeout=120)
        output = p.stdout + p.stderr
        ok = (p.returncode == 1 if reject else p.returncode == 0) and not crash.search(output)
        if reject:
            ok = ok and '[CX3003]' in output
        row = dict(label=label, argv=list(map(str, argv)), cwd=str(root), exitCode=p.returncode,
                   stdout=p.stdout, stderr=p.stderr, expectedRejection=reject, runtime=runtime,
                   passed=bool(ok), seconds=time.monotonic() - start)
        records.append(row)
        return row

    prefix = '#include <string_view>\n'
    programs = {
        'local_member_guard': ('''char f(std::string_view s,std::size_t i){
            struct C{std::size_t index;};C c{i};if(c.index<s.size())return s[c.index];return 0;}
            int main(){return f("abc",1)=='b'?0:1;}''', False),
        'value_return_member_guard': ('''#include <array>
            #include <span>
            struct C{std::size_t written,required;};
            C write(std::span<char> out){C c{};if(c.written<out.size()){
                out[c.written]='x';++c.written;}return c;}
            int main(){std::array<char,4> out{};auto c=write(std::span<char>(out));
                return c.written==1&&out[0]=='x'?0:1;}''', False),
        'unguarded': ('''char f(std::string_view s,std::size_t i){
            struct C{std::size_t index;};C c{i};return s[c.index];}''', True),
        'different_field': ('''char f(std::string_view s,std::size_t i,std::size_t j){
            struct C{std::size_t a,b;};C c{i,j};if(c.a<s.size())return s[c.b];return 0;}''', True),
        'different_owner': ('''char f(std::string_view s,std::size_t i,std::size_t j){
            struct C{std::size_t index;};C c{i},d{j};if(c.index<s.size())return s[d.index];return 0;}''', True),
        'index_mutated': ('''char f(std::string_view s,std::size_t i){
            struct C{std::size_t index;};C c{i};if(c.index<s.size()){++c.index;return s[c.index];}return 0;}''', True),
        'reference_alias_escape': ('''char f(std::string_view s,std::size_t i){
            struct C{std::size_t index;};C c{i};std::size_t& alias=c.index;
            if(c.index<s.size()){++alias;return s[c.index];}return 0;}''', True),
        'any_write_revokes': ('''char f(std::string_view s,std::size_t i){
            struct C{std::size_t index;};C c{i};unsigned other=0;
            if(c.index<s.size()){++other;return s[c.index];}return 0;}''', True),
        'unknown_call': ('''extern void opaque();char f(std::string_view s,std::size_t i){
            struct C{std::size_t index;};C c{i};if(c.index<s.size()){opaque();return s[c.index];}return 0;}''', True),
        'reference_owner': ('''struct C{std::size_t index;};
            char f(std::string_view s,const C& c){if(c.index<s.size())return s[c.index];return 0;}''', True),
    }
    for name, (body, reject) in programs.items():
        source = root / (name + '.cpp')
        source.write_text(prefix + body + '\n')
        exe = root / (name + ('.exe' if os.name == 'nt' else '.out'))
        argv = [cxc, *flags, source, '-fsyntax-only'] if reject else [cxc, *flags, source, '-o', exe]
        row = call(name, cxc, argv, reject=reject)
        if not reject and row['passed']:
            call(name + '-run', cxc, [exe], runtime=True)
        if not reject and args.baseline_cxc:
            old = args.baseline_cxc.resolve(strict=True)
            call(name + '-baseline-red', old, [old, *flags, source, '-fsyntax-only'], reject=True)
    core = None
    remaining = []
    if args.core_result:
        original = args.core_result.resolve(strict=True)
        source = root / 'actual_core_formatter.cpp'
        source.write_text('''#include <cx/core/result.hpp>
            int main(){
                const auto error=cx::Error::out_of_range(cx::CoreOperation::slice);
                std::array<char,64> complete{};std::array<char,4> prefix{};
                const auto full=error.format_into(std::span<char>(complete));
                const auto short_result=error.format_into(std::span<char>(prefix));
                constexpr std::string_view expected="cx.core.out_of_range [slice]";
                if(full.written!=expected.size()||full.required!=expected.size())return 1;
                if(short_result.written!=4||short_result.required!=expected.size())return 2;
                if(complete[0]!='c'||complete[3]!='c'||prefix[0]!='c'||prefix[3]!='c')return 3;
                return 0;
            }\n''')
        before = digest(original)
        core = dict(header=str(original), headerSha256=before, source=str(source), sourceSha256=digest(source),
                    scope='Complete unchanged current Core result.hpp, normal -I. Actual Error::format_into with full and prefix buffers; no function extraction or library edits.')
        exe = root / ('actual-core-formatter' + ('.exe' if os.name == 'nt' else '.out'))
        includes = ['-I', original.parent.parent.parent]
        row = call('actual-core-formatter', cxc, [cxc, *flags, *includes, source, '-o', exe])
        if row['passed']:
            call('actual-core-formatter-run', cxc, [exe], runtime=True)
        if args.baseline_cxc:
            old = args.baseline_cxc.resolve(strict=True)
            call('actual-core-formatter-baseline-red', old, [old, *flags, *includes, source, '-fsyntax-only'], reject=True)
        assert digest(original) == before
    if args.owned_text:
        original = args.owned_text.resolve(strict=True)
        before = digest(original)
        variants = {
            'header': '#include <cx/core/owned_text.hpp>\nint main(){return 0;}\n',
            'string': '#include <cx/core/owned_text.hpp>\nint main(){auto t=cx::Text::from_utf8(std::string_view("abc"));if(!t)return 1;return t->code_points()==3?0:2;}\n',
            'bytes': '#include <cx/core/owned_text.hpp>\n#include <array>\nint main(){const std::array<std::byte,3> b{std::byte{97},std::byte{98},std::byte{99}};auto t=cx::Text::from_utf8(cx::Bytes(b));if(!t)return 1;return t->code_points()==3?0:2;}\n',
        }
        for label, text in variants.items():
            source = root / ('remaining-owned-' + label + '.cpp')
            source.write_text(text)
            row = call('remaining-owned-' + label, cxc,
                       [cxc, *flags, '-I', original.parent.parent.parent, source, '-fsyntax-only'], reject=True)
            row['remainingUnsupported'] = True
            row['boundsDiagnosticCount'] = row['stderr'].count('[CX3003]')
            row['passed'] = row['passed'] and row['boundsDiagnosticCount'] == 7 and \
                'find_first_invalid_utf8_bytes' in row['stderr'] and 'format_into' not in row['stderr']
            remaining.append(dict(label=label, source=str(source), sourceSha256=digest(source),
                                  ownedHeader=str(original), ownedHeaderSha256=before,
                                  scope='Expected remaining CX3003 at byte UTF-8 helper after the real formatter blocker is fixed; full owned Text Portable consumption remains rejected. Not executed.'))
        assert digest(original) == before
    assert all(digest(Path(p)) == value for p, value in pins.items())
    report = dict(format='cxc-portable-member-indices/1', ok=all(row['passed'] for row in records),
                  pins=pins, flags=flags, records=records, core=core, remainingOwnedText=remaining, negativeProgramsExecuted=0,
                  compileCalls=sum(not row['runtime'] for row in records),
                  runtimeCalls=sum(row['runtime'] for row in records), wholeEngineRebuild=False)
    args.json.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({k: report[k] for k in ('ok', 'compileCalls', 'runtimeCalls')}))
    raise SystemExit(0 if report['ok'] else 1)


if __name__ == '__main__':
    main()
