#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
fixtures=Path(__file__).resolve().parent/'fixtures/native_static_assert_context'
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23','--sysroot='+str(root/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding','-fno-exceptions','-nostdinc','-nostdinc++','-O0']
seen={}
def save():(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
for name,line,note in [('bool',4,'selected::Rejected<bool>'),('class',5,'selected::Rejected<model::Payload>'),('unavailable',4,'qualified arguments unavailable'),('nontemplate',2,None),('valid',0,None)]:
    diag=d/(name+'.diagnostics.json');obj=d/(name+'.obj');src=fixtures/(name+'.cpp')
    argv=list(map(str,[*base,'--diagnostic-facts='+str(diag),'-c',src,'-o',obj]))
    t=time.monotonic_ns();v=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={'argv':argv,'rc':v.returncode,'elapsedNs':time.monotonic_ns()-t}
    (d/(name+'.stdout')).write_bytes(v.stdout);(d/(name+'.stderr')).write_bytes(v.stderr);save()
    expected=0 if name=='valid' else 1
    assert v.returncode==expected,(name,v.returncode,v.stderr)
    report=json.loads(diag.read_text());seen[name]['diagnostics']=report;save()
    assert report['complete'] and report['accepted']==(not expected),report
    rows=report['diagnostics']
    if not expected:
        assert obj.exists() and not rows,report
        continue
    assert not obj.exists() and len(rows)==(2 if note else 1),report
    primary=rows[0]
    assert primary['severity']=='error' and primary['stage']=='semantic' and primary['message']=='static assertion failed',primary
    assert primary['location']['line']==line and primary['location']['column']==(1 if name=='nontemplate' else 5),primary
    assert Path(primary['location']['file']).resolve()==src.resolve()
    assert primary['range']['source']=='written-token' and primary['range']['start']==primary['location'],primary
    if note:
        context=rows[1]
        assert context['severity']=='note' and context['stage']=='semantic' and context['message']=='in class template instantiation: '+note,context
        assert context['location']==primary['location'] and context['range']==primary['range'],context
        assert ('NOTE: ' in v.stderr.decode() and note in v.stderr.decode()),v.stderr
    else:assert b'NOTE: ' not in v.stderr,v.stderr
print('Actual class static assertion diagnostics preserved with bounded selected instantiation note.')
