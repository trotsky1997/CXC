#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual dependency scan before BMI, then real GNU compile/link/run of producer."""
import argparse,json,subprocess,tempfile
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--compiler',required=True,type=Path);p.add_argument('--gnu',default='g++');a=p.parse_args()
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    def put(name,text):(root/name).write_text(text)
    def run(exe,*flags,ok=True):
        r=subprocess.run([exe,*flags],cwd=root,text=True,capture_output=True,timeout=45)
        assert (r.returncode==0)==ok,(flags,r.stderr,r.stdout);return r
    put('base.cpp','export module base;\nexport struct Foreign { int value; };\n')
    put('api.cpp','export module example;\nimport base;\nexport Foreign make(){return Foreign{42};}\n')
    put('user.cpp','import example;\nint main(){return make().value==42?0:1;}\n')
    result=run(a.compiler.resolve(),'--backend=native','-std=c++23','-E','-MD','-MF','api.d','-fdeps-format=p1689r5','-fdeps-file=api.ddi','-fdeps-target=api.o','api.cpp','-o','api.ii')
    rule=json.loads((root/'api.ddi').read_text())['rules'][0]
    assert rule['provides']==[{'logical-name':'example','is-interface':True}]
    assert rule['requires']==[{'logical-name':'base'}] and not (root/'gcm.cache').exists()
    for name in ('base','api','user'):
        run(a.gnu,'-std=c++23','-fmodules-ts','-c',name+'.cpp','-o',name+'.o')
    run(a.gnu,'base.o','api.o','user.o','-o','program')
    run(root/'program')
    print('native provider scan before BMI for imported Foreign declaration, actual GNU compiled/linked/run fixture PASS')
