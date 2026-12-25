# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK inverse hyperbolic functions, finite valid domains."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <cmath>
struct NotNumber {};
template<class T> concept CanInverseHyperbolic=requires(T v){std::asinh(v);std::acosh(v);std::atanh(v);};
"""
BODY="""
static_assert(__is_same(decltype(std::asinh(1.0)),double));
static_assert(__is_same(decltype(std::acosh(1.0f)),float));
static_assert(__is_same(decltype(std::atanh(0)),double));
static_assert(CanInverseHyperbolic<double> && CanInverseHyperbolic<float> && CanInverseHyperbolic<int>);
static_assert(!CanInverseHyperbolic<NotNumber>);
bool near(double a,double b,double tol){return a>=b-tol && a<=b+tol;}
extern "C" int exercise(double x,double y,double z) {
    // All inputs supplied by the harness satisfy acosh/atanh domains.
    if(!near(std::sinh(std::asinh(x)),x,1e-10)) return 1;
    if(!near(std::cosh(std::acosh(y)),y,1e-10)) return 2;
    if(!near(std::tanh(std::atanh(z)),z,1e-10)) return 3;
    if(!near(std::asinh(-x),-std::asinh(x),1e-10)) return 4;
    if(!near(std::atanh(-z),-std::atanh(z),1e-10)) return 5;
    if(!near(std::sinh(std::asinh(float(x))),x,1e-5)) return 6;
    if(!near(std::cosh(std::acosh(float(y))),y,1e-5)) return 7;
    if(!near(std::tanh(std::atanh(float(z))),z,1e-5)) return 8;
    if(!near(std::asinh(0),0,1e-10) || !near(std::acosh(1),0,1e-10) ||
       !near(std::atanh(0),0,1e-10)) return 9;
    return 0;
}
extern "C" int exercise_values(double x,double y,double z,double a,double b,double c){
    return near(std::asinh(x),a,1e-10) && near(std::acosh(y),b,1e-10) &&
           near(std::atanh(z),c,1e-10) ? 0:10;
}
"""
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    p.add_argument('--cxx-include',required=True,type=Path)
    p.add_argument('--target-include',required=True,type=Path)
    p.add_argument('--include',action='append',default=[],type=Path)
    a=p.parse_args()
    if not (a.cxx_include/'cmath').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <cmath> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'inverse.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'inverse.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(double,double,double); extern "C" int exercise_values(double,double,double,double,double,double);\nint main(){return exercise(1.25,2.0,0.5)||exercise(-0.75,1.0,-0.25)||exercise_values(1.0,2.0,0.5,0.881373587019543,1.3169578969248166,0.5493061443340548);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-lm','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('asinh','std::asinh(NotNumber{})'),('acosh','std::acosh(NotNumber{})'),('atanh','std::atanh(NotNumber{})')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int n=3;(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'no viable function for the call' in r.stderr,(name,r.stderr)
        print('NATIVE_SDK_CMATH_INVERSE_HYPERBOLIC_PASS')
if __name__=='__main__':
    main()
