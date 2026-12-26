#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""True production qualifier-transition helper same-TU mutable bool ownership proof."""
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
obj,s,rows=compile("actual-mark-once",dev/"tests/fixtures/native_mark_once/main.cpp")
assert s["accepted"] and all(s[k] for k in ("validatedLowIR","validatedABI","validatedMachine","validatedObject"))
assert s["objectBytes"]==obj.stat().st_size
for k,n in {"mutableBoolParameterChecks":1,"mutableBoolArgumentChecks":4,"mutableBoolReadChecks":1,
            "mutableBoolWriteChecks":1,"mutableBoolLowirCalls":4,"mutableBoolLowirReads":1,"mutableBoolLowirWrites":1}.items():
    assert s[k]==n,(k,s)
exe=d/"actual-mark-once";facts=d/"link.json"
run("link",[*base,"--linker=cxclinker","--link-facts",facts,obj,"-o",exe])
proof=json.loads(facts.read_text())["proof"];seen["link"]["proof"]=proof
assert proof["accepted"] and proof["validatedImage"]
run("target",[exe],42)
for name,body in {
    "uninitialized":"int main(){bool flag;if(mark_once(flag))return42;return 1;}",
    "active-loan":"int main(){bool flag=false;bool& r=flag;if(mark_once(flag))return 42;return r?2:1;}",
    "forwarded":"bool proxy(bool& seen){return mark_once(seen);}\nint main(){bool flag=false;if(proxy(flag))return 42;return 1;}",
    "raw-escape":"bool bad(bool& seen){bool* p=&seen;return *p;}\nint main(){bool flag=false;if(bad(flag))return 42;return 1;}",
}.items():
    src=d/(name+".cpp");src.write_text('#include "support/mark_once.h"\n'+body.replace("return42","return 42")+"\n")
    rejected,s,rows=compile(name,src,1)
    assert not s["accepted"] and not rejected.exists()
    assert any(r.get("code")=="CXN0001" for r in rows),(name,rows)
(d/"observations.json").write_text(json.dumps(seen,indent=2)+"\n")
print("Native exact production mark_once Strict compile/link/run and four loan controls PASS")
