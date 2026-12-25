#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Dependency rules for module grammar with attribute-specifier-seq."""
from pathlib import Path
import argparse,json,subprocess,tempfile
p=argparse.ArgumentParser();p.add_argument('--compiler',required=True,type=Path);a=p.parse_args()
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp);src=root/'owner.cpp'
    def scan(text,valid=True):
        src.write_text(text);report=root/'owner.ddi'
        if report.exists():report.unlink()
        cmd=[a.compiler.resolve(),'--backend=native','-std=c++23','-E','-MD','-MF','owner.d','-fdeps-format=p1689r5','-fdeps-file=owner.ddi','-fdeps-target=owner.o',src,'-o','owner.ii']
        r=subprocess.run(cmd,cwd=root,text=True,capture_output=True,timeout=30)
        assert (r.returncode==0)==valid,(r.stdout,r.stderr,text)
        if not valid:
            assert not report.exists();return
        return json.loads(report.read_text())['rules'][0]
    result=scan('export module sample [[vendor::tag]] [[vendor::shape((1+2), [1])]];\nexport import :part [[vendor::tag]];\nimport helper [[vendor::tag]];\n')
    assert result['provides']==[{'logical-name':'sample','is-interface':True}],result
    assert {x['logical-name'] for x in result['requires']}=={'sample:part','helper'}
    scan('export module sample [[vendor::tag];\n',False)
    scan('export module sample;\nimport helper [[vendor::tag(])]];\n',False)
    print('named module attributes: actual provider and two imports, two malformed rejections PASS')
