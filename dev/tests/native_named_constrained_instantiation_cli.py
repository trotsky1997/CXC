# SPDX-License-Identifier: Apache-2.0
"""Named explicit constrained member instantiation and extern suppression."""
import argparse
import re
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux','-std=c++20']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        disjoint=d/'disjoint.cpp'
        disjoint.write_text("""
extern "C" void yes();extern "C" void no();
template<bool B> struct X {
    void f() requires B {yes();}
    void f() requires (!B) {no();}
};
template<bool B> struct R {
    void f() requires (!B) {no();}
    void f() requires B {yes();}
};
template void X<false>::f();
template void X<true>::f();
template void R<false>::f();
template void R<true>::f();
""",encoding='ascii')
        ir=d/'disjoint.lowir'
        r=subprocess.run([profile[0], "emit", "lowir", *profile[1:], str(disjoint), '-o', str(ir)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        text=ir.read_text()
        blocks=re.findall(r'^function @([^\s(]+)\([^\n]*\n(.*?)^}',text,re.MULTILINE|re.DOTALL)
        for cls in ('X','R'):
            for b,expected,forbidden in [('true','yes','no'),('false','no','yes')]:
                bodies=[body for name,body in blocks if name.startswith(f'{cls}_{b}___f')]
                assert len(bodies)==1 and f'call void @{expected}()' in bodies[0] and f'call void @{forbidden}()' not in bodies[0],(cls,b,text)
        common="""
template<bool B> struct Named {int f() requires B;};
template<bool B> int Named<B>::f() requires B {return 7;}
"""
        provider=d/'provider.cpp'
        provider.write_text(common+'template int Named<true>::f();\n',encoding='ascii')
        consumer=d/'consumer.cpp'
        consumer.write_text(common+'extern template int Named<true>::f();\n'
                            'extern "C" int use(){Named<true> n;return n.f();}\n',encoding='ascii')
        for source in (provider,consumer):
            out=source.with_suffix('.lowir')
            r=subprocess.run([profile[0], "emit", "lowir", *profile[1:], str(source), '-o', str(out)],capture_output=True,text=True,timeout=120)
            assert r.returncode==0,r.stderr
            lines=out.read_text().splitlines()
            assert any(line.startswith('function @') and 'Named_true___f' in line for line in lines)==(source==provider),lines
            if source==consumer:
                assert any(line.startswith('declare function @') and 'Named_true___f' in line for line in lines),lines
            subprocess.run(profile+['-c',str(source),'-o',str(source.with_suffix('.o'))],check=True,timeout=120)
        host=d/'host.cpp'
        host.write_text('extern "C" int use();\nint main(){return use()==7?0:1;}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(host),str(provider.with_suffix('.o')),
                        str(consumer.with_suffix('.o')),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,directive in [('definition','template'),('extern','extern template')]:
            bad=d/(name+'.cpp')
            bad.write_text(common+directive+' int Named<false>::f();\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "lowir", *profile[1:], str(bad), '-o', str(d/(name+'.lowir'))],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'unsatisfied member constraints' in r.stderr,(name,r.stderr)
        # Scope boundary, not a claim the source is ill-formed: do not
        # silently emit an arbitrary overload when several satisfy.
        unsupported=d/'multiple.cpp'
        unsupported.write_text('template<bool B> struct S {void f(){} void f() requires B {}};'
                               'template void S<true>::f();\n',encoding='ascii')
        r=subprocess.run([profile[0], "emit", "lowir", *profile[1:], str(unsupported), '-o', str(d/'multiple.lowir')],
                         capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and 'multiple satisfied constrained members is unsupported' in r.stderr,r.stderr

if __name__=='__main__':
    main()
