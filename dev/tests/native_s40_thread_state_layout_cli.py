#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""One-thread actual runtime state and physical TLS layout; no worker execution."""
import argparse,json,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument("--root",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
dev=Path(__file__).resolve().parent.parent;repo=dev.parent;src=dev/"tests/fixtures/native_thread_state_layout"
base=[root/"bin/cxc","--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(root/"sysroot"),"-O0","-nostdinc","-nostdinc++","-I",repo/"sdk/runtime/include"]
seen={}
def save(): (d/"observations.json").write_text(json.dumps(seen,indent=2)+"\n")
def run(name,args,expected=0):
    argv=list(map(str,args));start=time.monotonic_ns();r=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={"argv":argv,"rc":r.returncode,"elapsedNs":time.monotonic_ns()-start}
    (d/(name+".stdout")).write_bytes(r.stdout);(d/(name+".stderr")).write_bytes(r.stderr);save()
    assert r.returncode in (expected if isinstance(expected,tuple) else (expected,)),(name,r.returncode,r.stderr)
    return r.stdout.decode(errors="replace")
def build(label,expect_link=0):
    obj=d/(label+".obj");dep=d/(label+".dependencies.json");diag=d/(label+".diagnostics.json")
    run(label+"-compile",[*base,"--dependency-facts="+str(dep),"--diagnostic-facts="+str(diag),"-c",src/(label+".cpp"),"-o",obj])
    fact=json.loads(dep.read_text());assert fact["accepted"] and fact["complete"] and fact["objectBytes"]==obj.stat().st_size
    seen[label+"-compile"]["objectBytes"]=obj.stat().st_size;save()
    raw=run(label+"-elf",["readelf","-W","-s","-r",obj])
    if label in ("main","state_only","live_exception"):
        assert re.search(r"TLS\s+GLOBAL.*__cppgm_eh_top",raw),raw
        assert re.search(r"R_X86_64_TPOFF32.*__cppgm_eh_top",raw),raw
        assert not re.search(r"R_X86_64_PC32.*__cppgm_eh_(top|payload|selector)",raw),raw
    exe=d/(label+".app");link=d/(label+".link.json")
    run(label+"-link",[*base,"--linker=cxclinker","--link-facts",link,obj,"-o",exe],expect_link)
    if expect_link:
        assert not exe.exists()
        assert "exclusively linker-owned" in (d/(label+"-link.stderr")).read_text()
        return
    proof=json.loads(link.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    data=exe.read_bytes();assert data[:5]==b"\x7fELF\x02"
    phoff=struct.unpack_from("<Q",data,32)[0];stride,count=struct.unpack_from("<HH",data,54)
    assert stride==56
    ph=[struct.unpack_from("<IIQQQQQQ",data,phoff+stride*i) for i in range(count)]
    tls=[v for v in ph if v[0]==7]
    seen[label+"-link"]["proof"]=proof;seen[label+"-link"]["physicalTls"]=tls;save()
    if label=="plain":
        assert not tls and not proof["runtimeTlsStartup"] and not proof["runtimeThreadStateTls"]
        assert proof["runtimeTlsControlBytes"]==proof["runtimeThreadStateSymbols"]==0
    else:
        assert len(tls)==1 and proof["runtimeTlsStartup"] and proof["runtimeThreadStateTls"]
        t=tls[0];assert t[5]==proof["runtimeTlsFileBytes"] and t[6]==proof["runtimeTlsMemoryBytes"]
        assert t[7]==proof["runtimeTlsAlignment"]>=16 and t[3]%t[7]==0 and t[6]%t[7]==0
        assert proof["runtimeTlsBlockBytes"]==t[6]+32 and proof["runtimeTlsControlBytes"]==32
        assert proof["runtimeThreadStateSymbols"]>=3 and proof["runtimeTlsRelocations"]>0
        if label=="state_only": assert t[5]==0
        if label=="main": assert t[5]>=4 and proof["runtimeThreadStateSymbols"]==20
    run(label+"-target",[exe],(134,-6) if label=="live_exception" else 42)
for label in ("main","state_only","plain","live_exception"): build(label)
build("reserved",1)
print("S40 actual Linux x64 single-thread TLS/EH and 32-byte TCB PASS; no worker concurrency")
