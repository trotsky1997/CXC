#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual private scalar TLS source, physical object, internal link and fail-closed controls."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument("--root",type=Path,required=True)
p.add_argument("--directory",type=Path,required=True)
a=p.parse_args(); root=a.root.resolve(strict=True); d=a.directory.resolve();d.mkdir(parents=True,exist_ok=True)
base=[root/"bin/cxc","--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(root/"sysroot"),"-O0"]
seen={}
def run(name,args,rc=0):
    start=time.monotonic_ns()
    r=subprocess.run(list(map(str,args)),cwd=d,capture_output=True,timeout=30)
    seen[name]={"rc":r.returncode,"elapsedNs":time.monotonic_ns()-start}
    (d/(name+".stdout")).write_bytes(r.stdout);(d/(name+".stderr")).write_bytes(r.stderr)
    assert r.returncode==rc,(name,r.returncode,r.stderr)
    return r
def compile(name,source,rc=0):
    src=d/(name+".cpp");src.write_text(source)
    obj=d/(name+".obj");report=d/(name+".safety.jsonl")
    run(name,[*base,"--strict","--safety-report="+str(report),"-c",src,"-o",obj],rc)
    rows=[json.loads(line) for line in report.read_text().splitlines()]
    summary=next(x for x in rows if x.get("kind")=="summary")
    seen[name]["report"]=rows
    return obj,summary,rows
obj,s,rows=compile("private-tls",'''static thread_local constinit int error_value = 17;
int read_error() noexcept { return error_value; }
int main() { if (read_error() != 17) return 1; error_value = 42; return read_error(); }
''')
assert s["accepted"] and obj.stat().st_size>0
for k,v in {"tlsDeclarationChecks":1,"tlsReadChecks":1,"tlsWriteChecks":1,"tlsLowirReads":1,
            "tlsLowirWrites":1,"tlsAddressChecks":2,"tlsPhysicalRegions":1,"tlsRelocationChecks":2}.items():assert s[k]==v,(k,s)
exe=d/"private-tls";facts=d/"link.json"
run("link",[*base,"--linker=cxclinker","--link-facts",facts,obj,"-o",exe])
proof=json.loads(facts.read_text())["proof"];seen["link"]["proof"]=proof
assert proof["accepted"] and proof["runtimeTlsStartup"] and proof["runtimeTlsRelocations"]==2
run("target",[exe],42)
for name,src in {
    "dynamic":"int init(){return 17;}\nstatic thread_local int x=init();\nint main(){return x;}\n",
    "address":"static thread_local constinit int x=17;\nint main(){int* y=&x;return *y;}\n",
    "local":"int main(){static thread_local int x=17;return x;}\n",
}.items():
    rejected,s,rows=compile(name,src,1)
    assert not s["accepted"] and not rejected.exists()
    assert any(r.get("code")=="CXN0001" for r in rows),(name,rows)
(d/"observations.json").write_text(json.dumps(seen,indent=2)+"\n")
print("native private scalar TLS actual compile/link/run and three rejections PASS")
