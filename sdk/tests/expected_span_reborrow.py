#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Focused expected-span reborrows; all rejection controls are compile-only."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import time

HEADER = '#pragma once\n#include <array>\n#include <cstddef>\n#include <expected>\n#include <span>\n\nenum class Failure : unsigned char { no_space };\nstruct ViewOwner {\n    std::span<std::byte> view;\n    std::size_t marker;\n    std::expected<std::span<std::byte>, Failure> child(bool take) & noexcept {\n        if (!take) return std::unexpected(Failure::no_space);\n        return view.first(1);\n    }\n    std::size_t used() const noexcept { return marker; }\n    void reset() noexcept { marker = 0; }\n};\n'
POSITIVES = {'scope': '#include "expected_reborrow_support.hpp"\nint main() {\n    std::array<std::byte, 8> storage{};\n    ViewOwner parent{std::span<std::byte>(storage), 4};\n    {\n        auto child = parent.child(true);\n        if (!child) return 1;\n        (*child)[0] = std::byte{42};\n    }\n    {\n        auto error = parent.child(false);\n        if (error) return 2;\n        if (error.error() != Failure::no_space) return 3;\n    }\n    return parent.used() == 4 ? 0 : 4;\n}\n', 'nll': '#include "expected_reborrow_support.hpp"\nint main() {\n    std::array<std::byte, 8> storage{};\n    ViewOwner parent{std::span<std::byte>(storage), 4};\n    auto child = parent.child(true);\n    if (!child) return 1;\n    (*child)[0] = std::byte{42};\n    return parent.used() == 4 ? 0 : 2;\n}\n'}
CONTROLS = {
    "parent_write": ("ownership-policy-control", """int f() {
        std::array<std::byte,8> bytes{}; ViewOwner parent{std::span<std::byte>(bytes),4};
        auto child=parent.child(true); if(!child)return 1; parent.reset();
        (*child)[0]=std::byte{42}; return static_cast<int>(parent.used()); }
"""),
    "siblings": ("ownership-policy-control", """int f() {
        std::array<std::byte,8> bytes{}; ViewOwner parent{std::span<std::byte>(bytes),4};
        auto first=parent.child(true); auto second=parent.child(true);
        if(!first || !second)return 1;
        (*first)[0]=std::byte{42}; (*second)[0]=std::byte{43}; return static_cast<int>(parent.used()); }
"""),
    "independent_alias": ("ownership-policy-control", """int f() {
        std::array<std::byte,8> bytes{}; ViewOwner parent{std::span<std::byte>(bytes),4};
        ViewOwner other{std::span<std::byte>(bytes),3};
        auto child=parent.child(true); if(!child)return 1;
        (*child)[0]=std::byte{42}; return static_cast<int>(parent.used()+other.used()); }
"""),
    "escape_backing": ("unproven-assignment-transfer", """std::expected<std::span<std::byte>,Failure> f() {
        std::expected<std::span<std::byte>,Failure> escaped;
        { std::array<std::byte,8> bytes{}; ViewOwner parent{std::span<std::byte>(bytes),4};
          escaped=parent.child(true); }
        return escaped; }
"""),
    "return_backing": ("lifetime-control", """std::expected<std::span<std::byte>,Failure> f() {
        std::array<std::byte,8> bytes{};ViewOwner parent{std::span<std::byte>(bytes),4};
        return parent.child(true); }
"""),
    "caller_copy": ("unproven-initialization-transfer", """int f() {
        std::array<std::byte,8> bytes{};ViewOwner parent{std::span<std::byte>(bytes),4};
        auto child=parent.child(true);auto copy=child;if(!copy)return 1;
        (*copy)[0]=std::byte{42};return static_cast<int>(parent.used()); }
"""),
    "global_success": ("unproven-boundary", """std::array<std::byte,8> global_bytes{};
        const std::span<std::byte> global_view{global_bytes};
        struct Mixed { std::span<std::byte> view; std::size_t marker;
          std::expected<std::span<std::byte>,Failure> child(bool pick) & {
            if(pick)return view.first(1); return global_view.first(1); }
          std::size_t used()const{return marker;} };
        int f(bool pick){std::array<std::byte,8> bytes{};Mixed parent{std::span<std::byte>(bytes),4};
          auto child=parent.child(pick);if(!child)return 1;(*child)[0]=std::byte{42};
          return static_cast<int>(parent.used());}
"""),
    "owned_success": ("unproven-boundary", """struct Mixed {
          std::span<std::byte> view; std::size_t marker; std::byte owned{};
          std::expected<std::span<std::byte>,Failure> child(bool pick) & {
            if(pick)return view.first(1); return std::span<std::byte>(&owned,1); }
          std::size_t used()const{return marker;} };
        int f(bool pick){std::array<std::byte,8> bytes{};Mixed parent{std::span<std::byte>(bytes),4};
          auto child=parent.child(pick);if(!child)return 1;(*child)[0]=std::byte{42};
          return static_cast<int>(parent.used());}
"""),
    "missing_presence": ("unchecked-presence-control", """int f(bool take) {
        std::array<std::byte,8> bytes{};ViewOwner parent{std::span<std::byte>(bytes),4};
        auto child=parent.child(take);(*child)[0]=std::byte{42};
        return static_cast<int>(parent.used()); }
"""),
    "copied_wrapper": ("unproven-boundary", """struct Copied {
          std::span<std::byte> view;std::size_t marker;
          std::expected<std::span<std::byte>,Failure> child() & {
            std::expected<std::span<std::byte>,Failure> temp{view.first(1)}; return temp; }
          std::size_t used()const{return marker;} };
        int f(){std::array<std::byte,8> bytes{};Copied parent{std::span<std::byte>(bytes),4};
          auto child=parent.child();if(!child)return 1;(*child)[0]=std::byte{42};
          return static_cast<int>(parent.used());}
"""),
    "converting_success": ("unproven-boundary", """struct Converted {
          std::span<std::byte> view;std::size_t marker;
          std::expected<std::span<std::byte>,Failure> child() & { return view.first<1>(); }
          std::size_t used()const{return marker;} };
        int f(){std::array<std::byte,8> bytes{};Converted parent{std::span<std::byte>(bytes),4};
          auto child=parent.child();if(!child)return 1;(*child)[0]=std::byte{42};
          return static_cast<int>(parent.used());}
"""),
    "subview_argument_rebind": ("unproven-boundary", """struct Rebound {
          std::span<std::byte> view;std::size_t marker;
          static std::size_t update(std::span<std::byte>& dst,std::span<std::byte> other) {
            dst=other;return 1; }
          std::expected<std::span<std::byte>,Failure> child(std::span<std::byte> other) & {
            return view.first(update(view,other)); }
          std::size_t used()const{return marker;} };
        int f(){std::array<std::byte,8> bytes{},other{};Rebound parent{std::span<std::byte>(bytes),4};
          auto child=parent.child(std::span<std::byte>(other));if(!child)return 1;
          (*child)[0]=std::byte{42};return static_cast<int>(parent.used());}
"""),
}


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--cxc', type=Path, required=True)
    ap.add_argument('--work', type=Path, required=True)
    ap.add_argument('--json', type=Path, required=True)
    ap.add_argument('--baseline-cxc', type=Path)
    args = ap.parse_args()
    args.work.mkdir(parents=True, exist_ok=False)
    root = args.work.resolve()
    records, pins = [], {}
    flags = ['-std=c++23', '-fcx-safety=strict']
    report = dict(format='cxc-expected-span-reborrow-checks/1', ok=False,
                  records=records, pins=pins, work=str(root), negativeProgramsExecuted=0,
                  wholeEngineRebuild=False, rejectionControlsAreNotAllUndefinedBehavior=True)

    def pin(path):
        path = path.resolve(strict=True)
        old = pins.get(str(path))
        value = sha(path)
        if old is not None and old != value:
            raise RuntimeError('pinned input changed: ' + str(path))
        pins[str(path)] = value
        return path

    def save():
        args.json.parent.mkdir(parents=True, exist_ok=True)
        args.json.write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')

    def call(label, compiler, argv, reject=False, runtime=False, category='positive', codes=None):
        sdk = compiler.parent.parent
        for path in [compiler, sdk/'share/cxc/sdk.json', sdk/'share/cxc/gcc-source.json',
                     *list((sdk/'libexec/gcc').glob('*/*/cc1plus'+('.exe'if os.name=='nt'else'')))]:
            pin(path)
        env = {k:v for k,v in os.environ.items() if not k.startswith('CX_') and k not in
               ('CPATH','CPLUS_INCLUDE_PATH','C_INCLUDE_PATH','LIBRARY_PATH',
                'COMPILER_PATH','GCC_EXEC_PREFIX','LD_PRELOAD')}
        env.update(PATH=str(sdk/'bin')+os.pathsep+env.get('PATH',''), LC_ALL='C',LANG='C',
                   SOURCE_DATE_EPOCH='1797120000',TZ='UTC',NO_COLOR='1')
        if os.name == 'posix':env['LD_LIBRARY_PATH']=str(sdk/'lib64')
        start=time.monotonic()
        p=subprocess.run([str(x)for x in argv],cwd=root,env=env,capture_output=True,
                         text=True,errors='replace',timeout=15 if runtime else 150)
        output=p.stdout+p.stderr
        crash=re.search(r'internal compiler error|segmentation fault|access violation|stack dump|'
                        r'please submit a full bug report',output,re.I)
        primary=[x.split(': error:',1)[1]for x in output.splitlines()if ': error:'in x]
        codes=codes or ['CX2001','CX2008','CX2004','CX2003','CX2005','CX2011']
        passed=(p.returncode==1 and primary and all(any('['+c+']'in x for c in codes)for x in primary)
                if reject else p.returncode==0) and not crash
        row=dict(label=label,argv=[str(x)for x in argv],cwd=str(root),exitCode=p.returncode,
                 stdout=p.stdout,stderr=p.stderr,passed=bool(passed),category=category,
                 compileOnly=bool(reject),runtime=runtime,seconds=time.monotonic()-start)
        records.append(row);save();return row

    try:
        cxc=pin(args.cxc)
        header=root/'expected_reborrow_support.hpp';header.write_text(HEADER,encoding='utf-8');pin(header)
        sources={}
        for name,text in POSITIVES.items():
            src=root/(name+'.cpp');src.write_text(text,encoding='utf-8');pin(src);sources[name]=src
            exe=root/(name+('.exe'if os.name=='nt'else'.out'))
            compiled=call(name+'-compile',cxc,[cxc,*flags,'-I',root,src,'-o',exe])
            if compiled['passed']:call(name+'-run',cxc,[exe],runtime=True)
        if args.baseline_cxc:
            baseline=pin(args.baseline_cxc)
            call('scope-baseline',baseline,[baseline,*flags,'-I',root,'-fsyntax-only',sources['scope']],
                 reject=True,category='old-frontend-control',codes=['CX2008'])
        for name,(category,text)in CONTROLS.items():
            src=root/(name+'.cpp');src.write_text('#include "expected_reborrow_support.hpp"\n'+text,encoding='utf-8');pin(src)
            call(name,cxc,[cxc,*flags,'-I',root,'-fsyntax-only',src],reject=True,category=category,
                 codes=['CX2005']if name=='missing_presence'else None)
        cpp29=['-std=c++29','-fmodules','-freflection','-fcontracts',
               '-fcontract-evaluation-semantic=enforce','-fpattern-matching','-fcx-safety=strict']
        exe=root/('nll29.exe'if os.name=='nt'else'nll29.out')
        compiled=call('cpp29-compile',cxc,[cxc,*cpp29,'-I',root,sources['nll'],'-o',exe])
        if compiled['passed']:call('cpp29-run',cxc,[exe],runtime=True)
        if any(sha(Path(p))!=value for p,value in pins.items()):raise RuntimeError('pinned inputs changed')
        report.update(ok=all(x['passed']for x in records),compileCalls=sum(not x['runtime']for x in records),
                      runtimeCalls=sum(x['runtime']for x in records),controlCount=len(CONTROLS))
    except Exception as error:report['failure']=repr(error)
    finally:save()
    print(json.dumps(dict(ok=report['ok'],compileCalls=report.get('compileCalls'),
                          runtimeCalls=report.get('runtimeCalls'),json=str(args.json))))
    return 0 if report['ok']else 1


if __name__=='__main__':
    raise SystemExit(main())
