# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK out_ptr/inout_ptr unique_ptr lifecycle instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <memory>
#if !defined(__cpp_lib_out_ptr) || __cpp_lib_out_ptr < 202106L
#error actual out_ptr SDK feature not enabled
#endif
struct Trace{
    int allocations=0;
    int deletes=0;
    int deleted_values[4]={};
    int c_deletes=0;
};
struct Delete{
    Trace* t;
    void operator()(int* p)const{
        if(t->deletes<4)t->deleted_values[t->deletes]=*p;
        ++t->deletes;
        delete p;
    }
};
using P=std::unique_ptr<int,Delete>;
void make_int(int** p,int n,Trace& t){*p=new int(n);++t.allocations;}
void replace_int(int** p,int n,Trace& t){
    int* old=*p;
    *p=new int(n);++t.allocations;
    delete old;++t.c_deletes;
}
"""
BODY="""
extern "C" int exercise(int n){
    Trace t;
    {
        P x(nullptr,Delete{&t});
        make_int(std::out_ptr(x),n,t);
        if(!x || *x!=n || t.allocations!=1 || t.deletes!=0 || t.c_deletes!=0)return 1;
        make_int(std::out_ptr(x),n+1,t);
        if(!x || *x!=n+1 || t.allocations!=2 || t.deletes!=1 || t.deleted_values[0]!=n)return 2;
        replace_int(std::inout_ptr(x),n+2,t);
        if(!x || *x!=n+2 || t.allocations!=3 || t.deletes!=1 || t.c_deletes!=1)return 3;
        int* before=x.get();
        {auto p=std::inout_ptr(x);int** raw=p;if(*raw!=before)return 4;}
        if(x.get()!=before || t.deletes!=1 || t.c_deletes!=1)return 5;
    }
    return t.allocations==3 && t.deletes==2 && t.c_deletes==1 && t.deleted_values[1]==n+2?0:6;
}
"""
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    p.add_argument('--cxx-include',required=True,type=Path)
    p.add_argument('--target-include',required=True,type=Path)
    p.add_argument('--include',action='append',default=[],type=Path)
    p.add_argument('--sdk-lib',required=True,type=Path)
    a=p.parse_args()
    if not (a.sdk_lib/'libstdc++.so').is_file():
        p.error('actual SDK libstdc++.so required')
    if not (a.cxx_include/'memory').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <memory> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'out_ptr_lifecycle_probe.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'out_ptr_lifecycle_probe.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('wrong_pointer','take_double(std::out_ptr(p))')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void take_double(double**); void bad(){Trace t;P p(nullptr,Delete{&t});(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable function for the call' in r.stderr or 'conversion' in r.stderr or 'convert' in r.stderr or 'static assertion' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_OUT_PTR_LIFECYCLE_PROBE_PASS')
if __name__=='__main__':
    main()
