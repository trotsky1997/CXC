# SPDX-License-Identifier: Apache-2.0
"""Real packaged SDK span constraints, native typed facts and checked runtime."""
import argparse
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    p.add_argument('--cxx-include',required=True,type=Path)
    p.add_argument('--target-include',required=True,type=Path)
    p.add_argument('--include',action='append',default=[],type=Path)
    a=p.parse_args()
    if not (a.cxx_include/'span').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <span> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++29','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    prefix="""
#include <span>
#ifndef __cpp_lib_span
#error actual SDK span feature not enabled
#endif
using S=std::span<int,3>;
using Dynamic=std::span<int>;
template<class T> concept CanDefaultSpan=requires{T{};};
"""
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'span.cpp'
        contents=prefix+"""
static_assert(S::extent==3);
static_assert(__is_same(decltype(std::declval<S>()[0]),int&));
static_assert(__is_same(decltype(std::declval<S>().subspan<1,2>()),std::span<int,2>));
static_assert(CanDefaultSpan<Dynamic>);
static_assert(CanDefaultSpan<std::span<int,0>>);
static_assert(!CanDefaultSpan<S>);
extern "C" int span_test(){
    int a[3]={2,5,7};
    S s(a);
    auto sub=s.subspan<1,2>();
    Dynamic ds(s);
    sub[0]=9;
    return s.size()==3 && ds.size()==3 && sub.size()==2 &&
           s[0]==2 && s[1]==9 && ds[2]==7 && sub[1]==7 ? 0 : 1;
}
"""
        src.write_text(contents,encoding='ascii')
        r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(src)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        report=json.loads(r.stdout)
        assert report['format']=='cxc.editor-facts.v1'
        at=contents.index('size()',contents.index('return s.size'))
        rows=[row for row in report['observations'] if row.get('file')==str(src)
              and row.get('extent')=='byte-range' and row.get('range',{}).get('beginByte')==at
              and row.get('range',{}).get('endByte')==at+4]
        types={row['id'] for row in report['types']}
        assert any(row.get('computed') in types or row.get('declared') in types for row in rows),rows
        # The old compiler copied an empty consteval extent object's
        # complete padding byte over the span pointer. Check the specific
        # fixed-extent lowering before executing any pointer accesses.
        ir=d/'span.lowir'
        r=subprocess.run([profile[0], "emit", "lowir", *profile[1:], str(src), '-o', str(ir)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        for name in ('std__span_int_3___span','std__span_int_3___subspan'):
            block=next(x for x in ir.read_text().split('\nfunction @') if x.startswith(name+'('))
            assert 'copyobj 1x1' not in block,block
        obj=d/'span.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int span_test();\nint main(){return span_test();}\n',encoding='ascii')
        exe=d/'span'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        invalid=d/'bad.cpp'
        invalid.write_text(prefix+'void bad(){S s;}\n',encoding='ascii')
        r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(invalid)],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and 'no default constructor' in r.stderr,r.stderr
        print('NATIVE_SDK_SPAN_PASS')
if __name__=='__main__':
    main()
