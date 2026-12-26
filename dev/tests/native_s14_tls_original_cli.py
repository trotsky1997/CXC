#!/usr/bin/env python3
"""Actual Native TLS original source smoke tests and exact PT_TLS boundary."""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import tempfile
p=argparse.ArgumentParser()
p.add_argument("--compiler",required=True,type=Path)
args=p.parse_args()
cxc=str(args.compiler.resolve())
source=Path(__file__).resolve().parents[2]
flags=[cxc,"--backend=native","--compile-device=cpu","-nostdinc","-nostdinc++"]
def run(cmd,root,expect=0):
    result=subprocess.run(cmd,cwd=root,capture_output=True,text=True,timeout=60)
    assert result.returncode==expect,(cmd,result.returncode,result.stdout,result.stderr)
    return result
def verify(root,label,inputs,require_access=True):
    exe=root/label;facts=root/(label+".json")
    run(flags+["--linker=cxclinker","--link-facts",str(facts),*map(str,inputs),"-o",str(exe)],root)
    proof=json.loads(facts.read_text())["proof"]
    assert proof["runtimeScope"]=="native-runtime-scope-v1" and proof["runtimeTlsStartup"]
    b=exe.read_bytes()
    n=struct.unpack_from("<H",b,56)[0]
    at=struct.unpack_from("<Q",b,32)[0]
    headers=[struct.unpack_from("<II6Q",b,at+i*56) for i in range(n)]
    tls=[h for h in headers if h[0]==7];assert len(tls)==1
    t=tls[0];assert t[5]==proof["runtimeTlsFileBytes"] and t[6]==proof["runtimeTlsMemoryBytes"]
    assert 0<=t[5]<=t[6] and t[6]>0 and proof["runtimeTlsBlockBytes"]>=t[6]+8
    assert proof["executableBytes"]==len(b)
    if require_access: assert proof["runtimeTlsRelocations"]>0
    else: assert proof["runtimeTlsRelocations"]==0 # actual const value folded, storage/template remains
    run([str(exe)],root)
    print(label,proof["runtimeTlsFileBytes"],proof["runtimeTlsMemoryBytes"],proof["runtimeTlsRelocations"],proof["runtimeTlsBlockBytes"])
    return proof
with tempfile.TemporaryDirectory(prefix="cxc-s14-tls-") as directory:
    root=Path(directory)
    originals=source/"pa27/tests/general"
    for name,count in [("data-template-runtime-smoke",1),("zerofill-runtime-smoke",1),("identity-across-tus",2)]:
        paths=[]
        for i in range(1,count+1):
            path=root/(name+str(i)+".cpp")
            path.write_bytes((originals/f"200-internal-thread-local-{name}.t.{i}").read_bytes())
            paths.append(path)
        proof=verify(root,name,paths,require_access=name!="data-template-runtime-smoke")
        if name=="data-template-runtime-smoke": assert proof["runtimeTlsFileBytes"]>0
        if name=="zerofill-runtime-smoke": assert proof["runtimeTlsFileBytes"]==0
    # Aligned, independently allocated initial thread block and actual
    # local-exec and initial-exec access through separately compiled objects.
    (root/"defined.cpp").write_text("alignas(64) thread_local int value=17; thread_local int zero; int* addr(){return &value;}\n")
    (root/"consumer.cpp").write_text("extern thread_local int value; extern thread_local int zero; int* addr(); int main(){if(&value!=addr() || value!=17 || zero!=0)return 1; value=42;zero=7;return value==42&&zero==7?0:2;}\n")
    for n in ("defined","consumer"):
        run(flags+["-c",n+".cpp","-o",n+".o"],root)
    verify(root,"two-object-tls",[root/"defined.o",root/"consumer.o"])
    prior=(root/"two-object-tls").read_bytes()
    facts=(root/"two-object-tls.json").read_bytes()
    result=run(flags+["--linker=cxclinker","-nostartfiles","defined.o","consumer.o","--link-facts","two-object-tls.json","-o","two-object-tls"],root,1)
    assert "static TLS requires generated native process startup" in result.stderr,result.stderr
    assert (root/"two-object-tls").read_bytes()==prior and (root/"two-object-tls.json").read_bytes()==facts
    print("S14_NATIVE_TLS_ORIGINAL_PASS")
