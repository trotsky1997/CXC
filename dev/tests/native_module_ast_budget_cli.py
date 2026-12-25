#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Real module AST structural order and resource rejection/publication guards."""
import argparse,re,subprocess,tempfile
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--compiler',required=True,type=Path);a=p.parse_args()
cx=a.compiler.resolve()
with tempfile.TemporaryDirectory() as t:
    root=Path(t);src=root/'unit.cppm';target=root/'ast.txt'
    def run(source,expected=None,line=None):
        src.write_text(source)
        target.write_bytes(b'previous successful AST\n')
        r=subprocess.run([cx,'emit','ast','--backend=native','-std=c++23','-pedantic-errors',src,'-o',target],cwd=root,text=True,capture_output=True,timeout=80)
        if expected is None:
            assert r.returncode==0,(r.stdout,r.stderr)
            return target.read_text()
        assert r.returncode!=0,(expected,r.stdout,r.stderr)
        assert target.read_bytes()==b'previous successful AST\n',(expected,'previous output destroyed')
        assert expected in r.stderr,(expected,r.stderr[:500])
        if line is not None:
            assert re.search(r'unit\.cppm:'+str(line)+r':\d+:',r.stderr),r.stderr[:500]
        target.unlink()
        r2=subprocess.run([cx,'emit','ast','--backend=native','-std=c++23','-pedantic-errors',src,'-o',target],cwd=root,text=True,capture_output=True,timeout=80)
        assert r2.returncode!=0 and not target.exists(),(expected,r2.stderr,'failed output published')
    ordered=run('import first;\nint middle;\nimport second;\n')
    assert ordered.index('module-import first')<ordered.index('identifier middle')<ordered.index('module-import second')
    for source,message in [('module demo;\nexport int x;\n','export requires module interface purview'),
                           ('module demo;\nexport import dep;\n','import or export is outside the permitted module prefix'),
                           ('import dep;\nexport {int x;}\n','export requires module interface purview')]:
        run(source,message,2)
    prefix='export module budget;\n'
    exact=run(prefix+'import dep;\n'*4096)
    assert exact.count('module-import dep')==4096
    run(prefix+'import dep;\n'*4097,'module AST entry budget exceeded',4098)
    run('export module '+'x'*4097+';\n','module name spelling budget exceeded',1)
    run('export module budget [[vendor::tag("'+'x'*65537+'")]];\n','module attribute spelling budget exceeded',1)
    run(prefix+('import dep [[vendor::tag("'+'x'*60000+'")]];\n')*18,'module AST metadata spelling budget exceeded',19)
    print('module AST exact order, 4096 imports, 7 structural/resource rejects with real locations/no new output/preserved previous output PASS')
