#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Native Linux wait-status arithmetic from the actual runtime helper; no process launch."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=True)
dev=Path(__file__).resolve().parent.parent
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23','--sysroot='+str(root/'sysroot'),'-O0']
include=dev.parent/'sdk/runtime/include'
seen={}
def run(name,args,rc=0):
    start=time.monotonic_ns();r=subprocess.run(list(map(str,args)),cwd=d,capture_output=True,timeout=30)
    seen[name]={'rc':r.returncode,'elapsedNs':time.monotonic_ns()-start}
    (d/(name+'.stdout')).write_bytes(r.stdout);(d/(name+'.stderr')).write_bytes(r.stderr)
    assert r.returncode==rc,(name,r.returncode,r.stderr)
def compile(name,src,rc=0):
    obj=d/(name+'.obj');proof=d/(name+'.safety.jsonl')
    run(name,[*base,'-I',include,'--strict','--safety-report='+str(proof),'-c',src,'-o',obj],rc)
    rows=[json.loads(x) for x in proof.read_text().splitlines()];seen[name]['report']=rows
    return obj,next(x for x in rows if x['kind']=='summary'),rows
obj,s,rows=compile('actual-wait-status',dev/'tests/fixtures/native_linux_wait_status/main.cpp')
assert s['accepted'] and all(s[k] for k in ('validatedLowIR','validatedABI','validatedMachine','validatedObject')) and s['objectBytes']==obj.stat().st_size
assert s['integerRuleChecks']==s['integerRuleProved']==4 and s['selectedCallChecks']==11,s
exe=d/'actual-wait-status';facts=d/'link.json'
run('link',[*base,'--linker=cxclinker','--link-facts',facts,obj,'-o',exe]);proof=json.loads(facts.read_text())['proof'];seen['link']['proof']=proof
assert proof['accepted'] and proof['validatedImage'];run('target',[exe],42)
for name,body in [
 ('dynamic-mask','const int signal=status & mask; return 128+signal;'),
 ('negative-mask','const int signal=status & -1; return 128+signal;'),
 ('unsafe-add','const int signal=status & 127; return 2147483647+signal;'),
 ('wrong-bit-op','const int signal=status | 127; return 128+signal;'),
 ('unrelated-value','const int signal=status & 127; return 128+mask;')]:
    src=d/(name+'.cpp');src.write_text('int decode(int status,int mask){'+body+'}\nint main(){return decode(42,17)==42?42:1;}\n')
    rejected,s,rows=compile(name,src,1);assert not s['accepted'] and not rejected.exists()
    assert any(r.get('code')=='CX3008' and r.get('unsupported') is True and 'signed integer range safety is unproved' in r.get('message','') for r in rows),(name,rows)
(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
print('Native actual Linux wait status Strict compile/link/run and five mask refusals PASS')
