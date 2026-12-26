#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual production UTF-8 prefix decoder with closed byte-array view scope."""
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
obj,s,rows=compile('actual-utf8-prefix',dev/'tests/fixtures/native_utf8_prefix/main.cpp')
assert s['accepted'] and all(s[k] for k in ('validatedLowIR','validatedABI','validatedMachine','validatedObject')) and s['objectBytes']==obj.stat().st_size
for k,n in {'arrayViewParameterChecks':1,'arrayViewArgumentChecks':11,'arrayViewReadChecks':4,'arrayViewLowirCalls':11,'arrayViewLowirReads':4,'arrayViewOwnerCells':44,'arrayPhysicalRegions':32,'bytePhysicalRegions':32}.items():assert s[k]==n,(k,s)
exe=d/'actual-utf8-prefix';facts=d/'link.json'
run('link',[*base,'--linker=cxclinker','--link-facts',facts,obj,'-o',exe]);proof=json.loads(facts.read_text())['proof'];seen['link']['proof']=proof
assert proof['accepted'] and proof['validatedImage'];run('target',[exe],42)
for name,body,code in [
 ('dynamic','unsigned view(const unsigned char (&b)[4],unsigned n){return b[n]==0?0u:1u;} int main(){unsigned char a[4]={1,2,3,4};return view(a,1u)==1u?42:1;}','CX3003'),
 ('out-of-bounds','unsigned view(const unsigned char (&b)[4],unsigned n){return b[4]==0?0u:1u;} int main(){unsigned char a[4]={1,2,3,4};return view(a,1u)==1u?42:1;}','CX3001'),
 ('partial-owner','int main(){unsigned char a[4]={1,2};return utf8_prefix_length(a,2u)==1u?42:1;}','CXN0001'),
 ('forwarded','unsigned view(const unsigned char (&b)[4],unsigned n){return utf8_prefix_length(b,n);} int main(){unsigned char a[4]={1,2,3,4};return view(a,1u)==1u?42:1;}','CXN0001'),
 ('raw-escape','unsigned view(const unsigned char (&b)[4],unsigned n){const unsigned char* p=b;return *p==0?0u:1u;} int main(){unsigned char a[4]={1,2,3,4};return view(a,1u)==1u?42:1;}','CXN0001')]:
    src=d/(name+'.cpp');src.write_text(('#include "support/utf8_prefix_length.h"\n' if name in ('partial-owner','forwarded') else '')+body+'\n')
    rejected,s,rows=compile(name,src,1);assert not s['accepted'] and not rejected.exists()
    assert any(r.get('code')==code for r in rows),(name,rows)
(d/'observations.json').write_text(json.dumps(seen,indent=2)+'\n')
print('Native production UTF-8 prefix Strict compile/link/run and five view refusals PASS')
