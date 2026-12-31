#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual input plan range-end helper, nonallocating scalar boundary."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--directory',type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=True)
dev=Path(__file__).resolve().parent.parent
base=[root/'bin/cxc','--backend=native','--target=linux','--compile-device=cpu','-std=c++23','--sysroot='+str(root/'sysroot'),'-O0']
seen={}
def run(name,args,rc=0):
    start=time.monotonic_ns();r=subprocess.run(list(map(str,args)),cwd=d,capture_output=True,timeout=30)
    seen[name]={'rc':r.returncode,'elapsedNs':time.monotonic_ns()-start}
    (d/(name+'.stdout')).write_bytes(r.stdout);(d/(name+'.stderr')).write_bytes(r.stderr)
    assert r.returncode==rc,(name,r.returncode,r.stderr)
def compile(name,src,rc=0):
    obj=d/(name+'.obj');proof=d/(name+'.safety.jsonl')
    run(name,[*base,'-I',dev/'src','--strict','--safety-report='+str(proof),'-c',src,'-o',obj],rc)
    rows=[json.loads(x) for x in proof.read_text().splitlines()];seen[name]['report']=rows
    return obj,next(x for x in rows if x['kind']=='summary'),rows
obj,s,rows=compile('actual-input-range-end',dev/'tests/fixtures/native_checked_input_range_end/main.cpp')
assert s['accepted'] and all(s[k] for k in ('validatedLowIR','validatedABI','validatedMachine','validatedObject')) and s['objectBytes']==obj.stat().st_size
for k,n in {'wideRangeAdditionChecks':1,'wideRangeLowirAdditions':1,'wideRangeGuardEdges':3,'wideAdditionChecks':0,'wideComparisonChecks':15,'wideLowirComparisons':15,'wideSubtractionChecks':1,'wideLowirSubtractions':1}.items():assert s[k]==n,(k,s)
exe=d/'actual-input-range-end';facts=d/'link.json'
run('link',[*base,'--linker=cxclinker','--link-facts',facts,obj,'-o',exe]);proof=json.loads(facts.read_text())['proof'];seen['link']['proof']=proof
assert proof['accepted'] and proof['validatedImage'];run('target',[exe],42)
for name,body in [
 ('unguarded','return offset+count;'),
 ('zero-allowed','if(offset>total||count>total-offset)return 0ul;return offset+count;'),
 ('wrong-first-edge','if(offset==0ul||offset<=total||count>total-offset)return 0ul;return offset+count;'),
 ('wrong-residual-edge','if(offset==0ul||offset>total||count<=total-offset)return 0ul;return offset+count;'),
 ('wrong-complement','if(offset==0ul||offset>total||count>total-count)return 0ul;return offset+count;'),
 ('wrong-add-operands','if(offset==0ul||offset>total||count>total-offset)return 0ul;return total+count;'),
 ('merged','if(offset!=0ul&&offset<=total&&count<=total-offset){} return offset+count;')]:
    src=d/(name+'.cpp');src.write_text('unsigned long range(unsigned long total,unsigned long offset,unsigned long count){'+body+'}\nint main(){return range(8ul,2ul,3ul)==5ul?42:1;}\n')
    rejected,s,rows=compile(name,src,1);assert not s['accepted'] and not rejected.exists()
    assert any(r.get('code')=='CXN0001' and 'input range addition lacks proved same three-parameter bounds and nonzero offset' in r.get('message','') for r in rows),(name,rows)
(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
print('Native actual input range Strict compile/link/run and seven guard refusals PASS')
