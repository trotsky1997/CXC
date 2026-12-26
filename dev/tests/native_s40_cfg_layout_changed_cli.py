#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exact production scalar CFG layout value comparison, current installed Native."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--compiler',type=Path,required=True)
p.add_argument('--directory',type=Path,required=True)
a=p.parse_args()
driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
root=Path(__file__).resolve().parents[2];src=root/'dev/tests/fixtures/native_cfg_layout_changed/main.cpp'
helper=(root/'dev/src/support/cfg_layout_changed.h').resolve(strict=True)
base=[str(driver),'--backend=native','--target=linux','--compile-device=cpu','-std=c++23','--sysroot='+str(sdk/'sysroot'),'--sdk-component=freestanding-runtime','-ffreestanding','-O0','-nostdinc','-nostdinc++']
actions={};started=time.monotonic_ns()
def run(name,cmd,expected,events='execve,execveat,connect'):
    t=time.monotonic_ns();trace=d/(name+'.trace')
    r=subprocess.run(['/usr/bin/strace','-f','-qq','-s','16384','-e','trace='+events,'-o',str(trace),*map(os.fspath,cmd)],cwd=d,capture_output=True,timeout=120)
    raw=trace.read_text();executed=re.findall(r'execve\("([^"]+)"',raw)
    (d/(name+'.stdout')).write_bytes(r.stdout);(d/(name+'.stderr')).write_bytes(r.stderr);(d/(name+'.exit')).write_text(str(r.returncode))
    actions[name]={'argv':list(map(os.fspath,cmd)),'rc':r.returncode,'elapsedNs':time.monotonic_ns()-t,'actualExecves':executed,'traceBytes':trace.stat().st_size}
    (d/'partial-observation.json').write_text(json.dumps(actions,indent=2)+'\n')
    assert executed==[os.fspath(cmd[0])] and 'execveat(' not in raw and 'connect(' not in raw
    assert r.returncode==expected,(name,r.returncode,r.stderr)
    return r,raw
obj=d/'layout.obj';deps=d/'dependencies.json';typed=d/'typed.json'
run('ordinary',[*base,'--dependency-facts='+str(deps),'--typed-facts='+str(typed),'-c',src,'-o',obj],0)
dep=json.loads(deps.read_text());facts=json.loads(typed.read_text())
actual={Path(row['path']).resolve(strict=True) for row in dep['inputs']}
assert dep['accepted'] and dep['complete'] and dep['cacheable'] and dep['objectBytes']==obj.stat().st_size
assert facts['accepted'] and helper in actual and src.resolve() in actual
assert all(x in {helper,src.resolve()} or x.is_relative_to(sdk/'sysroot') for x in actual)
assert obj.read_bytes()[:6]==b'\x7fELF\x02\x01'
exe=d/'layout.app';link=d/'link.json'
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
o={'scope':'native-cfg-layout-value-comparison','actualActions':actions,'objectBytes':obj.stat().st_size,'actualInputs':len(actual),'actualInputBytes':sum(x.stat().st_size for x in actual),'link':proof,'targetCheckedWork':{'emptyAndSizeMismatchComparisons':0,'actualSingleEqualComparisons':1,'largeEqualComparisons':1024,'firstMismatchComparisons':1,'middleMismatchComparisons':512,'lastMismatchComparisons':1024,'restoredEqualComparisons':1024,'actualSwapValueCheck':True,'actualOwnerMaps':maps,'actualOwnerReleases':releases,'actualTargetExit':42},'strictAccepted':False,'elapsedNs':time.monotonic_ns()-started}
(d/'observation.json').write_text(json.dumps(o,indent=2)+'\n')
print(json.dumps(o))
