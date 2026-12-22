#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Focused common-size minima; rejected controls are compiled and never run."""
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
    ap.add_argument('--core-text', type=Path, help='optional unchanged full frozen Core header; check UTF-8/counting/comparison')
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
        'local_minimum': ('''unsigned common(std::string_view a,std::string_view b){
            const auto n=a.size()<b.size()?a.size():b.size();unsigned bits=0;
            for(std::size_t i=0;i<n;++i){bits|=static_cast<unsigned char>(a[i]);
                bits|=static_cast<unsigned char>(b[i]);}return bits;}
            int main(){return common("ab","abc")==99&&common("abc","ab")==99
                &&common("","abc")==0?0:1;}''', False),
        'member_reverse_minimum': ('''struct H{std::string_view view;
            unsigned common(const H& other)const{
                const auto n=view.size()>=other.view.size()?other.view.size():view.size();
                unsigned bits=0;for(std::size_t i=0;i<n;++i){
                    bits|=static_cast<unsigned char>(view[i]);
                    bits|=static_cast<unsigned char>(other.view[i]);}return bits;}};
            int main(){const H a{"ab"},b{"abc"};return a.common(b)==99&&b.common(a)==99?0:1;}''', False),
        'minimum_remaining_offset': ('''char next(std::string_view a,std::string_view b,std::size_t i){
            const auto n=a.size()<=b.size()?a.size():b.size();
            if(i>=n)return 0;if(n-i<2)return 0;return a[i+1]==b[i+1]?a[i+1]:0;}
            int main(){return next("abc","abcd",1)=='c'&&next("abcd","abc",1)=='c'?0:1;}''', False),
        'maximum_wrong_arms': ('''char f(std::string_view a,std::string_view b,std::size_t i){
            const auto n=a.size()<b.size()?b.size():a.size();
            if(i<n)return a[i]==b[i]?a[i]:0;return 0;}''', True),
        'third_arm_receiver': ('''char f(std::string_view a,std::string_view b,std::string_view c,std::size_t i){
            const auto n=a.size()<b.size()?a.size():c.size();if(i<n)return b[i];return 0;}''', True),
        'third_predicate_receiver': ('''char f(std::string_view a,std::string_view b,std::string_view c,std::size_t i){
            const auto n=a.size()<c.size()?a.size():b.size();if(i<n)return a[i];return 0;}''', True),
        'member_replaced': ('''struct H{std::string_view view;};
            char f(H& a,H& b,std::size_t i){const auto n=a.view.size()<b.view.size()?a.view.size():b.view.size();
                if(i<n){b.view={};return a.view[i];}return 0;}''', True),
        'shared_owner_join': ('''struct H{std::string_view view;int marker;};
            char f(H& a,H& b,std::size_t i,bool change){
                const auto n=a.view.size()<b.view.size()?a.view.size():b.view.size();
                if(i<n){if(change)++b.marker;return a.view[i];}return 0;}''', True),
        'unknown_call': ('''extern void opaque();
            char f(std::string_view a,std::string_view b,std::size_t i){
                const auto n=a.size()<b.size()?a.size():b.size();
                if(i<n){opaque();return a[i];}return 0;}''', True),
        'index_mutated': ('''char f(std::string_view a,std::string_view b,std::size_t i){
            const auto n=a.size()<b.size()?a.size():b.size();
            if(i<n){++i;return a[i];}return 0;}''', True),
        'capture_mutated': ('''char f(std::string_view a,std::string_view b,std::size_t i){
            auto n=a.size()<b.size()?a.size():b.size();n=100;
            if(i<n)return a[i];return 0;}''', True),
        'larger_guard_does_not_prove_minimum_subtraction': ('''char f(std::string_view a,std::string_view b,std::size_t i){
            const auto n=a.size()<b.size()?a.size():b.size();
            if(i<a.size()&&n-i>=2)return b[i+1];return 0;}''', True),
        'effectful_arm': ('''extern std::size_t opaque_size(std::string_view);
            char f(std::string_view a,std::string_view b,std::size_t i){
                const auto n=a.size()<b.size()?a.size():opaque_size(b);
                if(i<n)return a[i];return 0;}''', True),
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
    if args.core_text:
        original = args.core_text.resolve(strict=True)
        source = root / 'actual_core_full_header.cpp'
        source.write_text('''#include <cx/core/text.hpp>
            int main(){
                auto a=cx::TextView::check("abc");auto b=cx::TextView::check("abcd");
                auto c=cx::TextView::check("abb");
                auto utf8=cx::TextView::check("A\\xc2\\xa2\\xe2\\x82\\xac\\xf0\\x9f\\x98\\x80");
                if(!a||!b||!c||!utf8)return 1;
                if(utf8->code_points()!=4)return 2;
                if((*a<=>*b)!=std::strong_ordering::less)return 3;
                if((*b<=>*a)!=std::strong_ordering::greater)return 4;
                if((*a<=>*a)!=std::strong_ordering::equal)return 5;
                if((*c<=>*a)!=std::strong_ordering::less)return 6;
                return 0;
            }\n''')
        before = digest(original)
        core = dict(header=str(original), headerSha256=before, source=str(source), sourceSha256=digest(source),
                    scope='Complete unchanged frozen Core header under ordinary -I; no extraction or library rewrite. Check UTF-8/counting and comparisons with smaller, larger and equal views. Does not claim all template API instantiations or all inputs.')
        exe = root / ('actual-core-full-header' + ('.exe' if os.name == 'nt' else '.out'))
        includes = ['-I', original.parent.parent.parent]
        row = call('actual-core-full-header', cxc, [cxc, *flags, *includes, source, '-o', exe])
        if row['passed']:
            call('actual-core-full-header-run', cxc, [exe], runtime=True)
        if args.baseline_cxc:
            old = args.baseline_cxc.resolve(strict=True)
            call('actual-core-full-header-baseline-red', old, [old, *flags, *includes, source, '-fsyntax-only'], reject=True)
        assert digest(original) == before
    assert all(digest(Path(p)) == value for p, value in pins.items())
    report = dict(format='cxc-portable-minimum-views/1', ok=all(row['passed'] for row in records),
                  pins=pins, flags=flags, records=records, core=core, negativeProgramsExecuted=0,
                  compileCalls=sum(not row['runtime'] for row in records),
                  runtimeCalls=sum(row['runtime'] for row in records), wholeEngineRebuild=False)
    args.json.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({k: report[k] for k in ('ok', 'compileCalls', 'runtimeCalls')}))
    raise SystemExit(0 if report['ok'] else 1)


if __name__ == '__main__':
    main()
