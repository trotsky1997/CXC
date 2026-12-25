# SPDX-License-Identifier: Apache-2.0
"""Native resource probes and clean scan's actual selected module dependency."""
import argparse, json, os, subprocess, tempfile
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--compiler',required=True,type=Path);a=p.parse_args()
exe=a.compiler.resolve()
with tempfile.TemporaryDirectory() as directory:
    root=Path(directory)
    def write(name,text):
        path=root/name;path.parent.mkdir(exist_ok=True,parents=True);path.write_text(text)
    def run(*args, executable=exe, ok=True):
        result=subprocess.run([executable,*args],cwd=root,text=True,capture_output=True,timeout=30)
        assert (result.returncode==0)==ok,(args,result.stdout,result.stderr)
        return result
    flags=['--backend=native','-std=c++23','-Ifirst','-Isecond','-isystem','system']
    write('probe.cpp','#if __has_include(<checked.h>)\nstatic_assert(true);\n#else\n#error missing\n#endif\n#if !__has_include(<sys.h>)\n#error missing system\n#endif\n#include <outer.h>\nint main(){return 0;}\n')
    write('first/checked.h','#error must not be read as included\n')
    write('first/outer.h','#if !__has_include_next(<other.h>)\n#error missing next\n#endif\n')
    write('first/other.h','#error decoy\n');write('second/other.h','#error probe only\n')
    write('system/sys.h','#error probe only\n')
    def dep(raw):
        return set(raw.replace('\\\n',' ').split(':',1)[1].split())
    all_deps=dep(run(*flags,'-M','probe.cpp').stdout)
    assert all_deps=={'probe.cpp','first/checked.h','first/outer.h','second/other.h','system/sys.h'},all_deps
    users=dep(run(*flags,'-MM','probe.cpp').stdout)
    assert users==all_deps-{'system/sys.h'},users
    run(*flags,'-MMD','-MF','probe.d','-c','probe.cpp','-o','probe.o')
    assert dep((root/'probe.d').read_text())==users and (root/'probe.o').read_bytes()[:4]==b'\x7fELF'
    write('owner.cpp','export module demo;\n#if __has_include(<checked.h>)\nimport selected;\n#else\nimport fallback;\n#endif\n')
    def scan(name, edge, presence):
        run(*flags,'-E','-MD','-MF',name+'.d','-fdeps-format=p1689r5','-fdeps-file='+name+'.ddi','-fdeps-target='+name+'.o','owner.cpp','-o',name+'.ii')
        rule=json.loads((root/(name+'.ddi')).read_text())['rules'][0]
        assert rule['provides']==[{'logical-name':'demo','is-interface':True}]
        assert rule['requires']==[{'logical-name':edge}],rule
        assert ('first/checked.h' in dep((root/(name+'.d')).read_text()))==presence
        assert ('import '+edge) in ' '.join((root/(name+'.ii')).read_text().split())
    scan('before','selected',True)
    # Make reads the actual sidefile: selected probe newer than object forces
    # its target dirty even though checked.h was never included.
    os.utime(root/'probe.o',(1000000000,1000000000))
    for f in ('probe.cpp','first/outer.h','second/other.h'):
        os.utime(root/f,(900000000,900000000))
    os.utime(root/'first/checked.h',(1100000000,1100000000))
    write('Makefile','include probe.d\nprobe.o: ; @:\n')
    make=run('-rR','-q','probe.o',executable='make',ok=False)
    assert make.returncode==1,(make.returncode,make.stderr)
    (root/'first/checked.h').unlink()
    scan('after','fallback',False)
    print('native __has_include and next dependency selected, system split, ELF, real Make dirty, P1689 selected->fallback PASS')
