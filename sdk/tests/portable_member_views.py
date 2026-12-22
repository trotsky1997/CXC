#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Focused direct-member Portable bounds; rejected controls are compile-only."""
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
    ap.add_argument('--core-text', type=Path, help='optional frozen Core header; test exact prefix through code_points')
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
        'const_this_loop': ('''struct H{std::string_view view;
            unsigned total()const{unsigned n=0;for(std::size_t i=0;i<this->view.size();++i)
                n|=static_cast<unsigned char>(view[i]);return n;}};
            int main(){const H h{"abc"};return h.total()==99?0:1;}''', False),
        'const_object_snapshot': ('''struct H{std::string_view view;};
            char next(const H& h,std::size_t i){const auto n=h.view.size();
                if(i>=n)return 0;if(n-i<2)return 0;return h.view[i+1];}
            int main(){const H h{"abc"};return next(h,1)=='c'?0:1;}''', False),
        'different_owner': ('''struct H{std::string_view view;};
            char f(const H& a,const H& b,std::size_t i){if(i<a.view.size())return b.view[i];return 0;}''', True),
        'different_field': ('''struct H{std::string_view a,b;};
            char f(const H& h,std::size_t i){if(i<h.a.size())return h.b[i];return 0;}''', True),
        'member_replaced': ('''struct H{std::string_view view;};
            char f(H& h,std::size_t i){if(i<h.view.size()){h.view={};return h.view[i];}return 0;}''', True),
        'alias_member_replaced': ('''struct H{std::string_view view;};
            char f(H& h,std::size_t i){H& alias=h;if(i<h.view.size()){alias.view={};return h.view[i];}return 0;}''', True),
        'owner_store_invalidates': ('''struct H{std::string_view view;int marker;};
            char f(H& h,std::size_t i){if(i<h.view.size()){h.marker=1;return h.view[i];}return 0;}''', True),
        'unknown_const_call': ('''struct H{mutable std::string_view view;void opaque()const;
            char f(std::size_t i)const{if(i<view.size()){opaque();return view[i];}return 0;}};''', True),
        'index_mutated': ('''struct H{std::string_view view;};
            char f(const H& h,std::size_t i){if(i<h.view.size()){++i;return h.view[i];}return 0;}''', True),
        'duplicate_base_subobjects': ('''struct B{std::string_view view;};struct L:B{};struct R:B{};
            struct H:L,R{char f(std::size_t i)const{if(i<L::view.size())return R::view[i];return 0;}};''', True),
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
        data = original.read_bytes()
        boundary = data.index(b'    constexpr std::strong_ordering operator<=>')
        raw_prefix = data[:boundary]
        header = root / 'core-prefix.hpp'
        header.write_bytes(raw_prefix + b'};\n\n} // namespace cx\n')
        assert header.read_bytes()[:boundary] == raw_prefix
        source = root / 'actual_core_code_points.cpp'
        source.write_text('''#include "core-prefix.hpp"
            int main(){auto text=cx::TextView::check("A\\xc2\\xa2\\xe2\\x82\\xac\\xf0\\x9f\\x98\\x80");
                if(!text)return 1;return text->code_points()==4?0:2;}\n''')
        core = dict(header=str(original), headerSha256=digest(original), prefixBytes=boundary,
                    prefixSha256=hashlib.sha256(raw_prefix).hexdigest(), source=str(source), sourceSha256=digest(source),
                    scope='Unchanged actual Core header prefix, through code_points and slice_bytes declarations. Only synthetic class/namespace closures replace the unsupported comparison suffix; no original function bodies changed. Not full-header acceptance.')
        exe = root / ('actual-core-code-points' + ('.exe' if os.name == 'nt' else '.out'))
        includes = ['-I', original.parent, '-I', original.parent.parent.parent]
        row = call('actual-core-code-points', cxc, [cxc, *flags, *includes, source, '-o', exe])
        if row['passed']:
            call('actual-core-code-points-run', cxc, [exe], runtime=True)
        if args.baseline_cxc:
            old = args.baseline_cxc.resolve(strict=True)
            call('actual-core-code-points-baseline-red', old, [old, *flags, *includes, source, '-fsyntax-only'], reject=True)
    assert all(digest(Path(p)) == value for p, value in pins.items())
    report = dict(format='cxc-portable-member-views/1', ok=all(row['passed'] for row in records),
                  pins=pins, flags=flags, records=records, core=core, negativeProgramsExecuted=0,
                  compileCalls=sum(not row['runtime'] for row in records),
                  runtimeCalls=sum(row['runtime'] for row in records), wholeEngineRebuild=False)
    args.json.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({k: report[k] for k in ('ok', 'compileCalls', 'runtimeCalls')}))
    raise SystemExit(0 if report['ok'] else 1)


if __name__ == '__main__':
    main()
