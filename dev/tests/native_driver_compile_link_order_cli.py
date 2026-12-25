# SPDX-License-Identifier: Apache-2.0
"""Actual P0.1 native object/link/run and ordered local archives."""
import argparse
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--ar',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        def run(*flags,ok=True):
            r=subprocess.run(profile+list(flags),cwd=d,capture_output=True,text=True,timeout=40)
            assert (r.returncode==0)==ok,(flags,r.returncode,r.stdout,r.stderr)
            return r
        def compile(name,source):
            (d/(name+'.cpp')).write_text(source)
            run('-c',name+'.cpp','-o',name+'.o')
            b=(d/(name+'.o')).read_bytes()
            assert b[:6]==b'\x7fELF\x02\x01' and b[16:18]==b'\x01\x00',name
        def verify(name, code):
            app=d/name
            b=app.read_bytes()
            assert b[:6]==b'\x7fELF\x02\x01' and b[16:18] in (b'\x02\x00',b'\x03\x00')
            r=subprocess.run([str(app)],cwd=d,capture_output=True,text=True,timeout=10)
            assert (r.returncode,r.stdout,r.stderr)==(code,'',''),(name,r)
        compile('good','int main() { return 42; }\n')
        # P0.1 exact ordinary driver link of a previously compiled native object.
        run('good.o','-o','app')
        verify('app',42)
        print('NATIVE_DRIVER_P0_1_OBJECT_LINK_RUN_PASS',flush=True)
        # All archive members are genuine CXC objects. Host ar merely packages them.
        compile('root','extern "C" int first(int); int main() { return first(10); }\n')
        compile('first','extern "C" int second(int); extern "C" int first(int x) { return second(x+1); }\n')
        compile('second','extern "C" int second(int x) { return x*3+9; }\n')
        for name in ('first','second'):
            ar=d/('lib'+name+'.a')
            subprocess.run([str(a.ar.resolve()),'rcs',str(ar),str(d/(name+'.o'))],check=True,timeout=10)
            assert ar.read_bytes().startswith(b'!<arch>\n'),name
        # Normal host-link route selected by CXC forwards actual -L/-l order.
        run('root.o','-L.','-lfirst','-lsecond','-o','ordered')
        verify('ordered',42)
        bad=run('root.o','-L.','-lsecond','-lfirst','-o','bad-order',ok=False)
        assert 'second' in bad.stderr and not (d/'bad-order').exists(),bad.stderr
        print('NATIVE_DRIVER_HOST_LINK_ORDER_PASS',flush=True)
        # Internal native linker receives explicitly ordered archive paths because
        # its Linux -l search intentionally does not select .a files.
        run('--internal-link','root.o','libfirst.a','libsecond.a','-o','native-ordered')
        verify('native-ordered',42)
        bad=run('--internal-link','root.o','libsecond.a','libfirst.a','-o','native-bad-order',ok=False)
        assert 'second' in bad.stderr and not (d/'native-bad-order').exists(),bad.stderr
        print('NATIVE_DRIVER_INTERNAL_LINK_ORDER_PASS',flush=True)
if __name__=='__main__':
    main()
