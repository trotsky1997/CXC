#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Compile the real CXC recursion stack-distance helper using the actual Native Strict producer."""
import argparse,json,subprocess,time
from pathlib import Path

p=argparse.ArgumentParser()
p.add_argument("--root",type=Path,required=True)
p.add_argument("--directory",type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=True)
dev=Path(__file__).resolve().parent.parent
base=[root/"bin/cxc","--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(root/"sysroot"),"-O0"]
seen={}
def run(name,args,rc=0):
    start=time.monotonic_ns()
    r=subprocess.run(list(map(str,args)),cwd=d,capture_output=True,timeout=30)
    seen[name]={"rc":r.returncode,"elapsedNs":time.monotonic_ns()-start}
    (d/(name+".stdout")).write_bytes(r.stdout);(d/(name+".stderr")).write_bytes(r.stderr)
    assert r.returncode==rc,(name,r.returncode,r.stderr)
def compile(name,src,rc=0):
    obj=d/(name+".obj");proof=d/(name+".safety.jsonl")
    run(name,[*base,"-I",dev/"src","--strict","--safety-report="+str(proof),"-c",src,"-o",obj],rc)
    rows=[json.loads(x) for x in proof.read_text().splitlines()]
    seen[name]["report"]=rows
    s=next(x for x in rows if x["kind"]=="summary")
    return obj,s,rows
obj,s,rows=compile("actual-stack-distance",dev/"tests/fixtures/native_stack_distance/main.cpp")
assert s["accepted"] and s["validatedLowIR"] and s["validatedABI"] and s["validatedMachine"] and s["validatedObject"]
assert s["objectBytes"]==obj.stat().st_size
assert s["wideComparisonChecks"]==s["wideLowirComparisons"]==6,s
assert s["wideSubtractionChecks"]==s["wideLowirSubtractions"]==2,s
exe=d/"actual-stack-distance";facts=d/"link.json"
run("link",[*base,"--linker=cxclinker","--link-facts",facts,obj,"-o",exe])
proof=json.loads(facts.read_text())["proof"];seen["link"]["proof"]=proof
assert proof["accepted"] and proof["validatedImage"]
run("target",[exe],42)
for name,src in {
    "add":"unsigned long f(unsigned long a){return a+2ul;}\nint main(){if(f(40ul)!=42ul)return 1;return 42;}\n",
    "division":"unsigned long f(unsigned long a){return a/2ul;}\nint main(){if(f(84ul)!=42ul)return 1;return 42;}\n",
    "shift":"unsigned long f(unsigned long a){return a<<1ul;}\nint main(){if(f(21ul)!=42ul)return 1;return 42;}\n",
    "signed":"long f(long a){return a;}\nint main(){return 42;}\n",
    "narrow":"int main(){unsigned long n=42ul;return n;}\n",
    "pointer":"int main(){int n=42;unsigned long p=reinterpret_cast<unsigned long>(&n);if(p!=0ul)return 42;return 1;}\n",
}.items():
    p=d/(name+".cpp");p.write_text(src)
    rejected,s,rows=compile(name,p,1)
    assert not s["accepted"] and not rejected.exists()
    assert any(r.get("code")=="CXN0001" for r in rows),(name,rows)
(d/"observations.json").write_text(json.dumps(seen,indent=2)+"\n")
print("Native actual production stack-distance Strict compile, internal link/run and six refusals PASS")
