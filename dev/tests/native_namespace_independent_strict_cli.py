#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Real scoped Native Strict gate, object-only link and no execution of rejected inputs."""
import argparse,json,subprocess,tempfile
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--compiler',required=True,type=Path)
a=p.parse_args()
cx=a.compiler.resolve(strict=True)
fixture=Path(__file__).resolve().parent/'fixtures/s02_native_namespace'
with tempfile.TemporaryDirectory() as t:
    root=Path(t)
    def strict(label,file,compile_object):
        report=root/(label+'.jsonl');obj=root/(label+'.o')
        mode=['-c','-o',obj] if compile_object else ['-fsyntax-only']
        args=[cx,'--backend=native','--compile-device=cpu','-std=c++23','--strict','--safety-report='+str(report),*mode,fixture/file]
        result=subprocess.run(args,cwd=root,text=True,capture_output=True,timeout=60)
        assert report.is_file(),(label,result.returncode,result.stdout,result.stderr,'missing native report')
        events=[json.loads(l) for l in report.read_text().splitlines()]
        print(json.dumps({'test':label,'exit':result.returncode,'events':events,'stderr':result.stderr}),flush=True)
        policy,summary=events[0],events[-1]
        assert policy['kind']=='policy' and policy['mode']==1 and policy['backend']=='native' and policy['frontend']=='CXCfronted',policy
        assert policy['scope']=='native-scalar-scope-v1' and policy['fullStrict'] is False,policy
        assert summary['kind']=='summary',events
        return result,obj,events,summary
    good,obj,events,summary=strict('good','scalar_strict.cpp',True)
    assert good.returncode==0 and obj.read_bytes()[:4]==b'\x7fELF',(good.stderr,events)
    assert summary['functions']>=1 and summary['errors']==0 and summary['unsafe']==0,summary
    assert not any(row['kind']=='diagnostic' for row in events),events
    executable=root/'strict_user'
    subprocess.run([cx,'--backend=native','--compile-device=cpu','--linker=cxclinker',obj,'-o',executable],cwd=root,check=True)
    result=subprocess.run([executable],cwd=root,capture_output=True,timeout=10)
    assert result.returncode==42,(result.returncode,result.stderr)
    bad,obj,events,summary=strict('bad','uninitialized.cpp',True)
    assert bad.returncode!=0 and not obj.exists() and summary['errors']>=1,(bad.stderr,events)
    assert any(row.get('kind')=='diagnostic' and row.get('code')=='CXN1003' and
               Path(row.get('file','')).name=='uninitialized.cpp' and row.get('line')==6 and row.get('column')==12
               and row.get('unsupported') is False for row in events),events
    unsupported,obj,events,summary=strict('aggregate','positive.cpp',False)
    assert unsupported.returncode!=0 and not obj.exists() and summary['errors']>=1,events
    assert any(row.get('kind')=='diagnostic' and row.get('code')=='CXN0001' and row.get('unsupported') is True for row in events),events
    assert not (root/'bad').exists() and not (root/'aggregate').exists()
    print('Native scoped Strict scalar ELF/cxclinker/run42, precise uninitialized CXN1003 and aggregate unknown CXN0001 fail-closed PASS')
