#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Matching Strict frontend: safe nested namespace user program + rejected lifetime escape."""
import argparse,json,subprocess,tempfile
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--compiler',required=True,type=Path)
p.add_argument('--driver',choices=('cxc','gnu'),default='cxc')
p.add_argument('--work',required=True,type=Path)
p.add_argument('--executor',type=Path)
a=p.parse_args()
fixture=Path(__file__).resolve().parent/'fixtures/s02_module_strict'
bad_line=next(i for i,line in enumerate((fixture/'escape.cpp').read_text().splitlines(),1) if 'expected strict lifetime diagnostic' in line)
with tempfile.TemporaryDirectory(dir=a.work.resolve(strict=True)) as t:
    work=Path(t);exe=a.compiler.resolve(strict=True)
    def strict(file,label,link=False):
        report=work/(label+'.jsonl')
        flags=['--backend=gcc','-std=c++29','--strict','--safety-report='+str(report)] if a.driver=='cxc' else ['-std=c++29','-fcx-safety=strict','-fcx-safety-report='+str(report)]
        flags += ['-o',str(work/'positive')] if link else ['-fsyntax-only']
        r=subprocess.run([exe,*flags,fixture/file],cwd=work,text=True,capture_output=True,timeout=90)
        assert report.is_file(),(r.returncode,r.stderr)
        events=[json.loads(line) for line in report.read_text().splitlines()]
        print(json.dumps({'case':label,'exit':r.returncode,'stderr':r.stderr,'events':events}),flush=True)
        assert events[0]['kind']=='policy' and events[0]['version']==1 and events[0]['mode']==1 and events[0]['portable'] is False
        assert events[-1]['kind']=='summary'
        if link: assert events[-1]['functions']>=1
        return r,events
    good,events=strict('positive.cpp','positive',True)
    assert good.returncode==0 and events[-1]['errors']==0 and events[-1]['unsafe']==0 and not any(x['kind']=='diagnostic' for x in events)
    cmd=[work/'positive']
    if a.executor:cmd.insert(0,a.executor.resolve(strict=True))
    r=subprocess.run(cmd,cwd=work,capture_output=True,text=True,timeout=20)
    assert r.returncode==0,(r.returncode,r.stderr)
    bad,events=strict('escape.cpp','escape')
    assert bad.returncode and events[-1]['errors']>=1
    assert any(x.get('kind')=='diagnostic' and x.get('code')=='CX2004' and x.get('severity')=='error' and Path(x.get('use',{}).get('file','')).name=='escape.cpp' and x.get('use',{}).get('line')==bad_line for x in events),events
    assert not (work/'escape').exists() and not list(work.glob('*.o'))
    print('matching Strict actual nested namespace safe linked/run and precise CX2004 lifetime reject PASS')
