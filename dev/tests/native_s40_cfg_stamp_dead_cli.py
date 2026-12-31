#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exact production CFG stamp reset/dead-byte search; ordinary original input closure."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--compiler',type=Path,required=True)
p.add_argument('--directory',type=Path,required=True)
p.add_argument('--prior-receipt',type=Path,required=True)
a=p.parse_args()
driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
root=Path(__file__).resolve().parents[2];src=root/'dev/tests/fixtures/native_cfg_stamp_dead/main.cpp'
helper=(root/'dev/src/support/cfg_stamp_dead.h').resolve(strict=True)
base=[str(driver),'--backend=native','--target=linux','--compile-device=cpu','-std=c++23','--sysroot='+str(sdk/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding','-O0','-nostdinc','-nostdinc++']
actions={};started=time.monotonic_ns()
def run(name,cmd,expected,events='execve,execveat,connect',cwd=None):
    t=time.monotonic_ns();trace=d/(name+'.trace')
    r=subprocess.run(['/usr/bin/strace','-f','-qq','-s','16384','-e','trace='+events,'-o',str(trace),*map(os.fspath,cmd)],cwd=cwd or d,capture_output=True,timeout=120)
    raw=trace.read_text();executed=re.findall(r'execve\("([^"]+)"',raw)
    (d/(name+'.stdout')).write_bytes(r.stdout);(d/(name+'.stderr')).write_bytes(r.stderr);(d/(name+'.exit')).write_text(str(r.returncode))
    actions[name]={'argv':list(map(os.fspath,cmd)),'rc':r.returncode,'elapsedNs':time.monotonic_ns()-t,'actualExecves':executed,'traceBytes':trace.stat().st_size}
    (d/'partial-observation.json').write_text(json.dumps(actions,indent=2)+'\n')
    assert executed==[os.fspath(cmd[0])] and 'execveat(' not in raw and 'connect(' not in raw
    assert r.returncode==expected,(name,r.returncode,r.stderr)
    return r,raw
obj=d/'stamp.obj';deps=d/'dependencies.json';typed=d/'typed.json'
run('ordinary',[*base,'--dependency-facts='+str(deps),'--typed-facts='+str(typed),'-c',src,'-o',obj],0)
dep=json.loads(deps.read_text());facts=json.loads(typed.read_text())
actual={Path(row['path']).resolve(strict=True) for row in dep['inputs']}
assert dep['accepted'] and dep['complete'] and dep['cacheable'] and dep['objectBytes']==obj.stat().st_size
assert facts['accepted'] and helper in actual and src.resolve() in actual
assert all(x in {helper,src.resolve()} or x.is_relative_to(sdk/'sysroot') for x in actual)
assert obj.read_bytes()[:6]==b'\x7fELF\x02\x01'
exe=d/'stamp.app';link=d/'link.json'
run('internal-link',[*base,'--linker=cxclinker','--link-facts',link,obj,'-o',exe],0)
proof=json.loads(link.read_text())['proof']
assert proof['accepted'] and proof['validatedImage'] and proof['executableBytes']==exe.stat().st_size
r,raw=run('target',[exe],42,'execve,execveat,connect,mmap,munmap,brk')
assert not r.stdout and not r.stderr
active={};maps=releases=0
for line in raw.splitlines():
    m=re.search(r'mmap\(NULL, (\d+), .*MAP_ANONYMOUS.*\)\s+= (0x[0-9a-f]+)',line)
    if m:
        size,address=int(m.group(1)),m.group(2);assert address not in active;active[address]=size;maps+=1
    m=re.search(r'munmap\((0x[0-9a-f]+), (\d+)\)\s+= 0',line)
    if m:
        address,size=m.group(1),int(m.group(2));assert active.pop(address)==size;releases+=1
assert maps==releases and maps>0 and not active and 'brk(' not in raw
strict=d/'strict.obj';report=d/'strict.safety.jsonl'
run('strict',[*base,'--strict','--safety-report='+str(report),'-c',src,'-o',strict],1)
rows=[json.loads(x) for x in report.read_text().splitlines()]
summary=next(x for x in rows if x['kind']=='summary')
assert not summary['accepted'] and not strict.exists() and any(x.get('code')=='CXN0001' for x in rows)
# Actual original ordinary compile-only on genuine previous required source
# command, removing only Strict admission/report and replacing output paths.
prior=json.loads(a.prior_receipt.resolve(strict=True).read_text())
row=next(x for x in prior['actions'] if x['row']['id']=='opt/cfg_cleanup')
assert row['rc']==1 and row['argv'][0]==str(driver) and '--strict' in row['argv']
original=(root/'dev/src/opt/cfg_cleanup.cpp').resolve(strict=True)
assert str(original) in row['argv'] and Path(row['cwd']).resolve(strict=True)==root/'dev'
original_obj=d/'original.obj';original_deps=d/'original.dependencies.json';original_diag=d/'original.diagnostics.json'
cmd=[]
for arg in row['argv']:
    if arg=='--strict' or arg.startswith('--safety-report='):continue
    if arg.startswith('--dependency-facts='):arg='--dependency-facts='+str(original_deps)
    elif arg.startswith('--diagnostic-facts='):arg='--diagnostic-facts='+str(original_diag)
    elif arg.endswith('/unit.obj'):arg=str(original_obj)
    cmd.append(arg)
assert cmd[-1]==str(original_obj)
run('original-ordinary',cmd,0,cwd=root/'dev')
orig=json.loads(original_deps.read_text());ids={Path(r['path']).resolve(strict=True) for r in orig['inputs']}
assert orig['accepted'] and orig['complete'] and orig['objectBytes']==original_obj.stat().st_size
assert original in ids and helper in ids
assert not any(p.name in ('algorithm','algorithm_primitives.hpp') for p in ids)
original_observed={'objectBytes':original_obj.stat().st_size,'physicalInputs':len(ids),'physicalInputBytes':sum(p.stat().st_size for p in ids),'excludedAlgorithm':True}
o={'scope':'native-cfg-stamp-and-dead-byte','actualActions':actions,'objectBytes':obj.stat().st_size,'actualInputs':len(actual),'actualInputBytes':sum(x.stat().st_size for x in actual),'link':proof,'targetCheckedWork':{'emptyWritesAndReads':0,'resetWrites':2048,'absentReads':1024,'firstMatchReads':1,'middleMatchReads':512,'lastMatchReads':1024,'actualStorageIdentityPreserved':True,'actualOwnerMaps':maps,'actualOwnerReleases':releases,'actualTargetExit':42},'strictAccepted':False,'originalOrdinary':original_observed,'elapsedNs':time.monotonic_ns()-started}
(d/'observation.json').write_text(json.dumps(o,indent=2)+'\n')
print(json.dumps(o))
